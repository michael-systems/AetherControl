#include "g502.hpp"
#include "panel.hpp"
#include "input.hpp"
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <psapi.h>
#include <dwmapi.h>
#include <thread>
#include <fstream>
#include <filesystem>
using namespace Gdiplus;
namespace ac {
constexpr UINT trayEvent=WM_APP+9,deviceResult=WM_APP+10,showApp=WM_APP+11;
constexpr auto appClass=L"Aether.Control.Desktop.1";
static auto birth=GetTickCount64();
struct App:Panel {
    HWND hwnd=nullptr,tooltip=nullptr;
    UINT explorerRestart=0;
    float scale=1,forcedScale=0;
    float fromNeedle=0,fromRock=0;
    ULONGLONG animStart=0;
    bool exitRequested=false,pendingScan=false,hotkeyOn=false,warned=false,inTray=false,audit=false,trayTest=false;
    NOTIFYICONDATAW tray{};
    HICON icon=nullptr;
    W tipText;
    std::thread worker;
    std::unique_ptr<Module> device=std::make_unique<G502>();
    std::unique_ptr<Bitmap> buffer;
    POINT lastPointer{},makerPress{};
    bool trayInstalled=false,rateAfterRead=false,rateDirty=false,pendingWake=false;
    bool writing=false;
    int retry=0;
    W logPath()const{return folder()+L"AetherControl.log";}
    std::ofstream log;
    int phase=0,firstPaint=0;
    static constexpr int heartbeat=1,animation=2,noteExpiry=3,reconnect=4,auditTick=5;
    void redraw(){InvalidateRect(hwnd,nullptr,FALSE);}
    void notify(W msg){
        note=std::move(msg);SetTimer(hwnd,noteExpiry,5500,nullptr);redraw();
    }
    void persist(){
        if(!audit&&!opt.save(config()))notify(tr(L"Ошибка записи настроек",L"Could not save settings"));
    }
    void bindings(){
        if(audit)return;
        if(hotkeyOn)UnregisterHotKey(hwnd,1);
        hotkeyOn=opt.hotkey&&RegisterHotKey(hwnd,1,MOD_ALT|MOD_CONTROL|MOD_NOREPEAT,'L');
        if(opt.hotkey&&!hotkeyOn){opt.hotkey=false;notify(tr(L"Сочетание уже занято",L"Shortcut unavailable"));}
        if(!SideKeys::update(s.online&&!s.blocked?opt.back:0,s.online&&!s.blocked?opt.forward:0))
            notify(tr(L"Боковые кнопки недоступны",L"Side buttons unavailable"));
    }
    void refreshTray(bool create=false){
        NOTIFYICONDATAW t{};t.cbSize=sizeof(t);t.hWnd=hwnd;t.uID=1;
        t.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP;t.uCallbackMessage=trayEvent;
        HICON next=nullptr;
        if(s.charge>=0){
            Bitmap b(48,48,PixelFormat32bppARGB);
            {
                Graphics g(&b);g.Clear(Color(0,0,0,0));art::Draw d(g);
                d.box(0,0,48,48,8,0x111b1c);
                d.label(number(s.charge),.5f,-1,47,43,36,s.charge<=opt.threshold?0xff9656:art::white,1,true);
                d.box(3,41,42,4,2,0x644d31);d.box(3,41,42*s.charge/100.f,4,2,s.status==0?art::amber:art::green);
            }
            b.GetHICON(&next);
        }
        t.hIcon=next?next:LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
        W text=L"Aether Control\n"+(s.online?s.name+L" · "+s.link:status());
        if(s.online)text+=L"\n"+(s.charge<0?W(L"—"):number(s.charge)+L"%")+L" · "+battery()+L"\n"+(s.dpi?number(s.dpi):L"—")+L" DPI · "+lighting();
        wcsncpy_s(t.szTip,text.c_str(),_TRUNCATE);
        trayInstalled=Shell_NotifyIconW(create?NIM_ADD:NIM_MODIFY,&t)!=FALSE;
        if(!trayInstalled&&!create)trayInstalled=Shell_NotifyIconW(NIM_ADD,&t)!=FALSE;
        if(icon)DestroyIcon(icon);icon=next;tray=t;
        if(s.charge>=0&&s.charge<=opt.threshold&&s.status==0){
            if(!warned&&!audit){
                t.uFlags=NIF_INFO;t.dwInfoFlags=NIIF_WARNING|NIIF_NOSOUND;
                wcscpy_s(t.szInfoTitle,L"Aether Control");
                auto msg=tr(L"Низкий заряд мыши · ",L"Mouse battery low · ")+number(s.charge)+L"%";
                wcsncpy_s(t.szInfo,msg.c_str(),_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&t);
            }
            warned=true;
        }else if(s.charge>opt.threshold||s.status>0)warned=false;
    }
    void request(Request req){
        if(busy){if(req.action==Action::Scan){pendingScan=true;pendingWake|=req.reconnect;}return;}
        if(exitRequested)return;
        if(audit&&req.action!=Action::Scan&&req.action!=Action::Refresh&&req.action!=Action::Profiles)return;
        busy=true;
        req.unit=s.unit;req.preference=opt.light;
        if(opt.diagnostic&&!audit)req.trace=logPath();
        writing=req.action==Action::Rate&&req.allowWrite;
        if(worker.joinable())worker.join();
        worker=std::thread([this,req](){
            auto data=std::make_unique<Result>(device->execute(req));
            if(PostMessageW(hwnd,deviceResult,0,reinterpret_cast<LPARAM>(data.get())))data.release();
        });
        if(req.action!=Action::Refresh)redraw();
    }
    void arrived(Result& data){
        if(worker.joinable())worker.join();
        busy=false;bool first=starting;starting=false;
        bool had=s.online;bool wasBlocked=s.blocked;
        auto kind=data.request.action;
        s=data.state;
        bool wasWriting=writing;writing=false;
        bool saved=true;
        if(data.changed&&!audit){opt.light=*data.changed;saved=opt.save(config());}
        if(s.online)retry=0;
        if(!s.online&&s.receiver&&opt.light.desired()&&retry<2){
            ++retry;SetTimer(hwnd,reconnect,retry*2800,nullptr);
        }
        if(exitRequested){quit();return;}
        if((!had&&s.online)||first||kind==Action::Scan||kind==Action::Activate){
            editDpi=s.dpi;
            if(!rateDirty||kind==Action::Activate||first)editRate=s.rate;
            slot=s.active?s.active:1;
            if(!editDpi)editDpi=opt.presets[0];
            auto it=std::find(opt.presets.begin(),opt.presets.end(),editDpi);
            if(it!=opt.presets.end())selectedPreset=int(it-opt.presets.begin());
        }
        if(kind==Action::Stage||kind==Action::Dpi)editDpi=s.dpi;
        if((kind==Action::Rate&&data.error.empty()&&s.rate==data.request.value)||kind==Action::Activate){
            rateDirty=false;editRate=s.rate;slot=s.active?s.active:1;editDpi=s.dpi;
        }else if(!rateDirty&&s.rate)editRate=s.rate;
        if(had!=s.online||wasBlocked!=s.blocked||first)bindings();
        if(!data.error.empty()){
            notify(errorDetail(data.error));
            if(wasWriting){
                W detail=tr(L"Проверьте профиль и копию. Не повторяйте запись до проверки.\n",L"Check the profile and backup before any further write.\n");
                detail+=W(data.error.begin(),data.error.end())+L"\n"+data.request.path;
                MessageBoxW(hwnd,detail.c_str(),L"Aether Control",MB_OK|MB_ICONWARNING);
            }
        }
        else if(!saved)notify(tr(L"Не удалось сохранить состояние света",L"Could not save light preference"));
        else if(data.logFailed)notify(tr(L"Не удалось записать журнал",L"Log write failed"));
        else if(kind==Action::Rate&&s.online&&s.rate>0)notify(number(1000/s.rate)+tr(L" Гц · подтверждено чтением",L" Hz · verified by readback"));
        else if(kind==Action::Backup&&s.online)notify(tr(L"Копия проверена и сохранена",L"Backup verified and saved"));
        else if(kind!=Action::Scan&&kind!=Action::Refresh&&kind!=Action::Profiles&&s.online)notify(tr(L"Команда принята",L"Command accepted"));
        if(audit&&log)log<<"result "<<int(kind)<<" ms="<<(GetTickCount64()-birth)<<" charge="<<s.charge<<" dpi="<<s.dpi<<" profile="<<s.active<<" status="<<data.error<<"\n"<<std::flush;
        refreshTray();
        if(opt.animate&&!inTray&&!audit&&((s.charge>=0&&needle!=float(s.charge))||rock!=(s.glow>0?1.f:0.f))){
            fromNeedle=needle;fromRock=rock;animStart=GetTickCount64();SetTimer(hwnd,animation,16,nullptr);
        }else{needle=float(std::max(s.charge,0));rock=s.glow>0?1.f:0.f;}
        redraw();
        if(pendingScan){rateAfterRead=false;pendingScan=false;Request q(Action::Scan);q.reconnect=pendingWake;pendingWake=false;request(q);}
        else if(rateAfterRead&&kind==Action::Profiles){rateAfterRead=false;if(page==2&&data.error.empty())selectRate();}
        else if(page==3&&s.stored&&!s.loaded&&kind!=Action::Profiles)request(Action::Profiles);
        if(first&&audit)SetTimer(hwnd,auditTick,450,nullptr);
    }
    void quit(){
        exitRequested=true;
        if(busy)return;
        if(worker.joinable())worker.join();
        Request end(Action::Close);if(opt.diagnostic&&!audit)end.trace=logPath();
        device->execute(end);
        SideKeys::update(0,0);
        if(hotkeyOn)UnregisterHotKey(hwnd,1);
        Shell_NotifyIconW(NIM_DELETE,&tray);
        if(icon)DestroyIcon(icon);
        DestroyWindow(hwnd);
    }
    void sizeToPanel(bool center=false){
        RECT r{};GetWindowRect(hwnd,&r);
        MONITORINFO mi{};mi.cbSize=sizeof mi;
        GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi);
        auto a=mi.rcWork;
        scale=forcedScale>0?forcedScale:std::min({GetDpiForWindow(hwnd)/96.f,(a.bottom-a.top)/float(height()),(a.right-a.left)/float(width)});
        int w=int(width*scale+.5f),h=int(height()*scale+.5f);
        int x=center?(a.left+a.right-w)/2:r.left;
        int y=center?(a.top+a.bottom-h)/2:r.top;
        x=std::max(int(a.left),std::min(x,int(a.right)-w));y=std::max(int(a.top),std::min(y,int(a.bottom)-h));
        SetWindowPos(hwnd,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        buffer.reset();redraw();
    }
    void changePage(int v){
        page=v;focus=hot=down=capture=0;hits.clear();sizeToPanel();
        if(page==3&&s.stored&&!s.loaded)request(Action::Profiles);
    }
    void show(int v){
        bool hidden=inTray;inTray=false;
        changePage(v);ShowWindow(hwnd,SW_SHOWNORMAL);SetForegroundWindow(hwnd);
        SetTimer(hwnd,heartbeat,15000,nullptr);
        if(hidden&&!busy)request(Action::Refresh);
    }
    void hide(){
        ShowWindow(hwnd,SW_HIDE);inTray=true;buffer.reset();KillTimer(hwnd,animation);
        needle=float(std::max(s.charge,0));rock=s.glow>0?1.f:0.f;
        SetTimer(hwnd,heartbeat,120000,nullptr);
    }
    int choose(HMENU menu,POINT p){
        SetForegroundWindow(hwnd);
        int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,0,hwnd,nullptr);
        DestroyMenu(menu);PostMessageW(hwnd,WM_NULL,0,0);return cmd;
    }
    void menu(){
        HMENU m=CreatePopupMenu();POINT p{};GetCursorPos(&p);
        W v=s.online?s.name+(s.charge<0?W():L"   ·   "+number(s.charge)+L"%"):W(L"Aether Control");
        AppendMenuW(m,MF_DISABLED|MF_GRAYED,777,v.c_str());AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING,1,tr(L"Приборный щиток",L"Dashboard").c_str());
        AppendMenuW(m,MF_STRING,2,tr(L"Панель управления",L"Control panel").c_str());
        AppendMenuW(m,s.rgb()&&!busy?MF_STRING:MF_GRAYED,3,(s.glow==0?tr(L"Включить подсветку",L"Turn lights on"):tr(L"Выключить подсветку",L"Turn lights off")).c_str());
        AppendMenuW(m,MF_STRING,4,tr(L"Обновить",L"Refresh").c_str());AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING,5,tr(L"Завершить Aether",L"Exit Aether").c_str());
        switch(choose(m,p)){case 1:show(0);break;case 2:show(1);break;case 3:activate(Toggle,"tray");break;case 4:request(Action::Scan);break;case 5:quit();break;}
    }
    void mapping(int id){
        HMENU m=CreatePopupMenu();
        POINT p{LONG(222*scale),LONG((id==Back?255:312)*scale)};ClientToScreen(hwnd,&p);
        for(int i=0;i<6;i++)AppendMenuW(m,MF_STRING,i+1,bindName(i).c_str());
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,7,tr(L"Клавиша или сочетание…",L"Key or shortcut…").c_str());
        int result=choose(m,p);
        if(result==7)capture=id;
        else if(result){(id==Back?opt.back:opt.forward)=result-1;bindings();persist();}
    }
    W fileDialog(bool save,bool bin=false){
        wchar_t buf[4096]{};
        if(save)wcscpy_s(buf,(W(bin?L"G502X-":L"Aether-")+timeName()+(bin?L".bin":L".cfg")).c_str());
        OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=hwnd;o.lpstrFile=buf;o.nMaxFile=4096;
        o.lpstrFilter=bin?L"G502 X PLUS (*.bin)\0*.bin\0\0":L"Aether (*.cfg)\0*.cfg\0\0";
        o.lpstrDefExt=bin?L"bin":L"cfg";
        W dir=folder();o.lpstrInitialDir=dir.c_str();
        o.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        if(save?GetSaveFileNameW(&o):GetOpenFileNameW(&o))return buf;return {};
    }
    void selectRate(){
        if(busy||!s.writes()||!s.rateOK(editRate)||editRate==s.rate||audit)return;
        if(s.mode==2){request({Action::Rate,editRate});return;}
        if(s.mode!=1||!s.active||!s.current()){notify(tr(L"Проверьте профиль · F5",L"Check profile · F5"));return;}
        if(!s.loaded){rateAfterRead=true;request(Action::Profiles);return;}
        int target=0,count=0;
        const unsigned tag=s.unit;const int source=s.active;
        HMENU menu=CreatePopupMenu();
        for(auto& p:s.slots)if(p.id!=s.active&&p.valid&&p.enabled&&legalPeriod(p.rate)&&
            p.buttons[0]==0x80010001&&p.buttons[1]==0x80010002){
            W title=tr(L"Профиль №",L"Profile #")+number(p.id)+L"  ·  "+number(1000/p.rate)+tr(L" Гц",L" Hz");
            if(p.rate==editRate)title+=tr(L"  ·  без записи",L"  ·  no write");
            AppendMenuW(menu,MF_STRING,p.id,title.c_str());target=p.id;count++;
        }
        if(count>1){POINT p{LONG(420*scale),LONG(398*scale)};ClientToScreen(hwnd,&p);target=choose(menu,p);}
        else DestroyMenu(menu);
        if(!count){notify(tr(L"Нет безопасного запасного профиля",L"No safe inactive profile"));return;}
        if(!target||target>5)return;
        if(busy||!s.loaded||!s.current()||source!=s.active||tag!=s.unit||!s.writes()){
            notify(tr(L"Данные изменились · F5",L"State changed · F5"));return;
        }
        auto slotInfo=s.slots[target-1];
        Request req(Action::Rate,editRate,{},folder()+L"Before-rate-"+timeName()+L".bin");
        req.to=target;req.from=s.active;req.oldPeriod=slotInfo.rate;
        req.fromCRC=s.current()->crc;req.toCRC=slotInfo.crc;
        req.allowWrite=slotInfo.rate!=editRate;
        W prompt=tr(L"Профиль №",L"Profile #")+number(target)+L"  ·  "+number(1000/slotInfo.rate)+L" → "+number(1000/editRate)+tr(L" Гц\n\n",L" Hz\n\n");
        prompt+=req.allowWrite?
          tr(L"Создать копию, записать частоту в неактивный профиль и переключиться на него?\nНе отключайте мышь и приёмник. Обрыв во время записи может повредить этот профиль.",
             L"Back up memory, write the rate to this inactive profile and switch to it?\nDo not disconnect. An interrupted write can damage this profile."):
          tr(L"Переключиться на готовый профиль без записи в память?",L"Switch to this existing profile without writing to flash?");
        prompt+=tr(L"\n\nБудут действовать его назначения кнопок. Активный сейчас профиль №",L"\n\nIts button mappings will take effect. Current profile #")+number(s.active)+tr(L" останется без изменений.",L" will be left intact.");
        for(int i=0;i<11;i++)if(s.current()->buttons[i]!=slotInfo.buttons[i]){
            prompt+=tr(L"\nКнопка №",L"\nButton #")+number(i+1)+L"    "+binding(s.current()->buttons[i])+L" → "+binding(slotInfo.buttons[i]);
        }
        if(std::find(slotInfo.levels.begin(),slotInfo.levels.end(),s.dpi)==slotInfo.levels.end())
            prompt+=tr(L"\nУровень DPI изменится.",L"\nThe DPI level will change.");
        if(MessageBoxW(hwnd,prompt.c_str(),L"Aether Control",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES){
            if(tag!=s.unit||busy||s.active!=req.from){notify(tr(L"Данные изменились · F5",L"State changed · F5"));return;}
            request(req);
        }
    }
    void activate(int id,const char* source="panel"){
        if(capture)capture=0;
        hot=down=0;
        if(id>=Tab1&&id<=Tab4){changePage(id-Tab1+1);return;}
        auto &sc=opt.scene;
        if(id>=ColorBase&&id<ColorBase+10){
            int v[]={0xff8b30,0xffce74,0xfff5cc,0xf34245,0xf87cbc,0x9d68ff,0x4a87ff,0x20cbf8,0x3de7c3,0x89db4e};
            sc.rgb=v[id-ColorBase];persist();
        }
        if(id>=StageBase&&id<StageBase+5)request({Action::Stage,id-StageBase});
        if(id>=PresetBase&&id<PresetBase+5){selectedPreset=id-PresetBase;editDpi=opt.presets[selectedPreset];}
        if(id>=SlotBase&&id<SlotBase+5)slot=id-SlotBase+1;
        if(id>=Rate1&&id<=Rate4){editRate=8>>(id-Rate1);rateDirty=editRate!=s.rate;}
        switch(id){
            case Refresh:request(Action::Scan);break;
            case Hide:hide();break;
            case Close:if(opt.hide)hide();else{quit();return;}break;
            case Expand:changePage(page?0:1);break;
            case Toggle:if(s.rgb()&&!busy){Request q(Action::Toggle,0,sc);q.source=source;request(q);}break;
            case Apply:request({Action::Apply,0,sc});break;
            case Release:request(Action::Release);break;
            case Fixed:case Breathe:case Cycle:sc.effect=id==Fixed?1:id==Cycle?3:10;persist();break;
            case Pick:{
                CHOOSECOLORW o{};COLORREF custom[16]{};o.lStructSize=sizeof(o);o.hwndOwner=hwnd;
                o.Flags=CC_FULLOPEN|CC_RGBINIT;o.lpCustColors=custom;
                o.rgbResult=RGB(sc.rgb>>16,sc.rgb>>8,sc.rgb);
                if(ChooseColorW(&o)){sc.rgb=GetRValue(o.rgbResult)*65536+GetGValue(o.rgbResult)*256+GetBValue(o.rgbResult);persist();}
                break;
            }
            case Dim:case Bright:sc.brightness=std::clamp(sc.brightness+(id==Dim?-5:5),1,100);persist();break;
            case Slower:case Faster:sc.period=std::clamp(sc.period+(id==Slower?500:-500),1000,10000);persist();break;
            case Minus:case Plus:editDpi=std::clamp(editDpi+(id==Minus?-1:1)*s.step*((GetKeyState(VK_SHIFT)&0x8000)?10:1),s.minimum,s.maximum);break;
            case SaveDpi:opt.presets[selectedPreset]=editDpi;persist();break;
            case SetDpi:request({Action::Dpi,editDpi});break;
            case SetRate:selectRate();break;
            case Diagnostics:
                opt.diagnostic=!opt.diagnostic;persist();
                if(opt.diagnostic)request(Action::Refresh);
                break;
            case LogFile:
                if(GetFileAttributesW(logPath().c_str())==INVALID_FILE_ATTRIBUTES)
                    notify(tr(L"Сначала включите журнал",L"Turn logging on first"));
                else if(INT_PTR(ShellExecuteW(hwnd,L"open",logPath().c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                    notify(tr(L"Откройте AetherControl.log рядом с EXE",L"See AetherControl.log next to the EXE"));
                break;
            case Shift:showShift=!showShift;break;
            case More:changePage(5);break;
            case ProfileSelect:changePage(3);break;
            case Back:case Forward:mapping(id);break;
            case Activate:
                if(MessageBoxW(hwnd,tr(L"Сохранить копию рядом с EXE и включить профиль мыши?",L"Back up next to the EXE and switch the mouse profile?").c_str(),L"Aether Control",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
                    request({Action::Activate,slot,{},folder()+L"Before-"+timeName()+L".bin"});
                break;
            case Dump:{auto file=fileDialog(true,true);if(!file.empty())request({Action::Backup,0,{},file});break;}
            case Language:opt.ru=!opt.ru;persist();refreshTray();break;
            case Animation:opt.animate=!opt.animate;persist();break;
            case Hotkey:opt.hotkey=!opt.hotkey;bindings();persist();break;
            case ToTray:opt.hide=!opt.hide;persist();break;
            case Startup:if(!audit&&!setStartup(!login))notify(tr(L"Не удалось изменить автозапуск",L"Startup change failed"));login=startup();break;
            case LimitDn:case LimitUp:opt.threshold=std::clamp(opt.threshold+(id==LimitUp?5:-5),5,50);persist();refreshTray();break;
            case Restore:{
                auto file=fileDialog(false,true);if(file.empty())break;
                auto imported=device->importSlot(file,slot);
                if(!imported){notify(tr(L"Размер или CRC не совпали",L"File size or CRC mismatch"));break;}
                auto loaded=*imported;
                Options proposal=opt;proposal.presets=loaded.levels;
                if(!proposal.validate()||loaded.standard>=5||!s.rateOK(loaded.rate)){
                    notify(tr(L"Профиль несовместим",L"Unsupported profile"));break;
                }
                W msg=tr(L"Взять уровни DPI из профиля №",L"Use DPI stages from profile #")+number(slot)+
                    tr(L" в Aether? Частота будет выбрана для просмотра. Мышь не изменится.",L" in Aether? The rate will be staged. This will not write to your mouse.");
                if(MessageBoxW(hwnd,msg.c_str(),L"Aether Control",MB_YESNO|MB_DEFBUTTON2)==IDYES){
                    opt=proposal;selectedPreset=loaded.standard;editDpi=opt.presets[selectedPreset];
                    editRate=loaded.rate;rateDirty=s.rate!=editRate;persist();changePage(2);
                }
                break;
            }
            case Export:{auto file=fileDialog(true);Options sanitized=opt;sanitized.light={};sanitized.diagnostic=false;if(!file.empty()&&!sanitized.save(file))notify(tr(L"Ошибка экспорта",L"Export failed"));break;}
            case Import:{
                auto file=fileDialog(false);if(file.empty())break;
                auto v=Options::read(file);
                if(!v){notify(tr(L"Неверный файл Aether",L"Invalid Aether file"));break;}
                if(MessageBoxW(hwnd,tr(L"Заменить локальные настройки, включая сочетания и боковые кнопки?",L"Replace local settings including shortcuts and side buttons?").c_str(),L"Aether Control",MB_YESNO|MB_DEFBUTTON2)==IDYES){
                    v->light=opt.light;v->diagnostic=opt.diagnostic;opt=*v;bindings();persist();refreshTray();
                }break;
            }
        }
        redraw();
    }
    void track(int id,float x){
        float v=std::clamp((x-399.f)/113.f,0.f,1.f);
        if(id==BrightnessTrack)opt.scene.brightness=std::max(1,int(v*100+.5f));
        else opt.scene.period=1000+100*int(v*90+.5f);
        redraw();
    }
    void keys(int key){
        if((focus==PeriodTrack||focus==BrightnessTrack)&&(key==VK_LEFT||key==VK_RIGHT)){
            int step=key==VK_LEFT?-1:1;
            if(focus==BrightnessTrack)opt.scene.brightness=std::clamp(opt.scene.brightness+step,1,100);
            else opt.scene.period=std::clamp(opt.scene.period+step*100,1000,10000);
            persist();redraw();return;
        }
        if(capture){
            if((key>='0'&&key<='9')||(key>='A'&&key<='Z')||(key>=VK_F1&&key<=VK_F12)){
                (capture==Back?opt.back:opt.forward)=key|(GetKeyState(VK_CONTROL)<0?256:0)|(GetKeyState(VK_SHIFT)<0?512:0)|(GetKeyState(VK_MENU)<0?1024:0);
                capture=0;bindings();persist();
            }else if(key==VK_ESCAPE)capture=0;
            redraw();return;
        }
        if(key==VK_ESCAPE){if(page)changePage(0);else hide();return;}
        if(key==VK_F5){request(Action::Scan);return;}
        if(key==VK_SPACE||key==VK_RETURN){
            for(auto& b:hits)if(b.id==focus&&b.enabled){activate(focus);break;}
            return;
        }
        if(key==VK_TAB||key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN){
            bool reverse=key==VK_LEFT||key==VK_UP||(key==VK_TAB&&GetKeyState(VK_SHIFT)<0);
            int count=int(hits.size()),pos=reverse?0:-1;
            for(int i=0;i<count;i++)if(hits[i].id==focus)pos=i;
            for(int n=0;n<count;n++){
                pos=(pos+(reverse?-1:1)+count)%count;
                if(hits[pos].enabled&&hits[pos].id!=Maker){focus=hits[pos].id;break;}
            }
            redraw();
        }
    }
    void draw(){
        PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT r{};GetClientRect(hwnd,&r);
        int w=r.right,h=r.bottom;
        if(w>0&&h>0){
            if(!buffer||int(buffer->GetWidth())!=w||int(buffer->GetHeight())!=h)
                buffer=std::make_unique<Bitmap>(w,h,PixelFormat32bppPARGB);
            {Graphics g(buffer.get());art::Draw d(g,scale);paint(d);}
            Graphics g(dc);g.DrawImage(buffer.get(),0,0,w,h);
            if(!firstPaint)firstPaint=int(GetTickCount64()-birth)+1;
        }
        EndPaint(hwnd,&ps);
    }
    void snap(W file){
        UpdateWindow(hwnd);DwmFlush();
        HDC dc=GetDC(hwnd);RECT r{};GetClientRect(hwnd,&r);
        HDC mem=CreateCompatibleDC(dc);auto bmp=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(mem,bmp);
        BOOL ok=BitBlt(mem,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
        SelectObject(mem,old);DeleteDC(mem);ReleaseDC(hwnd,dc);
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        {Bitmap b(bmp,nullptr);auto rc=b.Save((folder()+file+L".png").c_str(),&png);
         log<<"capture "<<phase<<" "<<r.right<<"x"<<r.bottom<<" bitblt="<<ok<<" save="<<rc<<"\n";}
        DeleteObject(bmp);
    }
    void sample(){
        PROCESS_MEMORY_COUNTERS_EX m{};m.cb=sizeof m;
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m);
        FILETIME a{},b{},kernel{},user{};GetProcessTimes(GetCurrentProcess(),&a,&b,&kernel,&user);
        auto ms=[](FILETIME v){ULARGE_INTEGER n{};n.HighPart=v.dwHighDateTime;n.LowPart=v.dwLowDateTime;return n.QuadPart/10000;};
        log<<"ms="<<GetTickCount64()-birth<<" tray="<<trayInstalled<<" firstPaintMs="<<firstPaint<<" wsKiB="<<m.WorkingSetSize/1024
           <<" privateKiB="<<m.PrivateUsage/1024<<" cpuMs="<<ms(kernel)+ms(user)
           <<" user="<<GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)<<" gdi="<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<"\n"<<std::flush;
    }
    void inspect(){
        if(busy)return;
        KillTimer(hwnd,auditTick);sample();
        if(trayTest){
            if(phase++==0)SetTimer(hwnd,auditTick,125000,nullptr);
            else quit();
            return;
        }
        if(phase<9){
            W names[]={L"Dashboard",L"Lighting",L"Sensor",L"Profiles",L"Settings",L"English",L"Scale125",L"Scale150",L"Scale200"};
            snap(names[phase]);phase++;
            if(phase<9){
                if(phase==5)opt.ru=false;
                if(phase>=6){opt.ru=true;forcedScale=phase==6?1.25f:phase==7?1.5f:2.f;}
                if(phase<=4){
                    int id=phase==1?Expand:Tab1+phase-1;
                    for(auto b:hits)if(b.id==id&&b.enabled){
                        auto p=MAKELPARAM(int((b.x+b.w/2)*scale),int((b.y+b.h/2)*scale));
                        SendMessageW(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,p);
                        SendMessageW(hwnd,WM_LBUTTONUP,0,p);
                        break;
                    }
                    log<<"click page="<<page<<" expected="<<phase<<"\n";
                }else changePage(phase==7?4:0);
                SetTimer(hwnd,auditTick,320,nullptr);return;
            }
            forcedScale=1;
            for(int k=0;k<40;k++){changePage(k%6);UpdateWindow(hwnd);}
            sample();hide();SetTimer(hwnd,auditTick,1100,nullptr);return;
        }
        if(phase++==9){SetTimer(hwnd,auditTick,25000,nullptr);return;}
        quit();
    }
    void timer(UINT id){
        switch(id){
            case auditTick:if(audit)inspect();break;
            case noteExpiry:KillTimer(hwnd,noteExpiry);note.clear();redraw();break;
            case reconnect:{KillTimer(hwnd,reconnect);Request q(Action::Scan);q.reconnect=pendingWake;pendingWake=false;q.source="resume/reconnect";request(q);break;}
            case heartbeat:{
                POINT p{};GetCursorPos(&p);
                LASTINPUTINFO info{sizeof info,0};GetLastInputInfo(&info);
                bool moved=lastPointer.x!=p.x||lastPointer.y!=p.y;
                lastPointer=p;
                if(!busy&&moved&&GetTickCount()-info.dwTime<30000)request(Action::Refresh);
                break;
            }
            case animation:{
                float t=std::min(1.f,(GetTickCount64()-animStart)/310.f);
                float a=1-(1-t)*(1-t)*(1-t);
                needle=fromNeedle+(std::max(s.charge,0)-fromNeedle)*a;
                rock=fromRock+((s.glow>0?1.f:0.f)-fromRock)*a;
                if(t>=1)KillTimer(hwnd,animation);
                redraw();break;
            }
        }
    }
    LRESULT handle(UINT msg,WPARAM wp,LPARAM lp){
        if(msg&&msg==explorerRestart){refreshTray(true);return 0;}
        auto hit=[&](){return at(GET_X_LPARAM(lp)/scale,GET_Y_LPARAM(lp)/scale);};
        auto makerDrag=[&](){
            return std::abs(GET_X_LPARAM(lp)-makerPress.x)>=GetSystemMetricsForDpi(SM_CXDRAG,GetDpiForWindow(hwnd))||
                   std::abs(GET_Y_LPARAM(lp)-makerPress.y)>=GetSystemMetricsForDpi(SM_CYDRAG,GetDpiForWindow(hwnd));
        };
        switch(msg){
        case WM_CREATE:{
            explorerRestart=RegisterWindowMessageW(L"TaskbarCreated");
            tooltip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
                CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
            TOOLINFOW ti{sizeof ti};ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;ti.hwnd=hwnd;ti.uId=UINT_PTR(hwnd);
            ti.lpszText=LPSTR_TEXTCALLBACKW;SendMessageW(tooltip,TTM_ADDTOOLW,0,LPARAM(&ti));
            SendMessageW(tooltip,TTM_SETMAXTIPWIDTH,0,360);
            login=startup();refreshTray(true);GetCursorPos(&lastPointer);
            request(Action::Scan);return 0;
        }
        case WM_NOTIFY:if(reinterpret_cast<NMHDR*>(lp)->code==TTN_GETDISPINFOW){
            tipText=hot==Maker?makerUrl():tip(hot);
            reinterpret_cast<NMTTDISPINFOW*>(lp)->lpszText=tipText.data();
            return 0;
        }break;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:draw();return 0;
        case WM_MOUSEMOVE:{
            auto id=hit();
            if(down==Maker&&(id!=Maker||makerDrag()))down=0;
            if(down==PeriodTrack||down==BrightnessTrack)track(down,GET_X_LPARAM(lp)/scale);
            if(id!=hot){hot=id;SendMessageW(tooltip,TTM_POP,0,0);redraw();}
            TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,hwnd,0};TrackMouseEvent(&t);
            SetCursor(LoadCursorW(nullptr,id?IDC_HAND:IDC_ARROW));return 0;
        }
        case WM_MOUSELEAVE:hot=0;redraw();return 0;
        case WM_LBUTTONDOWN:
            focus=0;down=hit();
            if(down){
                if(down==Maker)makerPress={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                SetCapture(hwnd);
                if(down==PeriodTrack||down==BrightnessTrack)track(down,GET_X_LPARAM(lp)/scale);
            }
            else if(GET_Y_LPARAM(lp)<77*scale)SendMessageW(hwnd,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());
            redraw();return 0;
        case WM_CAPTURECHANGED:down=0;redraw();return 0;
        case WM_LBUTTONUP:{
            int id=down;down=0;ReleaseCapture();
            if(id==PeriodTrack||id==BrightnessTrack)persist();
            else if(id==Maker){
                // Only a complete left click on the mark may invoke the browser.
                if(hit()==Maker&&!makerDrag()&&!exitRequested&&!audit){
                    if(INT_PTR(ShellExecuteW(hwnd,L"open",makerUrl(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                        notify(tr(L"Не удалось открыть сайт автора",L"Could not open the author’s site"));
                }
            }else if(id&&hit()==id)activate(id);
            redraw();return 0;
        }
        case WM_KEYDOWN:keys(int(wp));return 0;
        case WM_SYSKEYDOWN:if(capture){keys(int(wp));return 0;}break;
        case WM_HOTKEY:if(wp==1)activate(Toggle,"hotkey");return 0;
        case WM_TIMER:timer(UINT(wp));return 0;
        case WM_DPICHANGED:{
            RECT* r=reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd,nullptr,r->left,r->top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            sizeToPanel();return 0;
        }
        case WM_DEVICECHANGE:if(wp==7||wp==0x8000||wp==0x8004){retry=0;SetTimer(hwnd,reconnect,1350,nullptr);}return TRUE;
        case WM_POWERBROADCAST:if(wp==PBT_APMRESUMEAUTOMATIC||wp==PBT_APMRESUMESUSPEND){pendingWake=true;retry=0;SetTimer(hwnd,reconnect,2000,nullptr);}return TRUE;
        case showApp:show(0);return 0;
        case trayEvent:
            if(lp==WM_LBUTTONUP)show(0);
            if(lp==WM_RBUTTONUP||lp==WM_CONTEXTMENU)menu();
            return 0;
        case deviceResult:{std::unique_ptr<Result> value(reinterpret_cast<Result*>(lp));arrived(*value);return 0;}
        case WM_CLOSE:if(opt.hide&&!audit)hide();else quit();return 0;
        case WM_ENDSESSION:if(wp)quit();return 0;
        case WM_DESTROY:PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    static LRESULT CALLBACK proc(HWND wnd,UINT m,WPARAM w,LPARAM l){
        auto p=reinterpret_cast<App*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
        if(m==WM_NCCREATE){
            p=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);p->hwnd=wnd;
            SetWindowLongPtrW(wnd,GWLP_USERDATA,LONG_PTR(p));
        }
        return p?p->handle(m,w,l):DefWindowProcW(wnd,m,w,l);
    }
    bool loadStartup(const W& args){
        trayTest=args==L"--measure-tray";audit=args==L"--inspect"||trayTest;
        if(audit){log.open(std::filesystem::path(folder()+(trayTest?L"tray.txt":L"inspection.txt")));opt.ru=true;forcedScale=1;}
        else if(auto v=Options::read(config()))opt=*v;
        return trayTest||args==L"--tray";
    }
    int run(HINSTANCE module,const W& args){
        bool startHidden=loadStartup(args);
        WNDCLASSEXW c{sizeof c};c.hInstance=module;c.lpfnWndProc=proc;c.lpszClassName=appClass;
        c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hIcon=LoadIconW(module,MAKEINTRESOURCEW(1));c.hIconSm=c.hIcon;
        RegisterClassExW(&c);
        if(!CreateWindowExW(WS_EX_APPWINDOW,appClass,L"Aether Control",WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX,
            30,30,width,height(),nullptr,nullptr,module,this))return 1;
        DWORD rounded=DWMWCP_ROUND;DwmSetWindowAttribute(hwnd,DWMWA_WINDOW_CORNER_PREFERENCE,&rounded,sizeof rounded);
        sizeToPanel(true);
        if(startHidden)hide();
        else{ShowWindow(hwnd,SW_SHOW);UpdateWindow(hwnd);SetTimer(hwnd,heartbeat,15000,nullptr);}
        MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(worker.joinable())worker.join();
        return 0;
    }
};
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR args,int){
    // Read-only package check. Return before singleton activation, UI or HID access.
    if(!wcscmp(args,L"--check-startup")||!wcscmp(args,L"--check-startup --tray")){
        ac::App probe;
        bool tray=probe.loadStartup(wcscmp(args,L"--check-startup")?L"--tray":L"");
        return (tray?20:10)+int(probe.opt.ru);
    }
    ac::Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\Aether.Control.1"));
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        if(auto window=FindWindowW(ac::appClass,nullptr))PostMessageW(window,ac::showApp,0,0);
        return 0;
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic{sizeof ic,ICC_WIN95_CLASSES};InitCommonControlsEx(&ic);
    GdiplusStartupInput init;ULONG_PTR token=0;GdiplusStartup(&token,&init,nullptr);
    int rc=0;{ac::App app;rc=app.run(h,args);}
    GdiplusShutdown(token);CoUninitialize();return rc;
}
