#pragma once
#include <windows.h>
#include <string>
#include <cstdio>
#include <cstdarg>
namespace ac {
inline const char* hidMessage(int code){
    switch(code){
    case 1:return "UNKNOWN";case 2:return "INVALID_ARGUMENT";case 3:return "OUT_OF_RANGE";
    case 4:return "HARDWARE_ERROR";case 5:return "LOGITECH_INTERNAL / NOT_ALLOWED";
    case 6:return "INVALID_FEATURE_INDEX";case 7:return "INVALID_FUNCTION_ID";
    case 8:return "BUSY";case 9:return "UNSUPPORTED";default:return "UNMAPPED";
    }
}
// Only the thread running the current request collects diagnostic lines.
struct Trace {
    static constexpr unsigned limit=256*1024;
    inline static thread_local Trace* current=nullptr;
    int mem=-1,identity=-1;
    std::wstring file;
    std::string buffer;
    Trace* previous;
    explicit Trace(const std::wstring& path):file(path),previous(current){
        current=file.empty()?nullptr:this;
    }
    Trace(const Trace&)=delete;
    ~Trace(){flush();current=previous;}
    static void log(const char* fmt,...){
        if(!current||current->buffer.size()>48000)return;
        SYSTEMTIME t{};GetLocalTime(&t);
        char b[640]{};int n=sprintf_s(b,"%04u-%02u-%02u %02u:%02u:%02u.%03u ",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
        va_list args;va_start(args,fmt);vsnprintf_s(b+n,sizeof(b)-n,_TRUNCATE,fmt,args);va_end(args);
        current->buffer+=b;current->buffer+="\r\n";
    }
    static void packet(const char* direction,const unsigned char* data){
        if(!current)return;
        int index=data[2],fn=data[3]>>4;
        // No profile payloads, unit IDs or button mapping bytes in the log.
        if(index==current->mem&&(fn==5||fn==7))return;
        if(index==current->identity)return;
        char h[64]{};
        for(unsigned i=0;i<20;i++)sprintf_s(h+3*i,sizeof(h)-3*i,"%02X ",data[i]);
        log("%s %s",direction,h);
    }
    bool flush(){
        if(buffer.empty()||file.empty())return true;
        WIN32_FILE_ATTRIBUTE_DATA info{};
        if(GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&info)){
            if(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)return false;
            if(info.nFileSizeHigh||info.nFileSizeLow>limit-buffer.size())
                if(!MoveFileExW(file.c_str(),(file+L".1").c_str(),MOVEFILE_REPLACE_EXISTING))return false;
        }
        HANDLE h=CreateFileW(file.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        DWORD n=0;
        bool ok=WriteFile(h,buffer.data(),DWORD(buffer.size()),&n,nullptr)&&n==buffer.size();
        CloseHandle(h);buffer.clear();return ok;
    }
};
}
