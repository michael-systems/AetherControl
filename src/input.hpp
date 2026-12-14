#pragma once
#include "settings.hpp"
namespace ac {
// Optional session-only XBUTTON translation. No polling and no key logging.
struct SideKeys {
    inline static HHOOK hook=nullptr;
    inline static int back=0,forward=0;
    inline static bool swallowed[2]={};
    static bool emit(int code){
        INPUT ev[10]{};UINT n=0;
        auto mouse=[&](DWORD action,int data=0){auto& e=ev[n++];e.type=INPUT_MOUSE;e.mi.dwFlags=action;e.mi.mouseData=data;};
        auto key=[&](int vk,bool up){auto& e=ev[n++];e.type=INPUT_KEYBOARD;e.ki.wVk=WORD(vk);e.ki.dwFlags=up?KEYEVENTF_KEYUP:0;};
        if(code==1){mouse(MOUSEEVENTF_MIDDLEDOWN);mouse(MOUSEEVENTF_MIDDLEUP);}
        else if(code==2||code==3){mouse(MOUSEEVENTF_XDOWN,code-1);mouse(MOUSEEVENTF_XUP,code-1);}
        else if(code==4||code==5){mouse(MOUSEEVENTF_WHEEL,code==4?120:-120);}
        else{
            int held[3]{},count=0;
            for(int vk:{VK_CONTROL,VK_SHIFT,VK_MENU}){
                int flag=vk==VK_CONTROL?256:vk==VK_SHIFT?512:1024;
                if((code&flag)&&!(GetAsyncKeyState(vk)&0x8000)){held[count++]=vk;key(vk,false);}
            }
            key(code&255,false);key(code&255,true);
            while(count)key(held[--count],true);
        }
        return n&&SendInput(n,ev,sizeof(INPUT))==n;
    }
    static LRESULT CALLBACK filter(int code,WPARAM msg,LPARAM lp){
        if(code==HC_ACTION&&(msg==WM_XBUTTONDOWN||msg==WM_XBUTTONUP)){
            auto p=reinterpret_cast<MSLLHOOKSTRUCT*>(lp);
            int i=HIWORD(p->mouseData)-1;
            if((i==0||i==1)&&!(p->flags&LLMHF_INJECTED)){
                if(msg==WM_XBUTTONUP&&swallowed[i]){swallowed[i]=false;return 1;}
                int action=i?forward:back;
                if(msg==WM_XBUTTONDOWN&&action&&emit(action)){swallowed[i]=true;return 1;}
            }
        }
        return CallNextHookEx(nullptr,code,msg,lp);
    }
    static bool update(int a,int b){
        back=a;forward=b;
        if(!a&&!b){if(hook)UnhookWindowsHookEx(hook);hook=nullptr;return true;}
        if(!hook)hook=SetWindowsHookExW(WH_MOUSE_LL,filter,GetModuleHandleW(nullptr),0);
        return hook!=nullptr;
    }
};
}
