#pragma once
#include "g502.hpp"
using namespace ac;
struct Sample {
    HWND window{};
    HANDLE mouse=nullptr;
    int total=0;
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
        if(m==WM_INPUT){
            Sample* self=(Sample*)GetWindowLongPtrW(w,GWLP_USERDATA);
            RAWINPUT ri{}; UINT size=sizeof(ri);
            if(self&&GetRawInputData((HRAWINPUT)lp,RID_INPUT,&ri,&size,sizeof(RAWINPUTHEADER))!=UINT(-1)
               &&ri.header.dwType==RIM_TYPEMOUSE&&(ri.data.mouse.lLastX||ri.data.mouse.lLastY)){
                if(!self->mouse){
                    wchar_t path[512]{};UINT n=512;
                    if(GetRawInputDeviceInfoW(ri.header.hDevice,RIDI_DEVICENAME,path,&n)!=UINT(-1)){
                        CharUpperBuffW(path,DWORD(wcslen(path)));
                        if(wcsstr(path,L"VID_046D&PID_C547"))self->mouse=ri.header.hDevice;
                    }
                }
                if(self->mouse&&self->mouse==ri.header.hDevice)self->total++;
            }
        }
        return DefWindowProcW(w,m,wp,lp);
    }
    HWND label{};
    bool foreground=false;
    Sample(bool front=false):foreground(front){
        WNDCLASSW c{};c.lpfnWndProc=proc;c.lpszClassName=L"AetherMotionCheck";c.hInstance=GetModuleHandleW(nullptr);RegisterClassW(&c);
        window=CreateWindowExW(0,c.lpszClassName,L"Aether Control · Измерение частоты",front?WS_CAPTION|WS_BORDER:0,GetSystemMetrics(SM_CXSCREEN)/2-280,65,560,108,front?nullptr:HWND_MESSAGE,nullptr,c.hInstance,nullptr);
        SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(this));
        RAWINPUTDEVICE d{1,2,DWORD(front?0:RIDEV_INPUTSINK),window};
        if(!window||!RegisterRawInputDevices(&d,1,sizeof(d)))throw Failure("Raw Input unavailable");
        if(front){
            label=CreateWindowW(L"STATIC",L"Щёлкните здесь, затем двигайте мышью по кругу",WS_CHILD|WS_VISIBLE|SS_CENTER|SS_CENTERIMAGE,0,0,556,80,window,nullptr,c.hInstance,nullptr);
            ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
        }else label=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"Aether   ·   Двигайте мышью по кругу",WS_POPUP|SS_CENTER|SS_CENTERIMAGE|WS_BORDER,GetSystemMetrics(SM_CXSCREEN)/2-245,55,490,52,nullptr,nullptr,c.hInstance,nullptr);
        SendMessageW(label,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
        ShowWindow(label,SW_SHOWNOACTIVATE);
    }
    void title(W name){SetWindowTextW(label,name.c_str());UpdateWindow(label);}
    void pump(DWORD duration){
        auto until=GetTickCount64()+duration;
        for(;;){
            MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
            auto now=GetTickCount64(); if(now>=until)break;
            MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(until-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
    }
    double measure(){
        pump(120);bool focused=GetForegroundWindow()==window;
        LARGE_INTEGER f{},a{},b{};QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);
        total=0;pump(2000);QueryPerformanceCounter(&b);
        double elapsed=double(b.QuadPart-a.QuadPart)/double(f.QuadPart);
        printf(" count=%d seconds=%.3f motion_hz=%.1f\n",total,elapsed,total/elapsed);fflush(stdout);
        return foreground&&(!focused||GetForegroundWindow()!=window)?0:total/elapsed;
    }
    ~Sample(){DestroyWindow(label);DestroyWindow(window);}
};
