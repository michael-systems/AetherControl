#pragma once
#include "model.hpp"
#include <sstream>
#include <charconv>
namespace ac {
inline W number(int n){return std::to_wstring(n);}
inline W hex(unsigned c,int width=6){wchar_t buf[32]{};swprintf_s(buf,L"%0*X",width,c);return buf;}
inline W exePath(){
    W s(32768,0);s.resize(GetModuleFileNameW(nullptr,s.data(),DWORD(s.size())));return s;
}
inline W folder(){W s=exePath();return s.substr(0,s.rfind(L'\\')+1);}
inline W timeName(){
    SYSTEMTIME t{};GetLocalTime(&t);wchar_t b[48]{};
    swprintf_s(b,L"%04d%02d%02d-%02d%02d%02d-%03d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    return b;
}
struct Options {
    bool ru=false,hide=true,animate=true,hotkey=false;
    int threshold=20;
    Scene scene;
    std::array<int,5> presets{400,800,1200,1600,3200};
    int back=0,forward=0;
    bool diagnostic=false;
    LightingChoice light;
    bool validate()const{
        auto &last=light.last;
        if((last.effect!=1&&last.effect!=10&&last.effect!=3)||last.rgb<0||last.rgb>0xffffff||
           last.brightness<1||last.brightness>100||last.period<1000||last.period>10000||
           ((light.off||light.custom)&&!light.unit))return false;
        if(threshold<5||threshold>50||scene.rgb<0||scene.rgb>0xffffff||scene.brightness<1||scene.brightness>100||
           scene.period<1000||scene.period>10000||(scene.effect!=1&&scene.effect!=3&&scene.effect!=10))return false;
        for(int x:presets)if(x<100||x>25600||x%50)return false;
        for(int k:{back,forward})if(k<0||k>0x7ff||(k>5&&((k&255)<'0'||((k&255)>'Z'&&((k&255)<VK_F1||(k&255)>VK_F12)))))return false;
        return true;
    }
    std::string serialize()const{
        std::ostringstream a;
        a<<"Aether-2\n"<<ru<<' '<<hide<<' '<<animate<<' '<<hotkey<<' '<<threshold<<"\n"
        <<scene.effect<<' '<<scene.rgb<<' '<<scene.brightness<<' '<<scene.period<<'\n';
        for(int v:presets)a<<v<<' ';
        a<<'\n'<<back<<' '<<forward<<'\n';
        a<<diagnostic<<' '<<light.unit<<' '<<light.off<<' '<<light.custom<<' '
         <<light.last.effect<<' '<<light.last.rgb<<' '<<light.last.brightness<<' '<<light.last.period<<'\n';
        return a.str();
    }
    static std::optional<Options> read(const W& path){
        Handle h(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        if(!h.valid()||GetFileSize(h.h,nullptr)>1024)return {};
        DWORD len=0;char buf[1025]{};
        if(!ReadFile(h.h,buf,1024,&len,nullptr))return {};
        std::istringstream in(std::string(buf,len));std::string title;
        Options o;
        if(!(in>>title>>o.ru>>o.hide>>o.animate>>o.hotkey>>o.threshold>>o.scene.effect>>o.scene.rgb>>o.scene.brightness>>o.scene.period)||(title!="Aether-1"&&title!="Aether-2"))return {};
        for(auto& d:o.presets)if(!(in>>d))return {};
        if(!(in>>o.back>>o.forward))return {};
        if(title=="Aether-2"){
            auto& l=o.light;
            if(!(in>>o.diagnostic>>l.unit>>l.off>>l.custom>>l.last.effect>>l.last.rgb>>l.last.brightness>>l.last.period))return {};
        }
        if(!o.validate()||(in>>title))return {};
        return o;
    }
    bool save(const W& path)const{
        if(!validate())return false;
        // Preserve an unreadable or malformed original even on a later settings change.
        DWORD attr=GetFileAttributesW(path.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES){
            if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
        }else if((attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!read(path))return false;
        auto str=serialize();
        W tmp=path+L"."+timeName()+L".tmp";
        {
            Handle f(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
            DWORD n=0;
            if(!f.valid()||!WriteFile(f.h,str.c_str(),DWORD(str.size()),&n,nullptr)||n!=str.size()||!FlushFileBuffers(f.h))return false;
        }
        DWORD flags=MOVEFILE_WRITE_THROUGH;
        if(attr!=INVALID_FILE_ATTRIBUTES)flags|=MOVEFILE_REPLACE_EXISTING;
        if(MoveFileExW(tmp.c_str(),path.c_str(),flags))return true;
        DeleteFileW(tmp.c_str());return false;
    }
};
inline W config(){return folder()+L"AetherControl.cfg";}
constexpr auto runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline W launchCmd(){return L"\""+exePath()+L"\" --tray";}
inline bool startup(){
    wchar_t buf[2048]{};DWORD len=sizeof buf;
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"AetherControl",RRF_RT_REG_SZ,nullptr,buf,&len)==ERROR_SUCCESS&&buf==launchCmd();
}
inline bool setStartup(bool on){
    if(!on)return startup()&&RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"AetherControl")==ERROR_SUCCESS;
    auto cmd=launchCmd();
    return RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"AetherControl",REG_SZ,cmd.c_str(),DWORD((cmd.size()+1)*2))==ERROR_SUCCESS;
}
}
