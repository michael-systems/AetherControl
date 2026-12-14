#include "art.hpp"
#include <fstream>
using namespace Gdiplus;
int main(){
    GdiplusStartupInput si;ULONG_PTR token=0;GdiplusStartup(&token,&si,nullptr);
    std::ofstream out("assets/aether.ico",std::ios::binary);
    auto num=[&](unsigned n,int count){out.write(reinterpret_cast<const char*>(&n),count);};
    int sizes[]={16,24,32,48,64,128};
    num(0,2);num(1,2);num(6,2);
    int off=6+16*6;
    for(int n:sizes){
        int len=40+4*n*n+((n+31)/32)*4*n;
        num(n,1);num(n,1);num(0,2);num(1,2);num(32,2);num(len,4);num(off,4);off+=len;
    }
    for(int n:sizes){
        Bitmap b(n,n,PixelFormat32bppARGB);
        {Graphics g(&b);g.Clear(Color(0,0,0,0));ac::art::Draw d(g,n/50.f);d.crest(25,25,24);}
        num(40,4);num(n,4);num(n*2,4);num(1,2);num(32,2);
        for(int k=0;k<6;k++)num(0,4);
        for(int y=n-1;y>=0;y--)for(int x=0;x<n;x++){ Color c;b.GetPixel(x,y,&c);num(c.GetValue(),4); }
        for(int k=0;k<(n+31)/32*n;k++)num(0,4);
    }
    GdiplusShutdown(token);
    return out?0:1;
}
