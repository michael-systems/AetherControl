#include "memory.hpp"
#include "lighting.hpp"
using namespace ac;
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    try{
        for(auto& ep:discover()){
            Hid io(ep);
            if(conflicting()||!target(io.identify()))continue;
            int idx=io.feature(0x8100);
            auto l=inspectLights(io,io.feature(0x8071));
            if(l.owner!=0||l.flags!=0||io.call(idx,2)[0]!=1)return 3;
            Image baseline{};
            Handle f(CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
            DWORD n=0;
            if(!f.valid()||!ReadFile(f.h,&baseline,sizeof baseline,&n,nullptr)||n!=sizeof baseline||
               readImage(io,idx).blocks!=baseline.blocks)return 4;
            auto profile=io.call(idx,4);
            printf("baseline matches, active %d\n",profile[1]);
            setLight(io,l,Scene{0},false);
            puts("volatile off acknowledged");
            Sleep(2200);
            try{relinquish(io,l.feature);}
            catch(const Failure&){Sleep(150);relinquish(io,l.feature);}
            puts("onboard ownership confirmed");
            if(io.call(idx,4)!=profile||readImage(io,idx).blocks!=baseline.blocks)return 5;
            puts("active profile and entire user memory unchanged");
            return 0;
        }
    }catch(const Failure& e){puts(e.what());}
    return 2;
}
