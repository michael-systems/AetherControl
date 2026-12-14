#include "sample.hpp"
#include "rate.hpp"
#include <cmath>
#include <future>
using namespace ac;
constexpr int active=1,editSlot=2;
void require(bool good,const char* why){if(!good)throw Failure(why);}
void rehearse(const Image& original){
    auto current=original;
    for(int ms:{8,4,2}){
        auto desired=proposedRate(current,active,editSlot,ms);
        auto emulator=current; int pos=-1,commits=0;
        transferRate(current,desired,1,2,[&](int fn,const Data& d){
            if(fn==6){require(pos==-1&&d==Data{0,2,0,0,0,255},"wrong address");pos=0;}
            else if(fn==7){
                require(pos>=0&&pos<255,"range");
                for(int j=0;j<16&&pos<255;j++)emulator.blocks[2][pos++]=d[j];
            }else{require(fn==8&&pos==255&&d==Data{},"commit");commits++;}
        });
        require(commits==1&&emulator.blocks==desired.blocks&&consistent(emulator),"simulated transfer");
        for(int i=1;i<253;i++)require(emulator.blocks[2][i]==original.blocks[2][i],"changed non-rate field");
        for(int fail=0;fail<18;fail++){
            int sent=0;bool failed=false;
            try{transferRate(current,desired,1,2,[&](int,const Data&){if(sent++==fail)throw Failure("simulated timeout");});}
            catch(const Failure&){failed=true;}
            require(failed&&sent==fail+1,"unsafe retry");
        }
        auto corrupt=desired;corrupt.blocks[2][33]^=1;
        bool blocked=false;int count=0;
        try{transferRate(current,corrupt,1,2,[&](int,const Data&){count++;});}catch(const Failure&){blocked=true;}
        require(blocked&&count==0,"button check");
        current=emulator;
    }
    require(current.blocks==original.blocks,"restore simulation mismatch");
    for(int bad:{-1,0,1,6}){
        bool blocked=false;try{proposedRate(original,1,bad,8);}catch(...){blocked=true;}require(blocked,"target guard");
    }
    puts("Offline 125 -> 250 -> 500 Hz simulation OK; 54 injected transfer failures stopped without retry; final 4080 bytes identical");
}
int wmain(int argc,wchar_t** argv){
  try{
    if(argc!=2)return 1;
    auto orig=loadBackup(L"private\\002-before.bin");
    auto initial=loadBackup(L"private\\G502X-original.bin");
    require(orig&&initial&&initial->blocks==orig->blocks&&orig->blocks[1][0]==1&&orig->blocks[2][0]==2,"two verified baselines required");
    rehearse(*orig);
    W mode=argv[1];if(mode==L"dry")return 0;
    require(mode==L"preflight"||mode==L"confirmed-three"||mode==L"confirmed-two"||mode==L"read-only","unrecognized test");
    Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\Aether.Control.1"));
    if(GetLastError()==ERROR_ALREADY_EXISTS||!lock.valid())throw Failure("quit Aether");
    Trace trace(L"evidence\\rate-002.log");
    Trace::log("phase=%ls",mode.c_str());
    auto es=discover();require(es.size()==1&&es.front().pid==0xc547&&!conflicting(),"ambiguous or conflict");
    Hid io(es.front());
    for(int j=0;;j++){
        try{if(target(io.identify()))break;throw Failure("identity");}
        catch(const Failure&){if(j>=2)throw;Sleep(400);}
    }
    int m=io.feature(0x8100),r=io.feature(0x8060),s=io.feature(0x2201);
    auto token=unitTag(io);
    require(m&&s&&r&&io.call(r,0)[0]==0x8b,"features");
    rateGuard(io,m,token,1,8);
    require(readImage(io,m).blocks==orig->blocks,"current memory differs");
    auto dpi=[&](){auto d=io.call(s,2);return be(&d[1]);};
    require(dpi()==800&&io.call(m,11)[0]==0&&io.call(r,1)[0]==1,"unexpected initial state");
    const W marker=L"private\\002-identity.bin";
    if(mode==L"preflight"&&GetFileAttributesW(marker.c_str())==INVALID_FILE_ATTRIBUTES)saveNew(marker,&token,sizeof token);
    Handle ident(CreateFileW(marker.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    DWORD n=0;unsigned check=0;
    require(ident.valid()&&ReadFile(ident.h,&check,sizeof check,&n,nullptr)&&n==sizeof token&&check==token,"mouse mismatch");
    puts("G502 X PLUS identity, profile 1, 800 DPI, 1 ms, battery, activated slots and all 16 sectors verified");
    if(mode==L"preflight")return 0;
    bool repeat=mode==L"confirmed-two",modify=mode==L"confirmed-three"||repeat;
    Sample window(true);window.title(L"Щёлкните в этом окне и двигайте мышью по кругу при замерах");
    window.pump(1800);
    for(int i=0;i<120&&GetForegroundWindow()!=window.window;i++)window.pump(100);
    require(GetForegroundWindow()==window.window,"test needs foreground");
    auto choose=[&](int slot){
        if(conflicting()||!target(io.identify())||unitTag(io)!=token||io.call(m,2)[0]!=1)throw Failure("device changed");
        if(io.call(m,4)[1]!=slot){io.call(m,3,{0,byte(slot)});window.pump(300);}
        require(io.call(m,4)[1]==slot,"selection failed");
        if(io.call(m,11)[0]!=0||dpi()!=800)io.call(m,12,{0});
        window.pump(180);
        require(dpi()==800,"stage not 800");
    };
    auto measure=[&](int slot,int ms){
        choose(slot);int first=io.call(r,1)[0];window.pump(360);int later=io.call(r,1)[0];
        require(first==ms&&later==ms,"rate mismatch");
        for(int attempt=0;attempt<(ms==8?4:1);attempt++){
        if(GetForegroundWindow()!=window.window){
            window.title(L"Щёлкните здесь один раз и продолжайте движение по кругу");
            for(int j=0;j<120&&GetForegroundWindow()!=window.window;j++)window.pump(100);
        }
        if(GetForegroundWindow()!=window.window){puts("loss of focus");break;}
        window.title(L"Двигайте мышь по кругу   ·   "+std::to_wstring(1000/ms)+L" Гц   ·   800 DPI");
        window.pump(650);
        printf("profile=%d requested_hz=%d read=%d delayed=%d dpi=%d",slot,1000/ms,first,later,dpi());
        double measured=window.measure();
        int finalRate=io.call(r,1)[0];
        bool ok=finalRate==ms&&std::abs(measured*ms-1000)<145;
        printf("foreground motion=%.1f hz after=%d ms result=%s\n",measured,finalRate,ok?"PASS":"INCONCLUSIVE");
        Trace::log("foreground raw input slot=%d expected=%d read=%d delayed=%d final=%d motion=%.1f",slot,1000/ms,first,later,finalRate,measured);
        fflush(stdout);if(ok)break;
        }
    };
    auto initialMemory=*orig;
    try{
        measure(1,1);
        for(int ms:{8,4,2}){
            if((!modify&&ms!=2)||(repeat&&ms==4))continue;
            if(modify){
                choose(1);
                window.title(L"Профиль №1 активен   ·   Проверка №2   ·   Не отключайте мышь");
                auto path=W(repeat?L"private\\002-repeat-":L"private\\002-before-")+std::to_wstring(1000/ms)+L".bin";
                auto write=std::async(std::launch::async,[&](){
                Trace::current=&trace;
                storeRate(io,m,token,1,2,ms,path,initialMemory);
                Trace::current=nullptr;});
                while(write.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)window.pump(40);
                write.get();
                initialMemory=proposedRate(initialMemory,1,2,ms);
                printf("written and read back slot=2 interval=%d; only interval + CRC differ\n",ms);
            }
            measure(2,ms);choose(1);
        }
        measure(1,1);
    }catch(...){
        try{choose(1);}catch(...){}
        throw;
    }
    window.title(L"Готово   ·   Сверяю исходный образ");
    require(io.call(m,4)[1]==1&&io.call(m,2)[0]==1&&io.call(r,1)[0]==1&&dpi()==800,"baseline state not restored");
    require(readImage(io,m).blocks==orig->blocks,"final verification failed");
    puts("FINAL profile=1 mode=1 800 DPI 1000 Hz, 4080 bytes match original");Trace::log("final 16 sectors identical");
    return 0;
  }catch(const Failure& e){printf("STOP %s\n",e.what());return 2;}
}
