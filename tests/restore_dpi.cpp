#include "g502.hpp"
using namespace ac;
// One-off return to the owner's existing 800 DPI stage. No flash commands.
int wmain(int argc,wchar_t** argv){
    if(argc!=2||W(argv[1])!=L"restore-stage-800")return 1;
    auto baseline=loadBackup(L"private\\002-before.bin");
    if(!baseline||!primarySafe(*baseline,1)||baseline->blocks[1][0]!=1)return 2;
    Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\Aether.Control.1"));
    if(!lock.valid()||GetLastError()==ERROR_ALREADY_EXISTS)return 3;
    Handle ident(CreateFileW(L"private\\002-identity.bin",GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    DWORD n=0;unsigned token=0;
    if(!ident.valid()||!ReadFile(ident.h,&token,sizeof token,&n,nullptr)||n!=sizeof token||!token)return 4;
    try{
        auto e=discover();if(e.size()!=1||e.front().pid!=0xc547||conflicting())throw Failure("target or conflict");
        Hid io(e.front());
        if(!target(io.identify())||unitTag(io)!=token)throw Failure("identity changed");
        int m=io.feature(0x8100),r=io.feature(0x8060),d=io.feature(0x2201);
        if(!m||!r||!d)throw Failure("features");
        auto verify=[&](){
            if(io.call(m,2)[0]!=1||io.call(m,4)[1]!=1||io.call(r,1)[0]!=1||unitTag(io)!=token||conflicting())
                throw Failure("mode, profile or ownership changed");
        };
        auto dpi=[&](){return be(&io.call(d,2)[1]);};
        verify();
        if(readImage(io,m).blocks!=baseline->blocks||decodeSlot(baseline->blocks[1],1,true).levels[0]!=800)
            throw Failure("baseline differs");
        int before=dpi();
        printf("profile=1 initial DPI=%d\n",before);
        verify();
        if(before!=800)io.call(m,12,{0});
        for(int delay:{350,1500}){
            Sleep(delay);verify();int value=dpi();
            printf("profile=1 period_ms=1 read DPI=%d\n",value);
            if(value!=800||io.call(m,11)[0]!=0)throw Failure("stage mismatch");
        }
        if(readImage(io,m).blocks!=baseline->blocks)throw Failure("memory differs");
        puts("Verified stage 0, 800 DPI, 1000 Hz, profile 1. All 4080 bytes unchanged.");
        return 0;
    }catch(const Failure& e){puts(e.what());return 5;}
}
