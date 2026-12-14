#include "memory.hpp"
#include "lighting.hpp"
using namespace ac;
int wmain(int argc,wchar_t** argv){
  if(argc!=2)return 1;
  try{
    auto es=discover();if(es.size()!=1||conflicting())throw Failure("conflicting or ambiguous");
    Hid io(es.front());
    for(int j=0;;j++){
      try{if(target(io.identify()))break;throw Failure("identity");}
      catch(const Failure& e){if(j>=5)throw;puts(e.what());Sleep(700);}
    }
    int m=io.feature(0x8100),x=io.feature(0x8071);
    auto l=inspectLights(io,x);
    printf("owner %d, flags %d, mode %d\n",l.owner,l.flags,io.call(m,2)[0]);
    if(!wcscmp(argv[1],L"recover")){
        auto original=loadBackup(L"private\\002-before.bin");
        if(!original||readImage(io,m).blocks!=original->blocks)throw Failure("wrong baseline");
        if((l.owner==3||l.owner==1)&&l.flags==5&&!conflicting())io.call(x,5,{1,0,0});
        Sleep(400);auto ctrl=io.call(x,5);printf("current %d/%d\n",ctrl[1],ctrl[2]);
        auto a=loadBackup(L"private\\002-before.bin");
        printf("memory unchanged=%d\n",a&&readImage(io,m).blocks==a->blocks);return 0;
    }
    if(!m||!x||l.owner!=0||io.call(m,2)[0]!=1)throw Failure("need onboard and uncontested RGB");
    auto base=readImage(io,m);if(!consistent(base))throw Failure("CRC");
    auto orig=loadBackup(L"private\\G502X-original.bin");
    printf("same as original %d profile %d\n",orig&&orig->blocks==base.blocks,io.call(m,4)[1]);
    if(!wcscmp(argv[1],L"first"))writeBackup(L"private\\002-before.bin",base);
    auto start=loadBackup(L"private\\002-before.bin");if(!start||start->blocks!=base.blocks)throw Failure("baseline");
    byte control=!wcscmp(argv[1],L"eco")?1:3;
    auto run=[&](int effect,int rgb,int b,int ms){
        if(conflicting())throw Failure("conflict");
        auto data=encodeLight(l,{effect,rgb,b,2600});data[12]=1;
        io.call(x,1,data);auto owner=io.call(x,5);
        printf("effect %d rgb %06x brightness %d control %d/%d\n",effect,rgb,b,owner[1],owner[2]);fflush(stdout);
        Sleep(ms);
    };
    auto release=[&](){for(int i=0;i<3;i++)try{
           auto cur=io.call(x,5);
           if(cur[1]==control&&cur[2]==5&&!conflicting())io.call(x,5,{1,0,0});
           if(!io.call(x,5)[1])return;
       } catch(const Failure&){Sleep(350);}throw Failure("return not confirmed");};
    try{
        io.call(x,5,{1,control,5});
        run(0,0,100,3200);run(1,0xff0000,100,3500);
        if(!wcscmp(argv[1],L"full")||control==1){
           run(1,0x00ff00,100,3500);run(1,255,100,3500);run(1,255,8,3500);
           run(3,0,100,6500);run(10,0xff0000,100,6500);run(0,0,100,4000);
        }
        release();
    }catch(...){release();throw;}
    printf("owner=%d mode=%d same memory=%d\n",io.call(x,5)[1],io.call(m,2)[0],readImage(io,m).blocks==base.blocks);
    return 0;
  }catch(const Failure&e){puts(e.what());return 2;}
}
