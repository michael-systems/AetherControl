#pragma once
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <array>
#include <vector>
#include <string>
#include <memory>
#include <optional>
#include <stdexcept>
#include <cstdio>
#include <cstdint>
#include "trace.hpp"
namespace ac {
using byte = unsigned char;
using Data = std::array<byte,16>;
using Bytes = std::vector<byte>;
using W = std::wstring;
inline int be(const byte *b){ return b[0]*256+b[1]; }
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE v=nullptr):h(v){}
    ~Handle(){ if(valid()) CloseHandle(h); }
    bool valid() const { return h && h!=INVALID_HANDLE_VALUE; }
    Handle(const Handle&)=delete;
};
struct Endpoint { W path; int pid,slot; };
inline std::vector<Endpoint> discover(bool verbose=false){
    std::vector<Endpoint> out;
    GUID guid{}; HidD_GetHidGuid(&guid);
    auto list=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(list==INVALID_HANDLE_VALUE) return out;
    SP_DEVICE_INTERFACE_DATA di{}; di.cbSize=sizeof(di);
    for(DWORD i=0;SetupDiEnumDeviceInterfaces(list,nullptr,&guid,i,&di);i++){
        DWORD n=0; SetupDiGetDeviceInterfaceDetailW(list,&di,nullptr,0,&n,nullptr);
        if(!n) continue;
        Bytes buf(n);
        auto d=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        d->cbSize=sizeof(*d);
        if(!SetupDiGetDeviceInterfaceDetailW(list,&di,d,n,nullptr,nullptr)) continue;
        W path=d->DevicePath;
        if(path.find(L"vid_046d")==W::npos && path.find(L"VID_046D")==W::npos) continue;
        Handle h(CreateFileW(path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
        if(!h.valid()) continue;
        HIDD_ATTRIBUTES a{}; a.Size=sizeof(a);
        PHIDP_PREPARSED_DATA pp=nullptr; HIDP_CAPS c{};
        if(!HidD_GetAttributes(h.h,&a)||a.VendorID!=0x046d||!HidD_GetPreparsedData(h.h,&pp)) continue;
        auto ok=HidP_GetCaps(pp,&c); HidD_FreePreparsedData(pp);
        if(ok!=HIDP_STATUS_SUCCESS) continue;
        if(verbose) printf("046D:%04X page %04X usage %04X in=%d out=%d\n",a.ProductID,c.UsagePage,c.Usage,c.InputReportByteLength,c.OutputReportByteLength);
        if((a.ProductID==0xc095||a.ProductID==0xc547) && (c.UsagePage==0xff00||c.UsagePage==0xff43)
            && (c.Usage&255)==2 && c.InputReportByteLength==20 && c.OutputReportByteLength==20)
            out.push_back({path,a.ProductID,a.ProductID==0xc095?255:1});
    }
    SetupDiDestroyDeviceInfoList(list);
    std::stable_sort(out.begin(),out.end(),[](auto&a,auto&b){return a.pid<b.pid;});
    return out;
}
inline void lightingEnvironment(){
    if(!Trace::current)return;
    DWORD enabled=0,size=sizeof enabled;
    LONG code=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Lighting",L"AmbientLightingEnabled",RRF_RT_REG_DWORD,nullptr,&enabled,&size);
    Trace::log("Windows Dynamic Lighting registry=%s (not proof of device ownership)",code==ERROR_SUCCESS?(enabled?"on":"off"):"unknown");
}
inline bool conflicting(){
    Handle p(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    PROCESSENTRY32W e{}; e.dwSize=sizeof(e);
    if(!p.valid()||!Process32FirstW(p.h,&e)){Trace::log("process list unavailable");return true;}
    do {
        for(auto s:{L"lghub_agent.exe",L"lghub.exe",L"LogiTray.exe",L"g502x-control.exe",L"OpenRGB.exe",L"SignalRgb.exe",L"SignalRgbLauncher.exe",L"OpenGHub.exe"})
            if(!_wcsicmp(s,e.szExeFile)){ Trace::log("conflict=%ls",s);return true; }
    }while(Process32NextW(p.h,&e));
    return false;
}
struct Failure : std::runtime_error { using runtime_error::runtime_error; };
struct Hid {
    Endpoint ep;
    Handle dev,event;
    int seq=6;
    std::array<int,256> ids{};
    bool canRetry(int index,int fn,const Data& input)const{
        if(index==0)return fn==0||fn==1;
        switch(ids[byte(index)]){
            case 3:case 5:case 0x1004:return fn==0||fn==1;
            case 0x2201:return fn==1||fn==2;
            case 0x8060:return fn==0||fn==1;
            case 0x8071:return fn==0||(fn==5&&!input[0]);
            case 0x8100:return fn==0||fn==2||fn==4||fn==5||fn==11;
        }
        return false;
    }
    explicit Hid(const Endpoint &e):ep(e),dev(CreateFileW(e.path.c_str(),GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr)),
        event(CreateEventW(nullptr,TRUE,FALSE,nullptr)){
        if(!dev.valid()||!event.valid()) throw Failure("open HID failed");
    }
    void transfer(bool send,byte* p,ULONGLONG end){
        OVERLAPPED ov{}; ov.hEvent=event.h; ResetEvent(event.h);
        DWORD n=0;
        bool ok=send?WriteFile(dev.h,p,20,&n,&ov):ReadFile(dev.h,p,20,&n,&ov);
        if(!ok){
            if(GetLastError()!=ERROR_IO_PENDING) throw Failure("HID disconnected");
            auto now=GetTickCount64();
            if(now>=end||WaitForSingleObject(event.h,DWORD(end-now))!=WAIT_OBJECT_0){
                CancelIoEx(dev.h,&ov);
                GetOverlappedResult(dev.h,&ov,&n,TRUE);
                Trace::log("HID timeout direction=%s",send?"TX":"RX"); throw Failure("HID timeout");
            }
            if(!GetOverlappedResult(dev.h,&ov,&n,FALSE))throw Failure("I/O failed");
        }
        if(n!=20)throw Failure("truncated frame");
    }
    Data call(int index,int fn,Data input={}){
        try{return once(index,fn,input);}
        catch(const Failure& e){
            if(!canRetry(index,fn,input)||(std::string(e.what())!="HID timeout"&&std::string(e.what())!="no matching reply"))throw;
            Trace::log("retrying read once: index=%02X function=%d",index,fn);
            Sleep(80);return once(index,fn,input);
        }
    }
    Data once(int index,int fn,const Data& input){
        byte req[20]={0x11,byte(ep.slot),byte(index),byte((fn<<4)|((seq++%15)+1))};
        std::copy(input.begin(),input.end(),req+4);
        Trace::packet("TX",req);
        auto end=GetTickCount64()+(fn==8?2200:1300);
        transfer(true,req,end);
        while(GetTickCount64()<end){
            byte msg[20]{}; transfer(false,msg,end);
            if(msg[0]!=17||msg[1]!=req[1])continue;
            if(msg[2]==255 && msg[3]==req[2] && msg[4]==req[3]){
                Trace::packet("RX",msg);Trace::log("error=0x%02X %s",msg[5],hidMessage(msg[5]));
                char why[96]{};sprintf_s(why,"HID++ 0x%02X %s",msg[5],hidMessage(msg[5]));
                throw Failure(why);
            }
            if(msg[2]!=req[2]||msg[3]!=req[3])continue;
            Trace::packet("RX",msg);Data result{};std::copy_n(msg+4,16,result.begin());return result;
        }
        throw Failure("no matching reply");
    }
    int feature(int id){
        int idx=call(0,0,{byte(id>>8),byte(id)})[0];
        if(idx)ids[idx]=id;
        if(auto t=Trace::current){
            if(id==0x8100&&idx)t->mem=idx;
            if(id==3&&idx)t->identity=idx;
        }
        Trace::log("feature=%04X index=%02X",id,idx);return idx;
    }
    std::string identify(){
        Data ping=call(0,1,{0,0,0x5d});
        if(ping[0]<2||ping[2]!=0x5d)throw Failure("not HID++ 2");
        int i=feature(5);if(!i)throw Failure("no name interface");
        int len=call(i,0)[0]; std::string name;
        if(len>96)throw Failure("invalid name");
        for(int k=0;k<len;k+=16){
            auto d=call(i,1,{byte(k)});
            name.append(reinterpret_cast<char*>(d.data()),std::min(len-k,16));
        }
        return name;
    }
};
inline bool target(const std::string& s){return s=="G502 X PLUS"||s=="G502 X Plus"||s=="G502 X PLUS Gaming Mouse"; }
}
