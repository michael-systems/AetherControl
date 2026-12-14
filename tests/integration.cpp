#include "g502.hpp"
#include "settings.hpp"
using namespace ac;
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    auto baseline=loadBackup(argv[1]);
    if(!baseline)return 2;
    Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\Aether.Control.1"));
    if(GetLastError()==ERROR_ALREADY_EXISTS||!lock.valid())return 4;
    G502 device;
    Options options;
    options.diagnostic=true;
    W logPath=folder()+L"session-final.log";
    auto ok=[&](Request q){
        q.trace=logPath;q.preference=options.light;q.source="session-test";
        auto result=device.execute(q);
        if(result.changed)options.light=*result.changed;
        const auto &v=result.state;
        if(!result.error.empty())throw Failure(result.error);
        if(!v.online||!v.rgb()||v.mode!=1||v.blocked)throw Failure("requires the original mouse in onboard mode");
        printf("action %d charge %d dpi %d period %d profile %d light %d owner %d flags %d\n",int(q.action),v.charge,v.dpi,v.rate,v.active,v.glow,v.lights.owner,v.lights.flags);
        return v;
    };
    auto compare=[&](){
        auto endpoints=discover();
        if(endpoints.size()!=1)throw Failure("ambiguous device");
        Hid io(endpoints.front());
        if(!target(io.identify())||readImage(io,io.feature(0x8100)).blocks!=baseline->blocks)throw Failure("memory differs");
    };
    try{
        auto a=ok(Action::Scan);
        if(a.glow!=2||a.lights.owner!=0||a.lights.flags!=0)throw Failure("unrecognized original light mode");
        compare();ok(Action::Profiles);
        auto expect=[&](Request q,int glow){
            auto v=ok(q);
            if(v.glow!=glow||v.active!=a.active||v.dpi!=a.dpi||v.rate!=a.rate)throw Failure("unexpected readback");
            Sleep(320);
        };
        expect(Action::Toggle,0);expect(Action::Toggle,2);
        expect({Action::Apply,0,{1,0xff9933,40,4000}},1);
        expect({Action::Apply,0,{3,0xff9933,35,5000}},1);
        expect({Action::Apply,0,{10,0xff9933,40,3000}},1);
        expect(Action::Toggle,0);expect(Action::Toggle,1);
        expect(Action::Release,2);
        expect(Action::Toggle,0);
        W path=folder()+timeName()+L".cfg";
        if(!options.save(path))throw Failure("save config");
        auto saved=Options::read(path);
        if(!saved||!saved->light.off||saved->light.custom)throw Failure("bad stored intent");
        DeleteFileW(path.c_str());
        if(!device.execute(Action::Close).error.empty())throw Failure("release");
        options=*saved;
        expect(Action::Scan,0);
        Request wake(Action::Scan);wake.reconnect=true;expect(wake,0);
        expect(Action::Toggle,2);
        if(options.light.desired())throw Failure("intent not cleared");
        expect({Action::Apply,0,{1,0x00ff00,80,4000}},1);
        expect(Action::Toggle,0);
        if(!options.light.custom||!options.light.off)throw Failure("scene not saved");
        if(!device.execute(Action::Close).error.empty())throw Failure("release");
        expect(Action::Scan,0);expect(Action::Toggle,1);
        if(options.light.last.rgb!=0x00ff00||options.light.last.brightness!=80)throw Failure("scene mismatch");
        expect(Action::Release,2);compare();
        puts("All commands ACK. Current settings and memory identical, RGB optical output not measured.");
        device.execute(Action::Close);
        return 0;
    }catch(const Failure& e){
        puts(e.what());device.execute(Action::Close);return 3;
    }
}
