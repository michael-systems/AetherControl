#include "memory.hpp"
using namespace ac;
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    try{
        for(auto& ep:discover()){
            Hid io(ep);
            if(!target(io.identify())) continue;
            int idx=io.feature(0x8100);
            auto first=readImage(io,idx);
            auto second=readImage(io,idx);
            if(first.blocks!=second.blocks) throw Failure("reads differ");
            writeBackup(argv[1],first);
            printf("2 identical reads, %zu bytes\n",sizeof first);
            for(int j=0;j<16;j++){
                auto& s=first.blocks[j];
                printf("%02d CRC=%d blank=%d ",j,valid(s),std::all_of(s.begin(),s.end(),[](byte b){return b==255;}));
                if(j>=1&&j<=5)printf("enabled=%d dpi=%d %d %d %d %d leds=%02x/%02x",first.enabled(j),
                    be(&s[3])%256*256+s[3],s[5]+256*s[6],s[7]+256*s[8],s[9]+256*s[10],s[11]+256*s[12],s[208],s[219]);
                puts("");
            }
            return 0;
        }
    }catch(const Failure& e){puts(e.what());}
    return 2;
}
