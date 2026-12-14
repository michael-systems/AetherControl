#pragma once
#include "memory.hpp"
namespace ac {
inline bool legalPeriod(int ms){return ms==1||ms==2||ms==4||ms==8;}
inline Sector withInterval(const Sector& source,int ms){
    if(!valid(source)||!legalPeriod(source[0])||!legalPeriod(ms))throw Failure("invalid profile period or CRC");
    Sector result=source;result[0]=byte(ms);
    uint16_t crc=checksum(result.data(),253);
    result[253]=byte(crc>>8);result[254]=byte(crc);
    return result;
}
inline bool primarySafe(const Image& image,int id){
    if(!image.enabled(id))return false;
    const auto& b=image.blocks[id];
    return be(&b[32])==0x8001&&be(&b[34])==1&&be(&b[36])==0x8001&&be(&b[38])==2;
}
inline Image proposedRate(const Image& source,int active,int slot,int ms){
    if(!consistent(source)||active==slot||!primarySafe(source,active)||!primarySafe(source,slot))
        throw Failure("rate target must be a safe inactive profile");
    auto candidate=source;
    candidate.blocks[slot]=withInterval(source.blocks[slot],ms);
    return candidate;
}
inline unsigned unitTag(Hid& io){
    int index=io.feature(3);
    if(!index)throw Failure("identity feature missing");
    const auto d=io.call(index,0);
    if(be(&d[7])!=0x4099||be(&d[9])!=0xc095)throw Failure("model identity mismatch");
    unsigned k=(unsigned(be(&d[1]))<<16)|be(&d[3]);
    if(!k||k==0xffffffff)throw Failure("unit identity missing");
    k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;k^=k>>16;
    return k;
}
inline void rateGuard(Hid& io,int mem,unsigned token,int active,int ms){
    if(!token||!target(io.identify())||unitTag(io)!=token||!mem||io.feature(0x8100)!=mem||
       !layout(io.call(mem,0))||io.call(mem,2)[0]!=1||io.call(mem,4)[1]!=active)
        throw Failure("profile or identity changed");
    int bat=io.feature(0x1004),rate=io.feature(0x8060);
    if(!bat||!rate||!legalPeriod(ms)||!(io.call(rate,0)[0]&(1<<(ms-1))))throw Failure("invalid rate");
    auto b=io.call(bat,1);
    if(b[0]<30||b[0]>100||b[2]>3)throw Failure("battery too low or unknown");
    if(conflicting())throw Failure("ownership conflict");
}
// Only the selected, inactive profile may be written. No retries of begin, data, or commit.
// The target bytes are derived from a fresh device image, never from an imported file.
template<typename Send> void transferRate(const Image& before,const Image& after,int active,int slot,Send send){
    if(slot<1||slot>5||after.blocks!=proposedRate(before,active,slot,after.blocks[slot][0]).blocks)
        throw Failure("changes beyond rate and CRC");
    if(before.blocks==after.blocks)return;
    const auto& v=after.blocks[slot];
    send(6,Data{0,byte(slot),0,0,0,255});
    for(size_t p=0;p<v.size();p+=16){
        Data chunk{};std::copy_n(v.begin()+p,std::min<size_t>(16,v.size()-p),chunk.begin());
        send(7,chunk);
    }
    send(8,Data{});
}
inline void storeRate(Hid& io,int mem,unsigned token,int active,int slot,int ms,
                      const W& backupPath,const Image& expected){
    rateGuard(io,mem,token,active,ms);
    auto fresh=readImage(io,mem);
    if(fresh.blocks!=expected.blocks)throw Failure("image changed");
    auto candidate=proposedRate(fresh,active,slot,ms);
    if(candidate.blocks==fresh.blocks)return;
    writeBackup(backupPath,fresh); // CREATE_NEW, FlushFileBuffers, reopen, CRC + byte comparison
    Trace::log("rate backup verified active=%d inactive=%d was_ms=%d requested_ms=%d",active,slot,fresh.blocks[slot][0],ms);
    if(Trace::current&&!Trace::current->flush())throw Failure("diagnostics unavailable");
    if(readSector(io,mem,slot)!=fresh.blocks[slot]||readSector(io,mem,0)!=fresh.blocks[0])
        throw Failure("profile changed after backup");
    rateGuard(io,mem,token,active,ms);
    try{
        transferRate(fresh,candidate,active,slot,[&](int fn,Data bytes){io.call(mem,fn,bytes);});
    }catch(const Failure& e){
        Trace::log("flash transaction interrupted: %s; no retry",e.what());throw Failure("write uncertain; do not retry");
    }
    Sleep(220);
    auto actual=readSector(io,mem,slot);
    Trace::log("readback slot=%d interval_ms=%d crc=%d",slot,actual[0],valid(actual));
    if(actual!=candidate.blocks[slot])throw Failure("sector verification failed");
    Sleep(400);
    if(readImage(io,mem).blocks!=candidate.blocks||io.call(mem,4)[1]!=active||io.call(mem,2)[0]!=1)
        throw Failure("full verification failed");
    Trace::log("all 16 sectors verified, profile=%d unchanged, inactive %d period_ms=%d",active,slot,ms);
}
}
