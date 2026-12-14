#include "sample.hpp"
int main(){
  try{
    auto paths=discover();
    if(paths.size()!=1||paths.front().pid!=0xc547||conflicting())throw Failure("target or conflict");
    Sample w; w.pump(2000);
    Hid io(paths[0]);if(!target(io.identify()))throw Failure("identity");
    auto m=io.feature(0x8100),r=io.feature(0x8060),s=io.feature(0x2201);
    if(!m||!r||!s||io.call(m,2)[0]!=1||io.call(m,4)[1]!=1||io.call(r,1)[0]!=1||io.call(r,0)[0]!=0x8b)throw Failure("changed baseline");
    auto snapshot=loadBackup(L"private\\002-before.bin");
    if(!snapshot||readImage(io,m).blocks!=snapshot->blocks)throw Failure("memory differs");
    auto dpi=[&](){auto d=io.call(s,2);return be(&d[1]);};
    if(dpi()!=800||io.call(m,11)[0]!=0)throw Failure("unexpected DPI");
    for(int i:{1,2}){
        auto slot=decodeSlot(snapshot->blocks[i],i,snapshot->enabled(i));
        if(!slot.enabled||slot.buttons[0]!=0x80010001||slot.buttons[1]!=0x80010002)throw Failure("unsafe profile");
    }
    auto safe=[&](){if(conflicting()||!target(io.identify())||io.call(m,2)[0]!=1)throw Failure("target changed");};
    auto restore=[&](){
        safe();if(io.call(m,4)[1]!=1){io.call(m,3,{0,1});w.pump(180);}
        if(io.call(m,11)[0]!=0||dpi()!=800)io.call(m,12,{0});
        if(dpi()!=800)io.call(s,3,{0,3,32});
        if(io.call(r,1)[0]!=1)io.call(r,2,{1});
        w.pump(300);
        printf("restored profile=%d dpi=%d stage=%d interval=%d mode=%d\n",io.call(m,4)[1],dpi(),io.call(m,11)[0],io.call(r,1)[0],io.call(m,2)[0]);
    };
    try{
      for(byte ms:{8,4,2,1}){
        safe();
        w.title(L"Aether   ·   "+std::to_wstring(1000/ms)+L" Гц   ·   Продолжайте двигать мышью");
        printf("profile=%d request 8060/2=%d ms ",io.call(m,4)[1],ms);
        try{auto d=io.call(r,2,{ms});printf("ACK %02x ",d[0]);}
        catch(const Failure&e){printf("error %s ",e.what());}
        printf("immediate=%d ",io.call(r,1)[0]);w.pump(380);
        printf("delayed=%d ",io.call(r,1)[0]);w.measure();
        printf("refresh=%d ms\n",io.call(r,1)[0]);
      }
      safe();w.title(L"Aether   ·   1200 DPI, затем 800   ·   Продолжайте движение");
      try{io.call(s,3,{0,4,176});w.pump(500);printf("requested 1200 DPI read %d\n",dpi());w.pump(1500);}
      catch(const Failure&e){puts(e.what());}
      restore();
      safe(); w.title(L"Aether   ·   Профиль 2   ·   Двигайте мышью по кругу");
      io.call(m,3,{0,2});w.pump(400);
      printf("profile=%d interval=%d dpi=%d",io.call(m,4)[1],io.call(r,1)[0],dpi());w.measure();
      restore();w.title(L"Aether   ·   Профиль 1   ·   Последний замер");w.measure();
    }catch(...){
        for(int j=0;j<3;j++)try{restore();break;}catch(...){Sleep(300);}
        throw;
    }
    w.title(L"Aether   ·   Готово, проверяю память");
    printf("same memory=%d\n",readImage(io,m).blocks==snapshot->blocks);
    return 0;
  }catch(const Failure&e){puts(e.what());return 2;}
}
