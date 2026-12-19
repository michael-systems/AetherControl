// Offline UI regression. No ShellExecute, notification icon, physical device or user config.
#include <windows.h>
#include <shellapi.h>
#include <cassert>
#include <string>
#include <cstdio>
static int opens=0,answer=33;
static std::wstring lastUrl;
static HINSTANCE fakeOpen(HWND,LPCWSTR verb,LPCWSTR url,LPCWSTR args,LPCWSTR path,int mode){
    assert(!wcscmp(verb,L"open")&&!args&&!path&&mode==SW_SHOWNORMAL);
    ++opens;lastUrl=url;
    return reinterpret_cast<HINSTANCE>(INT_PTR(answer));
}
#include "settings.hpp"
static bool startupCheck=false;
static int showMode=-1;
static ac::W testPath,menuLabel;
static ac::W noConfig(){return testPath;}
static int inspectMenu(HMENU menu,UINT,int,int,int,HWND,const RECT*){
    wchar_t label[80]{};
    assert(GetMenuStringW(menu,2,label,80,MF_BYCOMMAND)>0);
    menuLabel=label;
    return 0;
}
#define TrackPopupMenu inspectMenu
#define SetForegroundWindow(window) ((void)0)
static BOOL noWindow(HWND,int mode){showMode=mode;return TRUE;}
static BOOL noTray(DWORD op,PNOTIFYICONDATAW data){
    if(startupCheck&&op==NIM_MODIFY)assert(PostMessageW(data->hWnd,WM_ENDSESSION,TRUE,0));
    return TRUE;
}
#define config noConfig
#define ShowWindow noWindow
#define ShellExecuteW fakeOpen
#define Shell_NotifyIconW noTray
#include "main.cpp"
#undef TrackPopupMenu
#undef SetForegroundWindow
#undef ShowWindow
#undef config
#undef ShellExecuteW
#undef Shell_NotifyIconW
using namespace ac;
static State demo(){
    State s;
    s.online=s.receiver=s.stored=s.loaded=s.owned=true;
    s.name=L"G502 X PLUS";s.vendor=L"LOGITECH";s.link=L"LIGHTSPEED";
    s.charge=91;s.status=0;s.dpi=800;s.minimum=100;s.maximum=25600;s.step=50;
    s.rate=s.mode=s.active=s.lights.owner=1;s.rates=15;s.glow=0;
    s.lights.feature=9;s.lights.flags=5;
    for(int i:{0,1,3,10})s.lights.slots[i]=i;
    for(int j=0;j<5;j++){
        auto& m=s.slots[j];m.enabled=j<2;m.valid=true;m.id=j+1;m.shift=0;m.standard=3;
        m.levels={400,800,1200,1600,3200};
        m.buttons={0x80010001,0x80010002,0x80010004,0x80010008,0x80010010,0x90010000,0x90020000,0x90030000,0x90040000,0x90070000,0x900a0000};
    }
    return s;
}
struct Dummy final:Module{
    Result execute(const Request& r) override{
        assert(r.action==Action::Scan||r.action==Action::Refresh||r.action==Action::Close);
        Result res;res.request=r;res.state=demo();return res;
    }
    std::optional<Slot> importSlot(const W&,int)const override{return {};}
};
static void sampleMemory(const char* tag){
    PROCESS_MEMORY_COUNTERS_EX m{};m.cb=sizeof m;
    assert(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m));
    printf("%s %zu %zu\n",tag,m.WorkingSetSize/1024,m.PrivateUsage/1024);
}
#ifndef MEASURE_ONLY
static void render(App& a,W name=L""){
    Bitmap bitmap(int(a.width*a.scale+.5f),int(a.height()*a.scale+.5f),PixelFormat32bppPARGB);
    {Graphics g(&bitmap);art::Draw d(g,a.scale);a.paint(d);assert(g.GetLastStatus()==Ok);}
    if(!name.empty()){
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        assert(bitmap.Save((folder()+L"preview\\"+name+L".png").c_str(),&png)==Ok);
    }
}
static void exercise(App& a){
    std::filesystem::create_directory(folder()+L"preview");
    a.starting=false;a.s=demo();a.needle=91;a.editDpi=800;a.editRate=1;a.selectedPreset=1;
    auto send=[&](UINT m,int x,int y){a.handle(m,m==WM_LBUTTONDOWN?MK_LBUTTON:0,MAKELPARAM(int(x*a.scale),int(y*a.scale)));};
    auto click=[&](int x,int y){send(WM_LBUTTONDOWN,x,y);send(WM_LBUTTONUP,x,y);};
    for(bool ru:{true,false})for(float z:{1.f,1.25f,1.5f,2.f})for(int page=0;page<6;page++){
        a.opt.ru=ru;a.scale=z;a.page=page;a.hot=0;a.note.clear();a.s=demo();a.needle=91;
        W name=W(ru?L"RU":L"EN")+L"-"+number(int(z*100))+L"-"+number(page);
        render(a,name);
        assert(a.at(329,41)==Maker&&a.at(225,41)==0&&a.at(433,41)==0);
        for(auto& b:a.hits)if(b.id!=Maker)
            assert(b.x+b.w<=265||b.x>=393||b.y+b.h<=29||b.y>=53);
        auto expected=ru?L"https://mickpro.net/ru/":L"https://mickpro.net/en/";
        int base=opens;
        send(WM_MOUSEMOVE,329,41);
        assert(GetCursor()==LoadCursorW(nullptr,IDC_HAND));
        assert(a.hot==Maker&&a.tip(Maker)==expected);
        NMTTDISPINFOW ti{};ti.hdr.code=TTN_GETDISPINFOW;
        a.handle(WM_NOTIFY,0,LPARAM(&ti));assert(!wcscmp(ti.lpszText,expected));
        render(a,name+L"-hover");
        send(WM_MOUSELEAVE,0,0);assert(a.hot==0);
        send(WM_RBUTTONDOWN,329,41);send(WM_RBUTTONUP,329,41);send(WM_LBUTTONUP,329,41);
        send(WM_LBUTTONDOWN,329,41);send(WM_LBUTTONUP,400,41);
        send(WM_LBUTTONDOWN,329,41);send(WM_MOUSEMOVE,400,41);send(WM_LBUTTONUP,329,41);
        send(WM_LBUTTONDOWN,329,41);send(WM_LBUTTONUP,375,41);
        send(WM_LBUTTONDOWN,329,41);a.handle(WM_CAPTURECHANGED,0,0);send(WM_LBUTTONUP,329,41);
        send(WM_LBUTTONDOWN,468,41);send(WM_LBUTTONUP,329,41);
        for(size_t n=0;n<=a.hits.size();n++){a.keys(VK_TAB);assert(a.focus!=Maker);}
        assert(opens==base);
        click(329,41);assert(opens==base+1&&lastUrl==expected);
        a.s={};a.needle=0;a.hot=0;
        render(a,(page==0||page==4)?name+L"-offline":L"");
        assert(a.at(329,41)==Maker);
        a.note=a.errorDetail("conflict");
        render(a,(page==0||page==4)?name+L"-error":L"");
        assert(a.at(329,41)==Maker);
    }
    a.page=4;a.scale=1;a.opt.ru=true;a.note.clear();render(a);
    click(500,154);assert(!a.opt.ru&&Options::read(testPath).value().ru==false);
    click(329,41);assert(lastUrl==L"https://mickpro.net/en/");
    render(a);click(500,154);assert(a.opt.ru&&Options::read(testPath).value().ru);
    click(329,41);assert(lastUrl==L"https://mickpro.net/ru/");
    for(bool ru:{true,false})for(int result:{0,2,31,32,33}){
        answer=result;a.opt.ru=ru;a.note.clear();render(a);
        click(329,41);assert(a.note.empty()==(result>32));
        if(result<=32)assert(a.note==(ru?L"Не удалось открыть сайт автора":L"Could not open the author’s site"));
    }
    assert(opens==60);
    printf("48 layouts x normal/hover/disconnected/error; URLs, language change, cancellation and errors passed\n");
}
#endif
int wmain(int argc,wchar_t** argv){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic{sizeof ic,ICC_WIN95_CLASSES};InitCommonControlsEx(&ic);
    GdiplusStartupInput init;ULONG_PTR token=0;assert(GdiplusStartup(&token,&init,nullptr)==Ok);
    {
        testPath=folder()+L"signature-"+timeName()+L".cfg";
        assert(GetFileAttributesW(testPath.c_str())==INVALID_FILE_ATTRIBUTES);
        App a;a.device=std::make_unique<Dummy>();
        a.opt.hide=false;
        WNDCLASSEXW c{sizeof c};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=App::proc;c.lpszClassName=L"Aether.Offline.UI";
        assert(RegisterClassExW(&c));
        assert(CreateWindowExW(0,c.lpszClassName,L"",WS_POPUP,0,0,600,414,nullptr,nullptr,c.hInstance,&a));
        MSG msg{};
        while(a.starting){assert(GetMessageW(&msg,nullptr,0,0)>0);DispatchMessageW(&msg);}
        a.hide();assert(!opens);
        sampleMemory("tray");
        a.inTray=false;a.buffer=std::make_unique<Bitmap>(600,414,PixelFormat32bppPARGB);
        {Graphics g(a.buffer.get());art::Draw d(g);a.paint(d);}
        assert(!opens);sampleMemory("panel");
#ifndef MEASURE_ONLY
        if(argc==1)exercise(a);
#else
        (void)argc;
#endif
        (void)argv;a.quit();
    }
    startupCheck=true;
    int initial=opens;
    if(GetFileAttributesW(testPath.c_str())!=INVALID_FILE_ATTRIBUTES)assert(DeleteFileW(testPath.c_str()));
    for(int saved:{-1,1,0})for(bool tray:{false,true}){
        bool ru=saved==1;
        if(saved>=0){Options fixture;fixture.ru=ru;assert(fixture.save(testPath));}
        App first;
        assert(first.loadStartup(tray?L"--tray":L"")==tray);
        assert(first.opt.ru==ru&&first.status()==(ru?L"Поиск устройства…":L"Searching for device…"));
        first.starting=false;
        assert(first.status()==(ru?L"Подключите мышь или приёмник":L"Connect mouse or receiver"));
        assert(W(first.makerUrl())==(ru?L"https://mickpro.net/ru/":L"https://mickpro.net/en/"));
        first.menu();assert(menuLabel==(ru?L"Панель управления":L"Control panel"));
        App trial;trial.device=std::make_unique<Dummy>();showMode=-1;
        assert(trial.run(GetModuleHandleW(nullptr),tray?L"--tray":L"")==0);
        assert(trial.opt.ru==ru);
        assert(opens==initial&&trial.inTray==tray&&showMode==(tray?SW_HIDE:SW_SHOW));
    }
    assert(DeleteFileW(testPath.c_str()));
    puts("normal and --tray startup: 0 open calls");
    GdiplusShutdown(token);CoUninitialize();
}
