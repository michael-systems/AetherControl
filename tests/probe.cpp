#include "transport.hpp"
using namespace ac;
int main(){
    printf("competing software: %d\n",conflicting());
    for(auto &ep:discover(true))try{
        Hid io(ep);
        auto name=io.identify();
        printf("pid %04X slot %d name '%s'\n",ep.pid,ep.slot,name.c_str());
        if(!target(name))continue;
        for(int id:{0x1004,0x2201,0x2202,0x8060,0x8071,0x8040,0x8100,0x1b04}){
            int idx=io.feature(id);printf("%04X => %02X\n",id,idx); if(!idx)continue;
            auto show=[&](int f,Data a=Data{}){
                auto d=io.call(idx,f,a);printf(" f%d ",f); for(auto b:d)printf(" %02X",b);puts("");return d;
            };
            try{
                if(id==0x1004||id==0x8060){show(0);show(1);}
                if(id==0x2201){show(1);show(2);}
                if(id==0x8100){show(0);show(2);show(4);show(5);show(11);}
                if(id==0x8071){
                    auto count=show(0,{255,255})[2];show(5);
                    for(byte j=0;j<count&&j<4;j++){
                        auto n=show(0,{j,255})[4];
                        for(byte k=0;k<n&&k<16;k++)show(0,{j,k});
                    }
                }
            }catch(const Failure& e){puts(e.what());}
        }
    }catch(const Failure& e){puts(e.what());}
}
