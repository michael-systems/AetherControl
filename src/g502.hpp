#pragma once
#include "model.hpp"
#include "rate.hpp"
namespace ac {
inline Slot decodeSlot(const Sector& b,int id,bool enabled){
    Slot s;
    if(!valid(b))return s;
    s.valid=true;s.crc=be(&b[253]);s.enabled=enabled;s.id=id;s.rate=b[0];s.standard=b[1];s.shift=b[2];s.led=b[219];
    for(int i=0;i<5;i++)s.levels[i]=b[3+2*i]+256*b[4+2*i];
    for(int i=160;i<208;i+=2){
        int c=b[i]+256*b[i+1];
        if(!c||c==65535)break;
        if(c>=32)s.name+=wchar_t(c);
    }
    auto key=[&](int n){return (unsigned(be(&b[n]))<<16)|unsigned(be(&b[n+2]));};
    for(int j=0;j<11;j++){s.buttons[j]=key(32+4*j);s.shifted[j]=key(96+4*j);}
    return s;
}
class G502 final:public Module {
    State s;
    std::unique_ptr<Hid> port;
    int battery=0,sensor=0,report=0,memory=0;
    std::optional<Scene> activeEffect,previous;
    bool savedDevice=true;
    bool restorePending=false;
    LightingChoice lease; // Proof of ownership lives only for this process, never imported from disk.
    bool unsafeWrite=false;
    void disconnect(){
        s={};port.reset();activeEffect.reset();previous.reset();savedDevice=true;restorePending=true;
        battery=sensor=report=memory=0;
    }
    void connect(){
        disconnect();
        auto paths=discover();
        for(auto &e:paths){
            if(e.slot!=255)s.receiver=true;
            try{
                auto h=std::make_unique<Hid>(e);
                auto name=h->identify();
                if(!target(name))continue;
                port=std::move(h);
                s.vendor=L"LOGITECH";s.name=W(name.begin(),name.end()); s.link=e.slot==255?L"USB":L"LIGHTSPEED";
                break;
            }catch(const Failure& err){Trace::log("probe failed: %s",err.what());}
        }
        if(!port)return;
        auto &io=*port;
        s.unit=unitTag(io);
        battery=io.feature(0x1004);sensor=io.feature(0x2201);report=io.feature(0x8060);
        memory=io.feature(0x8100);
        if(memory&&!layout(io.call(memory,0)))memory=0;
        if(sensor){
            auto v=io.call(sensor,1);
            if((v[3]&0xe0)==0xe0){
                s.minimum=be(&v[1]);s.step=be(&v[3])&8191;s.maximum=be(&v[5]);
            }
        }
        if(report)s.rates=io.call(report,0)[0];
        s.lights=inspectLights(io,io.feature(0x8071));
        s.online=true;
    }
    void profile(int id){
        if(id<1||id>5||!memory)throw Failure("invalid profile");
        s.slots[id-1]={};
        auto d=port->call(memory,5,{0,0,0,byte((id-1)*4)});
        if(be(&d[0])!=id)return;
        s.slots[id-1]=decodeSlot(readSector(*port,memory,id),id,d[2]==1);
    }
    void refresh(){
        if(!port)return;
        auto &io=*port;
        bool wasBlocked=s.blocked;s.blocked=conflicting();
        if(wasBlocked&&!s.blocked)restorePending=true;
        if(battery){
            auto b=io.call(battery,1);
            s.charge=b[0]<=100?b[0]:-1;s.status=b[2];
        }
        if(sensor){auto d=io.call(sensor,2);s.dpi=be(&d[1]);}
        if(report)s.rate=io.call(report,1)[0];
        if(memory){
            int mode=io.call(memory,2)[0];
            if(mode!=s.mode){s.slots={};s.loaded=false;}
            s.mode=mode;
            s.active=mode==1?io.call(memory,4)[1]:0;
            if(s.active>5)s.active=0;
            if(s.active&&!s.current())profile(s.active);
        }
        s.glow=-1;
        if(s.lights.feature){
            auto m=io.call(s.lights.feature,5);
            s.lights.owner=m[1];s.lights.flags=m[2];
            if(activeEffect&&!m[1])restorePending=true;
            if(s.blocked||m[1]!=1||m[2]!=5||lease.unit!=s.unit)lease={};
            if(!activeEffect&&lease.desired()&&lease.unit==s.unit){
                Trace::log("same device returned with this session's RGB ownership");
                activeEffect=lease.requested();
                savedDevice=!lease.custom;
                previous=lease.custom?std::optional<Scene>{lease.last}:std::nullopt;
            }
            if(s.blocked||m[1]!=1||m[2]!=5)activeEffect.reset();
            s.owned=activeEffect.has_value();
            if(s.owned)s.glow=activeEffect->effect?1:0;
            else if(m[1]==0&&s.current()){
                auto id=s.current()->led;
                s.glow=id==0?0:id<0x80?2:-1;
            }
        }
    }
    void release(){
        if(activeEffect&&port){
            for(int attempt=0;;attempt++){
                try{
                    if(conflicting()||!target(port->identify())||unitTag(*port)!=s.unit||port->feature(0x8071)!=s.lights.feature)
                        throw Failure("ownership conflict");
                    relinquish(*port,s.lights.feature);break;
                }catch(const Failure& e){
                    if(attempt||std::string(e.what())!="HID timeout")throw;
                    Sleep(180);
                }
            }
        }
        lease={};activeEffect.reset();
    }
    void apply(Scene v){
        if(unitTag(*port)!=s.unit)throw Failure("identity changed");
        setLight(*port,s.lights,v,s.owned);
        activeEffect=v;lease=choice();
    }
    LightingChoice choice()const{
        LightingChoice wanted;
        if(!activeEffect)return wanted;
        wanted.unit=s.unit;
        wanted.off=activeEffect->effect==0;
        wanted.custom=!wanted.off||(!savedDevice&&previous.has_value());
        if(wanted.custom)wanted.last=wanted.off?*previous:*activeEffect;
        return wanted;
    }
    void resumeLight(const Request& request){
        const auto &wanted=request.preference;
        if(!restorePending||!wanted.desired()||s.unit!=wanted.unit||s.blocked||s.mode!=1)return;
        // Never take control from a foreign application, even if the saved unit matches.
        if(s.lights.owner!=0&&!s.owned){
            Trace::log("restore skipped: external controller %d/%d",s.lights.owner,s.lights.flags);
            return;
        }
        if(!s.rgb())return;
        auto desired=wanted.requested();
        if(activeEffect&&*activeEffect==desired&&!request.reconnect){restorePending=false;return;}
        Trace::log("restore saved lighting off=%d custom=%d",wanted.off,wanted.custom);
        savedDevice=!wanted.custom;
        previous=wanted.custom?std::optional<Scene>{wanted.last}:std::nullopt;
        apply(desired);restorePending=false;refresh();
    }
    void backup(const W& file){
        auto a=readImage(*port,memory);
        if(a.blocks!=readImage(*port,memory).blocks)throw Failure("backup mismatch");
        for(int j=1;j<=5;j++)if(!a.mapped(j))throw Failure("profile CRC mismatch");
        writeBackup(file,a);
    }
    void change(const Request& r){
        auto &io=*port;
        if(!s.writes()||!target(io.identify())||conflicting())throw Failure("ownership conflict");
        if(unitTag(io)!=s.unit||(r.unit&&s.unit!=r.unit))throw Failure("target changed");
        int v=r.value;
        switch(r.action){
        case Action::Toggle:
            if(!s.rgb())throw Failure("RGB unavailable");
            if(s.glow==0){
                if(savedDevice&&activeEffect&&s.current()&&s.current()->led>0)release();
                else apply(previous.value_or(r.scene));
            }else{
                savedDevice=!activeEffect;
                previous=activeEffect;
                apply(Scene{0});
            }
            break;
        case Action::Apply:
            if(!s.rgb()||!r.scene.effect)throw Failure("RGB unavailable");
            apply(r.scene);
            break;
        case Action::Release:
            if(!s.owned||conflicting())throw Failure("not owner");
            release();
            break;
        case Action::Dpi:
        case Action::Stage:
            if(r.action==Action::Stage){
                if(!memory||!s.current()||v<0||v>=5)throw Failure("no stage");
                int value=s.current()->levels[v];
                if(!s.accepts(value)||io.feature(0x8100)!=memory)throw Failure("bad stage");
                io.call(memory,12,{byte(v)});
                auto measured=io.call(sensor,2);
                if(io.call(memory,11)[0]!=v||be(&measured[1])!=value)throw Failure("stage mismatch");
            }else{
                if(!s.accepts(v)||io.feature(0x2201)!=sensor)throw Failure("invalid DPI");
                io.call(sensor,3,{0,byte(v>>8),byte(v)});
                auto d=io.call(sensor,2);if(be(&d[1])!=v)throw Failure("DPI mismatch");
            }
            break;
        case Action::Rate:{
            if(!s.rateOK(v)||!legalPeriod(v)||!report||io.feature(0x8060)!=report)throw Failure("invalid rate");
            if(s.rate==v)break;
            if(s.mode==1){
                if(unsafeWrite)throw Failure("write uncertain; do not retry");
                if(!r.unit||!memory||r.path.empty()||r.from!=s.active||r.to==s.active||r.to<1||r.to>5)
                    throw Failure("inactive profile required");
                auto before=readImage(io,memory);
                auto goal=proposedRate(before,s.active,r.to,v);
                if(before.blocks[r.to][0]!=r.oldPeriod||be(&before.blocks[r.to][253])!=r.toCRC||
                   be(&before.blocks[s.active][253])!=r.fromCRC)throw Failure("profile changed since confirmation");
                if(before.blocks!=goal.blocks){
                    if(!r.allowWrite)throw Failure("rate change not authorized");
                    unsafeWrite=true;
                    storeRate(io,memory,s.unit,s.active,r.to,v,r.path,before);
                    unsafeWrite=false;
                }else{
                    writeBackup(r.path,before);
                }
                rateGuard(io,memory,s.unit,s.active,v);
                if(readSector(io,memory,r.to)!=goal.blocks[r.to])throw Failure("sector verification failed");
                s.slots[r.to-1]=decodeSlot(goal.blocks[r.to],r.to,true);
                io.call(memory,3,{0,byte(r.to)});
                Sleep(210);
                if(io.call(memory,4)[1]!=r.to)throw Failure("profile mismatch");
                // Retain the pointer sensitivity where the new profile has that same stage.
                const auto& levels=s.slots[r.to-1].levels;
                auto it=std::find(levels.begin(),levels.end(),s.dpi);
                if(s.dpi&&it!=levels.end()&&io.call(memory,11)[0]!=it-levels.begin())
                    io.call(memory,12,{byte(it-levels.begin())});
            }else if(s.mode==2&&!r.to){
                io.call(report,2,{byte(v)});
            }else throw Failure("not onboard");
            int immediate=io.call(report,1)[0];Sleep(410);
            int later=io.call(report,1)[0];
            Trace::log("period requested_ms=%d immediate_ms=%d delayed_ms=%d profile=%d",v,immediate,later,io.call(memory,4)[1]);
            if(later!=v)throw Failure("rate mismatch");
            if(r.to&&io.call(memory,4)[1]!=r.to)throw Failure("profile mismatch");
            break;
        }
        case Action::Activate:{
            if(!memory||s.mode!=1||io.feature(0x8100)!=memory)throw Failure("not onboard");
            profile(v);auto &slot=s.slots[v-1];
            if(!slot.valid||!slot.enabled||slot.buttons[0]!=0x80010001||slot.buttons[1]!=0x80010002)
                throw Failure("unsafe profile");
            if(!r.path.empty())backup(r.path);else throw Failure("backup required");
            if(conflicting()||unitTag(io)!=s.unit||io.call(memory,2)[0]!=1)throw Failure("ownership conflict");
            io.call(memory,3,{0,byte(v)});
            Sleep(240);
            if(io.call(memory,4)[1]!=v)throw Failure("profile mismatch");
            break;
        }
        default:throw Failure("unknown request");
        }
    }
public:
    std::optional<Slot> importSlot(const W& path,int id)const override{
        if(id<1||id>5)return {};
        auto image=loadBackup(path);
        if(!image)return {};
        return decodeSlot(image->blocks[id],id,image->enabled(id));
    }
    Result execute(const Request& r)override{
        Result result{};result.request=r;
        try{
            Trace diag(r.trace);
            if(diag.current){diag.mem=memory;
                Trace::log("0.9.1 source=%s action=%s requested=%d profile_from=%d profile_to=%d",r.source,actionName(r.action),r.value,r.from,r.to);
                lightingEnvironment();
            }
            if(r.action==Action::Close){release();disconnect();return result;}
            if(port&&r.action==Action::Scan){
                try{if(!target(port->identify())||unitTag(*port)!=s.unit)disconnect();}
                catch(const Failure&){disconnect();}
            }
            if(!port)connect();
            if(!port){result.state=s;Trace::log("no available device");if(r.action!=Action::Scan&&r.action!=Action::Refresh)result.error="no connection";return result;}
            if(r.action==Action::Scan){
                
                s.slots={};s.loaded=false;
            }
            refresh();
            auto describe=[&](const char* when){
                Trace::log("%s mode=%d active=%d dpi=%d interval_ms=%d RGB=%d/%d blocked=%d",when,s.mode,s.active,s.dpi,s.rate,s.lights.owner,s.lights.flags,s.blocked);
            };
            describe("before");
            if(r.reconnect)restorePending=true;
            switch(r.action){
                case Action::Scan:case Action::Refresh:resumeLight(r);break;
                case Action::Profiles:
                    if(!memory)throw Failure("no profiles");
                    for(int i=1;i<=5;i++)profile(i);
                    s.loaded=true;break;
                case Action::Backup:backup(r.path);break;
                default:{
                    try{change(r);}
                    catch(const Failure& e){Trace::log("command failed: %s",e.what());throw;}
                    bool rgb=r.action==Action::Apply||r.action==Action::Toggle||r.action==Action::Release;
                    if(rgb){restorePending=false;result.changed=choice();}
                    refresh();
                    if(r.action==Action::Rate&&s.rate!=r.value)throw Failure("rate mismatch");
                    if(r.action==Action::Rate&&r.to&&s.active!=r.to)throw Failure("profile mismatch");
                    if(r.action==Action::Rate||r.action==Action::Activate)resumeLight(r);
                    if(r.action==Action::Dpi||r.action==Action::Stage||r.action==Action::Activate){
                        describe("immediate");Sleep(280);refresh();
                        if(r.action==Action::Activate&&s.active!=r.value)throw Failure("profile mismatch");
                        if(r.action==Action::Dpi&&s.dpi!=r.value)throw Failure("DPI mismatch");
                        if(r.action==Action::Stage&&(!s.current()||s.current()->levels[r.value]!=s.dpi))throw Failure("stage mismatch");
                    }
                    break;
                }
            }
            describe("after");
            result.logFailed=!diag.flush();
        }catch(const Failure& e){
            Trace failed(r.trace);
            result.error=e.what();
            Trace::log("operation error: %s",e.what());
            try{
                if(!port||!s.online||!target(port->identify()))disconnect();
                else{
                    failed.mem=memory;
                    refresh();
                    Trace::log("error readback mode=%d profile=%d dpi=%d interval_ms=%d owner=%d/%d",s.mode,s.active,s.dpi,s.rate,s.lights.owner,s.lights.flags);
                    Sleep(320);refresh();
                    Trace::log("error delayed profile=%d dpi=%d interval_ms=%d owner=%d/%d",s.active,s.dpi,s.rate,s.lights.owner,s.lights.flags);
                }
            }catch(...){disconnect();}
        }
        s.stored=memory!=0;
        result.state=s;return result;
    }
};
}
