#pragma once
#include "transport.hpp"
#include "lighting.hpp"
namespace ac {
struct Slot {
    bool enabled=false,valid=false;
    W name;
    int id=0,standard=-1,shift=-1,rate=0,led=-1,crc=-1;
    std::array<int,5> levels{};
    std::array<unsigned,11> buttons{},shifted{};
};
struct LightingChoice {
    unsigned unit=0;
    bool off=false,custom=false;
    Scene last;
    bool desired()const{return unit&&(off||custom);}
    Scene requested()const{return off?Scene{0}:last;}
    bool operator==(const LightingChoice&)const=default;
};
struct State {
    unsigned unit=0;
    bool online=false,blocked=false,receiver=false,owned=false,loaded=false,stored=false;
    W vendor,name,link;
    int charge=-1,status=-1,dpi=0,minimum=0,maximum=0,step=0,rate=0,rates=0;
    int active=0,mode=0;
    Lights lights;
    int glow=-1; // -1 unknown, 0 off, 1 software effect, 2 profile effect
    std::array<Slot,5> slots{};
    bool writes()const{return online&&!blocked;}
    bool rgb()const{return writes()&&lights.allows(0)&&lights.allows(1)&&(lights.owner==0||owned);}
    bool accepts(int d)const{return step>0&&d>=minimum&&d<=maximum&&(d-minimum)%step==0;}
    bool rateOK(int ms)const{return ms>=1&&ms<=8&&(rates&(1<<(ms-1)));}
    const Slot* current()const{
        return active>=1&&active<=5&&slots[active-1].valid?&slots[active-1]:nullptr;
    }
};
enum class Action { Scan, Refresh, Toggle, Apply, Release, Dpi, Rate, Profiles, Activate, Backup, Stage, Close };
inline const char* actionName(Action a){
    constexpr const char* names[]={"Scan","Refresh","Toggle","Apply","Release","Dpi","Rate","Profiles","Activate","Backup","Stage","Close"};
    return names[unsigned(a)];
}
struct Request {
    Action action=Action::Scan;
    int value=0;
    Scene scene;
    W path,trace;
    LightingChoice preference;
    unsigned unit=0;
    int from=0,to=0,oldPeriod=0,fromCRC=-1,toCRC=-1;
    bool allowWrite=false,reconnect=false;
    const char* source="panel";
    Request(Action a=Action::Scan,int v=0,Scene s={},W p={}):action(a),value(v),scene(s),path(std::move(p)){}
};
struct Result {
    State state;
    std::string error;
    Request request;
    std::optional<LightingChoice> changed;
    bool logFailed=false;
};
struct Module {
    virtual ~Module()=default;
    virtual Result execute(const Request&)=0;
    // Local parsing only. Does not access handles or mutate module state.
    virtual std::optional<Slot> importSlot(const W& path,int id)const=0;
};
}
