#include "settings.hpp"
#include "g502.hpp"
#include <cassert>
using namespace ac;
static int checks=0;
#define check(...) do{checks++; if(!(__VA_ARGS__)){fprintf(stderr,"test failed on line %d\n",__LINE__);return 1;}}while(false)
int main(){
    check(target("G502 X PLUS"));check(!target("G502 X"));check(!target("G502 LIGHTSPEED"));
    check(checksum(reinterpret_cast<const byte*>("123456789"),9)==0x29b1);
    check(layout({1,5,1,5,2,11,16,0,255}));check(!layout({1,5,1,5,2,11,16,1,0}));
    Sector sector{};sector[0]=1;sector[1]=2;sector[2]=0;sector[3]=32;sector[4]=3;
    sector[32]=0x80;sector[33]=1;sector[35]=1;sector[219]=15;
    auto crc=checksum(sector.data(),253);sector[253]=byte(crc>>8);sector[254]=byte(crc);
    auto slot=decodeSlot(sector,1,true);
    check(slot.valid&&slot.enabled&&slot.levels[0]==800&&slot.led==15&&slot.buttons[0]==0x80010001);
    check(slot.crc==crc&&Slot{}.crc<0);
    sector[44]^=2;check(!decodeSlot(sector,1,true).valid);
    Image img{};check(!img.mapped(0)&&!img.mapped(-1)&&!img.mapped(6));
    Lights l;l.feature=9;l.slots[0]=0;l.slots[1]=1;l.slots[10]=2;l.slots[3]=3;
    auto ram=[](Data p){p[12]=1;return p;};
    check(encodeLight(l,{0})==ram({}));
    check(encodeLight(l,{1,0xff8040,50,4000})==ram({0,1,128,64,32,2}));
    check(encodeLight(l,{10,0xff8040,50,4000})==ram({0,2,255,128,64,15,160,0,50}));
    check(encodeLight(l,{3,0xff8040,50,4000})==ram({0,3,0,0,0,0,0,15,160,50}));
    for(int i:{0,1,3,10})for(int b=1;b<=100;b++)check(encodeLight(l,{i,0xabcdef,b,2000})[12]==1);
    for(auto c:{Scene{9},Scene{1,0,0},Scene{3,1,100,0},Scene{-1}}){
        bool failed=false;try{encodeLight(l,c);}catch(const Failure&){failed=true;}check(failed);
    }
    State s;check(!s.writes());s.online=true;s.blocked=true;check(!s.writes());
    s.blocked=false;s.lights=l;s.lights.owner=3;check(!s.rgb());s.owned=true;check(s.rgb());
    s.rates=0x8b;check(s.rateOK(1)&&s.rateOK(2)&&s.rateOK(4)&&s.rateOK(8));
    check(!s.rateOK(3)&&!s.rateOK(0)&&!s.rateOK(9));
    s.minimum=100;s.maximum=25600;s.step=50;
    check(s.accepts(100)&&s.accepts(25600)&&!s.accepts(90)&&!s.accepts(25700)&&!s.accepts(115));
    Options cfg;check(cfg.validate());cfg.scene.brightness=101;check(!cfg.validate());cfg.scene.brightness=40;
    check(!cfg.ru);
    cfg.threshold=3;check(!cfg.validate());cfg.threshold=15;
    cfg.diagnostic=true;cfg.light={123,true,true,{10,0xff0000,64,3500}};
    check(cfg.light.desired()&&cfg.light.requested().effect==0);
    auto name=folder()+L"unit-"+timeName()+L".cfg";
    check(cfg.save(name));auto copy=Options::read(name);check(copy&&copy->serialize()==cfg.serialize());
    check(DeleteFileW(name.c_str()));
    for(bool ru:{true,false}){
        cfg.ru=ru;
        check(cfg.save(name));
        auto restart=Options::read(name);
        check(restart&&restart->ru==ru&&restart->serialize()==cfg.serialize());
    }
    check(DeleteFileW(name.c_str()));
    std::string v1="Aether-1\n1 1 0 1 15\n3 255 70 3000\n400 800 1200 1600 3200\n0 0\n";
    saveNew(name,v1.data(),DWORD(v1.size()));
    auto old=Options::read(name);
    check(old&&old->scene.effect==3&&!old->light.desired()&&!old->diagnostic);
    check(DeleteFileW(name.c_str()));
    check(old&&old->ru);
    saveNew(name,"bad",3);
    check(!Options::read(name));
    check(!cfg.save(name)&&!Options::read(name));
    check(DeleteFileW(name.c_str()));
    cfg.light.unit=0;check(!cfg.validate());cfg.light.unit=123;
    cfg.light.off=false;check(cfg.light.requested().effect==10);
    check(std::string(hidMessage(2))=="INVALID_ARGUMENT");
    auto diagnostic=name+L".log";
    std::string filled(Trace::limit,'a');saveNew(diagnostic,filled.data(),DWORD(filled.size()));
    {
        Trace trace(diagnostic);trace.identity=2;trace.mem=11;
        byte hidden[20]{17,1,2,1};Trace::packet("identity",hidden);check(trace.buffer.empty());
        hidden[2]=11;hidden[3]=0x5a;Trace::packet("memory",hidden);check(trace.buffer.empty());
        Trace::log("rotate");check(trace.flush());
    }
    check(DeleteFileW(diagnostic.c_str()));check(DeleteFileW((diagnostic+L".1").c_str()));
    auto seal=[](Sector& block){
        auto value=checksum(block.data(),253);
        block[253]=byte(value>>8);block[254]=byte(value);
    };
    for(int i=1;i<=5;i++){
        img.blocks[0][(i-1)*4+1]=byte(i);img.blocks[0][(i-1)*4+2]=byte(i<=2);
        img.blocks[i][0]=1;img.blocks[i][32]=0x80;img.blocks[i][33]=1;img.blocks[i][35]=1;
        img.blocks[i][36]=0x80;img.blocks[i][37]=1;img.blocks[i][39]=2;
        img.blocks[i][3]=32;img.blocks[i][4]=3;seal(img.blocks[i]);
    }
    seal(img.blocks[0]);
    check(consistent(img)&&img.enabled(1)&&img.enabled(2)&&!img.enabled(3));
    for(int period:{1,2,4,8}){
        auto next=proposedRate(img,1,2,period);
        check(next.blocks[2][0]==period&&valid(next.blocks[2]));
        check(proposedRate(next,1,2,1).blocks==img.blocks);
        int dispatched=0;transferRate(img,next,1,2,[&](int,Data){dispatched++;});
        check(dispatched==(period==1?0:18));
    }
    for(int test=0;test<5;test++){
        auto clone=img;
        if(test==0){clone.blocks[2][35]=0;seal(clone.blocks[2]);}
        if(test==1)clone.blocks[0][3]^=1;
        bool rejected=false;
        try{proposedRate(clone,1,test==2?1:test==3?3:2,test==4?3:4);}catch(const Failure&){rejected=true;}
        check(rejected);
    }
    // A valid new CRC does not make a changed button or a second sector writable.
    for(int i:{0,1,2,3,4,5,15}){
        auto modified=proposedRate(img,1,2,8);
        modified.blocks[i][50]^=1;seal(modified.blocks[i]);
        bool rejected=false;int calls=0;
        try{transferRate(img,modified,1,2,[&](int,Data){++calls;});}catch(const Failure&){rejected=true;}
        check(rejected&&calls==0);
    }
    for(int bad:{-1,0,6,16}){
        bool rejected=false;int calls=0;
        try{transferRate(img,img,1,bad,[&](int,Data){++calls;});}catch(const Failure&){rejected=true;}
        check(rejected&&calls==0);
    }
    auto bin=folder()+L"unit-"+timeName()+L".bin";
    writeBackup(bin,img);
    G502 device;
    auto stage=device.importSlot(bin,2);
    check(stage&&stage->levels[0]==800);
    check(!device.importSlot(bin,0)&&!device.importSlot(bin,6));
    bool rejected=false;
    try{writeBackup(bin,img);}catch(const Failure&){rejected=true;}
    check(rejected);
    check(DeleteFileW(bin.c_str()));
    img.blocks[3][55]^=1;
    check(!consistent(img));
    saveNew(bin,&img,sizeof img);
    check(!device.importSlot(bin,1));
    check(DeleteFileW(bin.c_str()));
    saveNew(bin,&img,20);
    check(!loadBackup(bin));
    check(DeleteFileW(bin.c_str()));
    printf("%d checks passed, no HID traffic\n",checks);
}
