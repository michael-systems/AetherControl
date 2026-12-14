#pragma once
#include "transport.hpp"
namespace ac {
struct Scene {
    int effect=1, rgb=0xff963f, brightness=75, period=4000;
    bool operator==(const Scene&)const=default;
};
struct Lights {
    int feature=0, owner=-1, flags=-1;
    std::array<int,11> slots{};
    Lights(){slots.fill(-1);}
    bool allows(int id)const{return feature>0&&id>=0&&id<=10&&slots[id]>=0;}
};
inline Lights inspectLights(Hid& io,int idx){
    Lights l;
    if(!idx||io.call(idx,0,{255,255})[2]!=1)return l;
    auto info=io.call(idx,0,{0,255});
    if(info[0]!=0||info[4]>12)return l;
    for(byte k=0;k<info[4];k++){
        auto d=io.call(idx,0,{0,k});
        int id=be(&d[2]);
        if(!d[0]&&d[1]==k&&(id==0||id==1||id==3||id==10))l.slots[id]=k;
    }
    l.feature=idx;
    auto mode=io.call(idx,5);
    l.owner=mode[1];l.flags=mode[2];
    return l;
}
inline Data encodeLight(const Lights& l,Scene s){
    if(s.rgb<0||s.rgb>0xffffff||!l.allows(s.effect)||s.brightness<1||s.brightness>100||s.period<1000||s.period>10000)
        throw Failure("unsupported lighting parameters");
    Data a{0,byte(l.slots[s.effect])}; // 0x8071 bit 0 = select RAM, bit 1 = select non-volatile storage.
    a[12]=0x01;
    if(s.effect==1||s.effect==10)
        for(int n=0;n<3;n++){
            int channel=(s.rgb>>(16-8*n))&255;
            a[2+n]=byte(s.effect==1 ? (channel*s.brightness+50)/100 : channel);
        }
    if(s.effect==1)a[5]=2;
    if(s.effect==10||s.effect==3){
        int off=s.effect==10?5:7;
        a[off]=byte(s.period>>8);a[off+1]=byte(s.period);
        a[s.effect==10?8:9]=byte(s.brightness%100);
    }
    return a;
}
inline void relinquish(Hid& io,int idx){
    if(!idx||conflicting())throw Failure("ownership conflict");
    auto now=io.call(idx,5);
    Trace::log("RGB release before=%d/%d",now[1],now[2]);
    if(now[1]==0)return;
    if(now[1]!=1||now[2]!=5)throw Failure("foreign lighting");
    io.call(idx,5,{1,0,0});
    auto reply=io.call(idx,5);
    Trace::log("RGB release immediate=%d/%d",reply[1],reply[2]);
    Sleep(180);reply=io.call(idx,5);
    Trace::log("RGB release delayed=%d/%d",reply[1],reply[2]);
    if(reply[1]!=0)throw Failure("release failed");
}
inline void setLight(Hid& io,const Lights& l,Scene scene,bool alreadyOurs){
    auto a=encodeLight(l,scene);
    if(conflicting()||!target(io.identify())||io.feature(0x8071)!=l.feature)throw Failure("target changed");
    auto owner=io.call(l.feature,5);
    if(owner[1] && (!alreadyOurs||owner[1]!=1||owner[2]!=5))throw Failure("foreign lighting");
    try{
        if(!owner[1])io.call(l.feature,5,{1,1,5});
        auto mode=io.call(l.feature,5);
        if(mode[1]!=1||mode[2]!=5)throw Failure("software control not confirmed");
        Trace::log("RGB requested effect=%d slot=%d rgb=%06X brightness=%d period_ms=%d RAM=%d",scene.effect,a[1],scene.rgb,scene.brightness,scene.period,a[12]);
        io.call(l.feature,1,a);
        auto state=io.call(l.feature,5);
        Trace::log("RGB immediate owner=%d/%d live_effect=unavailable",state[1],state[2]);
        Sleep(185);
        state=io.call(l.feature,5);
        Trace::log("RGB delayed owner=%d/%d live_effect=unavailable",state[1],state[2]);
        if(state[1]!=1||state[2]!=5)throw Failure("RGB control lost");
    }catch(...){
        try{relinquish(io,l.feature);}catch(...){}
        throw;
    }
}
}
