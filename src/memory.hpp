#pragma once
#include "transport.hpp"
namespace ac {
inline uint16_t checksum(const byte *p,size_t size){
    unsigned v=65535;
    for(size_t i=0;i<size;i++){
        v^=unsigned(p[i])<<8;
        for(int j=0;j<8;j++)v=(v&0x8000)?(v<<1)^0x1021:v<<1;
    }
    return uint16_t(v);
}
using Sector=std::array<byte,255>;
inline bool valid(const Sector& v){return checksum(v.data(),253)==be(&v[253]);}
inline Sector readSector(Hid& io,int idx,int sector){
    if(!idx||sector<0||sector>=16)throw Failure("invalid address");
    Sector buf{};
    for(int pos=0;pos<255;pos+=16){
        int offset=std::min(pos,239);
        Data reply=io.call(idx,5,{0,byte(sector),0,byte(offset)});
        if(offset==239&&buf[239]!=reply[0])throw Failure("inconsistent sector");
        std::copy(reply.begin(),reply.end(),buf.begin()+offset);
    }
    return buf;
}
inline bool layout(const Data& d){
    return d[0]==1&&d[1]==5&&d[2]==1&&d[3]==5&&d[5]==11&&d[6]==16&&be(&d[7])==255;
}
struct Image {
    std::array<Sector,16> blocks{};
    bool mapped(int i)const{
        return i>=1&&i<=5&&valid(blocks[0])&&be(&blocks[0][(i-1)*4])==i&&valid(blocks[i]);
    }
    bool enabled(int i)const{return mapped(i)&&blocks[0][(i-1)*4+2]==1;}
};
inline Image readImage(Hid& io,int idx){
    if(!idx||!layout(io.call(idx,0)))throw Failure("unsupported layout");
    Image image;
    for(int j=0;j<16;j++)image.blocks[j]=readSector(io,idx,j);
    if(readSector(io,idx,0)!=image.blocks[0])throw Failure("directory changed");
    return image;
}
inline void saveNew(const W& file,const void* bytes,DWORD size){
    Handle h(CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    DWORD wrote=0;
    if(!h.valid()||!WriteFile(h.h,bytes,size,&wrote,nullptr)||wrote!=size||!FlushFileBuffers(h.h))
        throw Failure("cannot save new file");
}
inline bool consistent(const Image& image){
    for(int j=1;j<=5;j++)if(!image.mapped(j))return false;
    return true;
}
inline std::optional<Image> loadBackup(const W& path){
    Handle f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    Image img{};DWORD n=0;
    if(!f.valid()||GetFileSize(f.h,nullptr)!=sizeof img||
       !ReadFile(f.h,&img,sizeof img,&n,nullptr)||n!=sizeof img||!consistent(img))return {};
    return img;
}
inline void writeBackup(const W& path, const Image& image){
    static_assert(sizeof(Image)==4080);
    if(!consistent(image))throw Failure("profile CRC mismatch");
    saveNew(path,&image,sizeof image);
    auto verify=loadBackup(path);
    if(!verify||verify->blocks!=image.blocks)throw Failure("disk verification failed");
}
}
