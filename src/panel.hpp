#pragma once
#include "art.hpp"
#include "settings.hpp"
namespace ac {
enum ID {
    Refresh=1,Hide,Close,Toggle,Expand,Tab1,Tab2,Tab3,Tab4,
    Fixed,Breathe,Cycle,Pick,Dim,Bright,Slower,Faster,Apply,Release,
    Minus,Plus,SetDpi,SaveDpi,Rate1,Rate2,Rate3,Rate4,SetRate,Shift,
    Back,Forward,More,ProfileSelect,Activate,Dump,Language,Animation,Hotkey,Startup,ToTray,LimitDn,LimitUp,Export,Import,Restore,BrightnessTrack,PeriodTrack,Diagnostics,LogFile,Maker,
    ColorBase=100,StageBase=120,PresetBase=130,SlotBase=140
};
struct Hit {int id;float x,y,w,h;W tip;bool enabled;};
struct Panel {
    Options opt;
    State s;
    std::vector<Hit> hits;
    bool busy=false,starting=true,login=false,showShift=false;
    int page=0,focus=0,hot=0,down=0,editDpi=0,editRate=0,slot=1,capture=0,selectedPreset=0;
    float needle=0,rock=0;
    W note;
    static constexpr int width=600;
    int height()const{return page?492:414;}
    W tr(const wchar_t* ru,const wchar_t* en)const{return opt.ru?ru:en;}
    const wchar_t* makerUrl()const{
        return opt.ru?L"https://mickpro.net/ru/":L"https://mickpro.net/en/";
    }
    W battery()const{
        if(!s.online)return tr(L"Нет связи",L"Disconnected");
        switch(s.status){
            case 0:return tr(L"От аккумулятора",L"On battery");
            case 1:return tr(L"Идёт зарядка",L"Charging");
            case 2:return tr(L"Медленная зарядка",L"Slow charging");
            case 3:return tr(L"Полный заряд",L"Fully charged");
            case -1:return tr(L"Заряд неизвестен",L"Charge unknown");
            default:return tr(L"Проверьте зарядку",L"Check charging");
        }
    }
    W profile()const{return s.active?L"0"+number(s.active):s.mode==2?L"PC":L"—";}
    W errorDetail(const std::string& code)const{
        auto has=[&](const char* text){return code.find(text)!=std::string::npos;};
        if(has("0x02"))return tr(L"0x02 · Мышь отклонила параметр",L"0x02 · Invalid argument");
        if(has("0x05"))return tr(L"0x05 · Команда запрещена",L"0x05 · Command not allowed");
        if(has("0x08"))return tr(L"0x08 · Устройство занято",L"0x08 · Device busy");
        if(has("timeout")||has("no matching"))return tr(L"Истекло время ответа · F5",L"Device timeout · F5");
        if(has("backup")||has("save")||has("verification failed")&&has("disk"))return tr(L"Проверьте файл резервной копии",L"Check the backup file");
        if(has("CRC")||has("sector")||has("uncertain")||has("verification failed"))
            return tr(L"Проверьте память. Не повторяйте запись",L"Check memory. Do not retry");
        if(has("conflict")||has("foreign"))return tr(L"Устройством управляет другая программа",L"Device controlled by another app");
        if(has("battery"))return tr(L"Нужен заряд от 30% и исправная батарея",L"Healthy battery at 30% or above required");
        if(has("rate mismatch"))return tr(L"Частота отличается от выбранной",L"Report rate did not match");
        if(has("profile")||has("identity")||has("target"))return tr(L"Проверьте устройство и профиль · F5",L"Check device and profile · F5");
        if(has("connection")||has("disconnected"))return tr(L"Нет связи с мышью · F5",L"Mouse unavailable · F5");
        if(has("DPI")||has("stage"))return tr(L"Мышь не подтвердила DPI",L"DPI mismatch");
        if(has("release")||has("control"))return tr(L"Нет контроля над подсветкой",L"Could not verify RGB control");
        return W(code.begin(),code.end());
    }
    W status()const{
        if(starting)return tr(L"Поиск устройства…",L"Searching for device…");
        if(busy)return tr(L"Обмен с мышью…",L"Talking to mouse…");
        if(!note.empty())return note;
        if(!s.online)return s.receiver?tr(L"Мышь спит или выключена",L"Mouse asleep or off"):tr(L"Подключите мышь или приёмник",L"Connect mouse or receiver");
        if(s.blocked)return tr(L"Закройте G HUB или другую утилиту",L"Quit G HUB or other control tools");
        if(s.charge>=0&&s.charge<=opt.threshold&&s.status==0)return tr(L"Низкий заряд",L"Battery low");
        return battery();
    }
    W lighting()const{
        if(s.glow==0)return tr(L"Выключена",L"Off");
        if(s.glow==1)return tr(L"Вкл. · Aether",L"On · Aether");
        if(s.glow==2)return tr(L"Вкл. по профилю",L"On · profile");
        return s.lights.owner>0?tr(L"Внешняя программа",L"External control"):tr(L"Нет данных",L"Unknown");
    }
    W bindName(int k)const{
        switch(k){
            case 0:return tr(L"Без изменений",L"Unchanged");
            case 1:return tr(L"Клик колеса",L"Middle click");
            case 2:return tr(L"Назад",L"Back");
            case 3:return tr(L"Вперёд",L"Forward");
            case 4:return tr(L"Прокрутка вверх",L"Wheel up");
            case 5:return tr(L"Прокрутка вниз",L"Wheel down");
        }
        W v;
        if(k&256)v+=L"Ctrl + ";
        if(k&512)v+=L"Shift + ";
        if(k&1024)v+=L"Alt + ";
        k&=255;
        return v+(k>=VK_F1?L"F"+number(k-VK_F1+1):W(1,wchar_t(k)));
    }
    W binding(unsigned m)const{
        switch(m){
            case 0xffffffff:return L"—";
            case 0x80010001:return tr(L"Левая",L"Left");
            case 0x80010002:return tr(L"Правая",L"Right");
            case 0x80010004:return tr(L"Колесо",L"Middle");
            case 0x80010008:return tr(L"Назад",L"Back");
            case 0x80010010:return tr(L"Вперёд",L"Forward");
            case 0x90010000:return tr(L"Наклон влево",L"Tilt left");
            case 0x90020000:return tr(L"Наклон вправо",L"Tilt right");
            case 0x90030000:return L"DPI +";
            case 0x90040000:return L"DPI −";
            case 0x90070000:return L"DPI Shift";
            case 0x900a0000:return tr(L"Профили",L"Cycle profiles");
            case 0x900b0000:return L"G-Shift";
        }
        return L"0x"+hex(m,8);
    }
    int at(float x,float y)const{
        for(auto& b:hits)if(b.enabled&&x>=b.x&&y>=b.y&&x<b.x+b.w&&y<b.y+b.h)return b.id;
        return 0;
    }
    W tip(int id)const{for(auto& b:hits)if(b.id==id)return b.tip;return {};}
    void paint(art::Draw& d){
        using namespace art;
        hits.clear();
        auto add=[&](int id,float x,float y,float w,float h,W tip,bool on=true){
            hits.push_back({id,x,y,w,h,tip,on});
            if(id==focus&&on)d.edge(x-2,y-2,w+4,h+4,6,0xffdf9d,1.5f);
        };
        auto button=[&](int id,float x,float y,float w,float h,W text,bool selected=false,bool on=true,W help=L""){
            bool hover=id==hot&&on;
            d.box(x,y+1.4f,w,h,5,0x030404);
            if(selected&&on)d.gradient(x,y,w,h,5,hover?0xffe0a3:0xebc489,0xb78042);
            else d.gradient(x,y,w,h,5,hover?0x46504b:on?0x323c3b:0x202827,0x18201f);
            d.edge(x+.5f,y+.5f,w-1,h-1,4.8f,selected&&on?0xffd899:hover?gold:on?0x78634a:0x45453d,1);
            if(id==down)d.box(x,y,w,h,5,0x160b05,55);
            d.label(text,x+6,y+(id==down?1:0),w-12,h,14,on?(selected?ink:white):0x96998f,1,selected);
            add(id,x,y,w,h,help.empty()?text:help,on);
        };
        auto caption=[&](W title,int y){d.label(title,35,float(y),530,24,13,gold,0,true);};
        auto tray=[&](float x,float y,float w,float h){
            d.box(x,y+1,w,h,7,0x88714e,110);
            d.gradient(x,y,w,h,7,0x0b1010,0x192120);d.edge(x,y,w,h,7,0x060808,1.5f);
        };
        int h=height();
        d.chassis(width,float(h));
        d.crest(53,41,21);
        d.spaced(L"AETHER",146.f,36,24.5f,20.f,gold);
        d.spaced(L"CONTROL",146,56,9.5f,13,muted,L"Segoe UI");
        d.line(225,41,258,41,0x846945,.9f);
        d.line(400,41,433,41,0x846945,.9f);
        d.maker(329,41,hot==Maker);
        add(Maker,265,29,128,24,makerUrl());
        for(float x:{225.f,433.f})d.poly({{x-3,41},{x,38},{x+3,41},{x,44}},brass);
        for(int j=0;j<3;j++){
            float x=468+j*43.f;int id=Refresh+j;
            if(hot==id||down==id)d.box(x-17,24,34,34,6,j==2?0x913b27:0x45504c);
            C c=hot==id?white:gold;
            if(!j){
                d.arc(x,41,7,-65,280,c,1.7f);
                d.poly({{x-8,32},{x-8,40},{x-1,38}},c);
            }else if(j==1)d.line(x-7,43,x+7,43,c,1.7f);
            else{d.line(x-6,35,x+6,47,c,1.6f);d.line(x-6,47,x+6,35,c,1.6f);}
            add(id,x-17,24,34,34,j==0?tr(L"Обновить данные · F5",L"Refresh · F5"):j==1?tr(L"Свернуть в трей",L"Hide in tray"):opt.hide?tr(L"Закрыть в трей",L"Close to tray"):tr(L"Завершить",L"Exit"),j!=0||!busy);
        }
        d.divider(29,77,542);
        if(page==0){
            d.gauge(164,216,122,s.charge,needle,opt.ru,s.charge<=opt.threshold&&s.status==0,opt.threshold);
            d.label(s.online?s.vendor:tr(L"МЫШЬ",L"MOUSE"),310,99,110,22,13,brass,0,true);
            d.lamp(450,110,s.online?green:0xf6a044,s.online);
            d.label(s.online?s.link:tr(L"НЕТ СВЯЗИ",L"OFFLINE"),462,99,103,22,12.5f,s.online?green:muted,0,true);
            d.label(s.online?s.name:tr(L"Нет устройства",L"No device"),308,121,263,44,29.5f,white,0,false,L"Georgia");
            tray(309,176,256,71);
            d.line(443,187,443,236,0x655740,.85f);
            d.label(L"DPI",325,183,100,18,12,brass,0,true);
            d.label(tr(L"ПРОФИЛЬ",L"PROFILE"),462,183,93,18,12,brass,0,true);
            d.label(s.dpi?number(s.dpi):L"—",324,200,110,38,28,amber,0,true,L"Georgia");
            d.label(profile(),461,200,88,38,28,amber,0,true,L"Georgia");
            d.divider(310,265,255);
            d.label(L"LIGHTSYNC",311,278,134,23,15.5f,gold,0,true);
            d.label(lighting(),311,301,148,21,14,s.glow>0?white:muted);
            if(hot==Toggle)d.box(465,274,102,54,23,0xffda97,20);
            d.rocker(474,280,rock,s.rgb());
            add(Toggle,308,274,259,56,tr(L"Переключить подсветку. Статус по профилю или команде Aether.",L"Toggle lighting. State based on profile or Aether command."),s.rgb()&&!busy);
        }else{
            W tabs[]={tr(L"Подсветка",L"Lighting"),tr(L"Сенсор",L"Sensor"),tr(L"Профили",L"Profiles"),tr(L"Настройки",L"Settings")};
            for(int j=0;j<4;j++)button(Tab1+j,32+j*136.f,92,128,33,tabs[j],page==j+1);
            bool can=s.writes()&&!busy;
            if(page==1){
                auto &sc=opt.scene;
                caption(tr(L"LIGHTSYNC    /    ВСЕ СВЕТОДИОДЫ",L"LIGHTSYNC    /    ALL LEDS"),140);
                int ids[]={1,10,3};
                for(int j=0;j<3;j++){
                    W names[]={tr(L"Постоянный",L"Fixed colour"),tr(L"Дыхание",L"Breathing"),tr(L"Цикл цветов",L"Colour cycle")};
                    button(Fixed+j,33+j*181.f,170,172,34,names[j],sc.effect==ids[j],s.lights.allows(ids[j]));
                }
                int palette[]={0xff8b30,0xffce74,0xfff5cc,0xf34245,0xf87cbc,0x9d68ff,0x4a87ff,0x20cbf8,0x3de7c3,0x89db4e};
                for(int j=0;j<10;j++){
                    float x=49+j*35.f;d.disc(x,239,14,0x040807);
                    d.disc(x,239,11,palette[j],sc.effect==3?65:255);
                    d.ring(x,239,14,hot==ColorBase+j||sc.rgb==palette[j]?white:0x8c714a,sc.rgb==palette[j]?2.5f:1.f);
                    add(ColorBase+j,x-14,225,28,28,L"#"+hex(palette[j]),sc.effect!=3);
                }
                button(Pick,397,222,169,34,L"#"+hex(sc.rgb)+L"    …",false,sc.effect!=3,tr(L"Выбрать цвет",L"Choose colour"));
                for(int j=0;j<2;j++){
                    float y=273+j*45.f;
                    d.label(j?tr(L"Период эффекта",L"Effect period"):tr(L"Яркость",L"Brightness"),35,y,188,34,15,white);
                    d.label(j?number(sc.period)+tr(L" мс",L" ms"):number(sc.brightness)+L"%",218,y,102,34,16,gold,2,true);
                    bool enabled=!j||sc.effect!=1;
                    button(j?Faster:Dim,345,y,42,33,L"−",false,enabled);
                    button(j?Slower:Bright,524,y,42,33,L"+",false,enabled);
                    d.box(399,y+14,113,5,2.5f,0x030504);
                    float v=j?(sc.period-1000)/9000.f:sc.brightness/100.f;
                    d.box(399,y+14,113*v,5,2.5f,enabled?amber:0x6a5c43);
                    d.metal(399+113*v,y+16,6,!enabled);
                    add(j?PeriodTrack:BrightnessTrack,393,y+4,125,25,j?tr(L"Период",L"Period"):tr(L"Яркость",L"Brightness"),enabled);
                }
                button(Release,33,378,257,36,tr(L"Вернуть свет профиля",L"Return control to mouse"),false,s.owned&&can);
                button(Apply,301,378,265,36,tr(L"Применить эффект",L"Apply effect"),true,can&&s.rgb()&&s.lights.allows(sc.effect));
            }else if(page==2){
                auto cur=s.current();
                caption(tr(L"УРОВНИ ПРОФИЛЯ",L"ONBOARD STAGES"),137);
                for(int j=0;j<5;j++){
                    int v=cur?cur->levels[j]:0;
                    button(StageBase+j,33+j*108.f,165,101,33,v?number(v):L"—",v>0&&s.dpi==v,can&&cur&&s.accepts(v),tr(L"Перейти к уровню DPI мыши",L"Switch hardware DPI stage"));
                }
                caption(tr(L"БЫСТРЫЕ ЗНАЧЕНИЯ AETHER",L"AETHER PRESETS"),207);
                for(int j=0;j<5;j++)button(PresetBase+j,33+j*108.f,234,101,32,number(opt.presets[j]),selectedPreset==j,true,tr(L"Выбрать для редактирования",L"Select for editing"));
                button(Minus,33,281,39,34,L"−",false,s.step>0);
                d.label(number(editDpi)+L" DPI",78,281,110,34,17,gold,1,true);
                button(Plus,195,281,39,34,L"+",false,s.step>0);
                button(SaveDpi,248,281,149,34,tr(L"Запомнить",L"Store preset"),false,s.accepts(editDpi));
                button(SetDpi,411,281,155,34,tr(L"Применить DPI",L"Apply DPI"),true,can&&s.accepts(editDpi));
                caption(tr(L"ЧАСТОТА ОПРОСА",L"REPORT RATE"),331);
                auto hz=[&](int t){return t?number(1000/t)+tr(L" Гц",L" Hz"):L"—";};
                d.label(tr(L"Сейчас  ",L"Now  ")+(s.dpi?number(s.dpi):L"—")+L" DPI  ·  "+hz(s.rate),260,330,305,24,14,white,2);
                int ms[]={8,4,2,1};
                for(int j=0;j<4;j++)button(Rate1+j,33+j*94.f,367,87,35,hz(ms[j]),editRate==ms[j],s.rateOK(ms[j]));
                button(SetRate,411,367,155,35,s.mode==1?tr(L"Профиль…",L"Profile…"):tr(L"Применить",L"Apply rate"),true,
                       can&&s.rateOK(editRate)&&editRate!=s.rate&&(s.mode==1||s.mode==2),
                       tr(L"Частота зависит от профиля. Проверьте выбранный профиль перед применением.",L"Rate belongs to a profile. Check the target before applying."));
                if(s.mode==1)d.label(tr(L"Выбрано   ",L"Selected   ")+hz(editRate)+tr(L"     ·     Сейчас активен профиль №",L"     ·     Current profile #")+number(s.active),34,406,531,21,12.5f,muted);
            }else if(page==3){
                auto &m=s.slots[slot-1];
                for(int j=0;j<5;j++){
                    auto &entry=s.slots[j];
                    button(SlotBase+j,33+j*108.f,140,101,30,L"0"+number(j+1)+(s.active==j+1?L"   ◆":entry.valid&&!entry.enabled?L"   ×":L""),slot==j+1,entry.valid,entry.name.empty()?tr(L"Профиль мыши",L"Onboard profile"):entry.name);
                }
                auto dpi=[&](int i){return i>=0&&i<5?number(m.levels[i]):L"—";};
                d.label(L"DPI Shift   "+dpi(m.shift)+L"    /    "+tr(L"Базовый   ",L"Default   ")+dpi(m.standard),34,176,351,30,14,gold,0,true);
                button(Shift,410,178,156,27,L"G-Shift",showShift,m.valid);
                tray(33,213,533,128);
                for(int j=0;j<11;j++){
                    float x=45+j/4*177.f,y=219+j%4*29.f;
                    d.label(number(j+1),x,y,24,25,12.5f,brass,0,true);
                    d.label(m.valid?binding((showShift?m.shifted:m.buttons)[j]):L"—",x+28,y,127,25,13.5f,white);
                }
                button(More,33,354,118,31,tr(L"Боковые…",L"PC buttons…"));
                button(Dump,161,354,112,31,tr(L"Копия…",L"Back up…"),false,!busy&&s.stored,tr(L"Сохранить все 16 секторов",L"Save all 16 sectors"));
                button(Restore,283,354,134,31,tr(L"DPI из копии…",L"Recover DPI…"),false,!busy,tr(L"Загрузить уровни и частоту выбранного профиля в Aether",L"Import stages and rate into Aether from a backup"));
                button(Activate,427,354,139,31,tr(L"Активировать",L"Activate"),true,can&&m.enabled&&s.active!=slot&&s.mode==1);
                d.label(tr(L"◆  Активен     ×  Отключён     ·     Частота задаётся в разделе «Сенсор»",L"◆  Active     ×  Disabled     ·     Set the rate on the Sensor tab"),34,390,531,26,13,muted);
            }else if(page==4){
                int ids[]={Language,Animation,Hotkey,Startup,ToTray};
                W labels[]={tr(L"Язык интерфейса",L"Language"),tr(L"Движение стрелки и тумблера",L"Animate dial and switch"),tr(L"Переключать свет по Ctrl + Alt + L",L"Toggle lights with Ctrl + Alt + L"),tr(L"Запускать в трее вместе с Windows",L"Start with Windows in the tray"),tr(L"При закрытии оставлять в трее",L"Close to tray")};
                bool vals[]={false,opt.animate,opt.hotkey,login,opt.hide};
                for(int i=0;i<5;i++){
                    float y=140+i*38.f;
                    d.label(labels[i],35,y,376,29,15,white);
                    button(ids[i],420,y,145,29,!i?(opt.ru?L"Русский":L"English"):vals[i]?tr(L"Вкл.",L"On"):tr(L"Выкл.",L"Off"),vals[i]);
                }
                d.label(tr(L"Предупреждать о низком заряде",L"Low battery warning"),35,330,368,29,15,white);
                button(LimitDn,420,330,35,29,L"−");button(LimitUp,530,330,35,29,L"+");
                d.label(number(opt.threshold)+L"%",458,330,68,29,15,gold,1,true);
                button(Export,33,376,110,35,tr(L"Экспорт…",L"Export…"));
                button(Import,151,376,110,35,tr(L"Импорт…",L"Import…"));
                button(Diagnostics,269,376,169,35,opt.diagnostic?tr(L"Журнал включён",L"Logging on"):tr(L"Журнал выключен",L"Logging off"),opt.diagnostic,!busy,tr(L"Включить или выключить локальную диагностику HID++",L"Toggle local HID++ diagnostics"));
                button(LogFile,446,376,120,35,tr(L"Открыть",L"Open log"),false,true,L"AetherControl.log");
            }else{
                caption(tr(L"БОКОВЫЕ КНОПКИ WINDOWS",L"WINDOWS SIDE BUTTONS"),147);
                d.label(tr(L"Назначения действуют для всех мышей, пока работает Aether.",L"These mappings affect all mice while Aether runs."),34,177,532,26,14.5f,white);
                for(int i=0;i<2;i++){
                    float y=220+i*57.f;
                    d.label(i?tr(L"Вперёд  ·  X2",L"Forward  ·  X2"):tr(L"Назад  ·  X1",L"Back  ·  X1"),36,y,181,37,16,gold);
                    button(Back+i,222,y,343,37,capture==Back+i?tr(L"Нажмите сочетание…",L"Press a shortcut…"):bindName(i?opt.forward:opt.back)+L"    ▾",capture==Back+i);
                }
                d.label(tr(L"Поддерживаются A–Z, 0–9 и F1–F12 с Ctrl, Alt и Shift.",L"Use A–Z, 0–9 or F1–F12 with Ctrl, Alt and Shift."),34,331,531,30,14,muted);
                button(ProfileSelect,33,377,533,35,tr(L"Вернуться к профилям",L"Return to profiles"));
            }
        }
        float fy=float(h-59);
        d.divider(29,fy,542);
        d.lamp(40,fy+26,!note.empty()||s.blocked||s.status>3?amber:s.online?green:brass,!starting);
        d.label(status(),56,fy+10,293,32,14.5f,white);
        button(Expand,359,fy+9,207,34,page?tr(L"‹   К прибору",L"‹   Dashboard"):tr(L"Управление    ›",L"Control panel   ›"));
    }
};
}
