#pragma once
#include "model.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include <initializer_list>
namespace ac::art {
using namespace Gdiplus;
using C=unsigned;
constexpr C gold=0xe9c183, brass=0xc59961,white=0xffeed3,muted=0xbfb5a2,ink=0x281e13,amber=0xffb759,green=0x85dfbb;
constexpr float pi=3.14159265f;
inline Color color(C c,int a=255){return Color(BYTE(a),BYTE(c>>16),BYTE(c>>8),BYTE(c));}
inline void roundPath(GraphicsPath& path,float x,float y,float w,float h,float r){
    if(r<=0){path.AddRectangle(RectF(x,y,w,h));return;}
    r=std::min({r,w/2,h/2});float d=r*2;
    path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
    path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);path.CloseFigure();
}
struct Draw {
    Graphics& g;
    explicit Draw(Graphics& gg,float scale=1):g(gg){
        g.SetPageUnit(UnitPixel);g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    }
    void line(float x,float y,float u,float v,C c,float weight=1,int a=255){
        Pen p(color(c,a),weight);g.DrawLine(&p,x,y,u,v);
    }
    void arc(float x,float y,float r,float start,float len,C c,float weight=1,int a=255){
        Pen p(color(c,a),weight);g.DrawArc(&p,x-r,y-r,2*r,2*r,start,len);
    }
    void box(float x,float y,float w,float h,float r,C c,int a=255){
        GraphicsPath b;roundPath(b,x,y,w,h,r);SolidBrush p(color(c,a));g.FillPath(&p,&b);
    }
    void edge(float x,float y,float w,float h,float r,C c,float t=1,int a=255){
        GraphicsPath b;roundPath(b,x,y,w,h,r);Pen p(color(c,a),t);g.DrawPath(&p,&b);
    }
    void gradient(float x,float y,float w,float h,float r,C top,C bottom,bool across=false){
        GraphicsPath b;roundPath(b,x,y,w,h,r);
        LinearGradientBrush brush(PointF(x-1,y-1),across?PointF(x+w+1,y-1):PointF(x-1,y+h+1),color(top),color(bottom));
        g.FillPath(&brush,&b);
    }
    void disc(float x,float y,float r,C c,int a=255){
        SolidBrush b(color(c,a));g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void ring(float x,float y,float r,C c,float t=1,int a=255){
        Pen p(color(c,a),t);g.DrawEllipse(&p,x-r,y-r,2*r,2*r);
    }
    void metal(float x,float y,float r,bool dark=false){
        LinearGradientBrush b(PointF(x-r*.4f,y-r-1),PointF(x+r*.35f,y+r+1),color(gold),color(brass));
        Color normal[]={color(0xffe7ad),color(0xb78042),color(0x6e4221),color(0xe2ac60),color(0xf8d797),color(0x7c4b24)};
        Color patina[]={color(0x9b7647),color(0x594932),color(0x211912),color(0x443425),color(0x9a7346),color(0x372416)};
        float pos[]={0,.23f,.48f,.73f,.89f,1};
        b.SetInterpolationColors(dark?patina:normal,pos,6);
        g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void poly(std::initializer_list<PointF> pts,C c,int a=255){
        SolidBrush b(color(c,a));g.FillPolygon(&b,pts.begin(),int(pts.size()));
    }
    void label(const W& s,float x,float y,float w,float h,float size,C c,int align=0,bool bold=false,const wchar_t* family=L"Segoe UI"){
        if(s.empty())return;
        FontFamily face(family);
        StringFormat format(StringFormat::GenericTypographic());
        format.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
        format.SetAlignment(align==0?StringAlignmentNear:align==1?StringAlignmentCenter:StringAlignmentFar);
        format.SetLineAlignment(StringAlignmentCenter);
        SolidBrush b(color(c)); RectF bounds;
        Font font(&face,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        g.MeasureString(s.c_str(),-1,&font,PointF(0,0),&format,&bounds);
        if(!wcscmp(family,L"Georgia")){
            GraphicsPath path;
            float em=bounds.Width>w?size*w/bounds.Width:size;
            path.AddString(s.c_str(),-1,&face,bold?FontStyleBold:FontStyleRegular,em,RectF(x,y,w,h),&format);
            g.FillPath(&b,&path);return;
        }
        if(bounds.Width>w){
            Font fit(&face,size*w/bounds.Width,bold?FontStyleBold:FontStyleRegular,UnitPixel);
            g.DrawString(s.c_str(),-1,&fit,RectF(x,y,w,h),&format,&b);
        }else g.DrawString(s.c_str(),-1,&font,RectF(x,y,w,h),&format,&b);
    }
    void maker(float cx,float cy,bool hover){
        FontFamily face(L"Georgia");
        StringFormat fmt(StringFormat::GenericTypographic());
        GraphicsPath letters;
        letters.AddString(L"Michael Systems",-1,&face,FontStyleItalic,16.f,PointF(0,0),&fmt);
        RectF bounds;
        letters.GetBounds(&bounds);
        Matrix place;
        place.Translate(cx-bounds.X-bounds.Width/2,cy-bounds.Y-bounds.Height/2);
        letters.Transform(&place);
        // Engraved edge and a soft halo confined to the lettering.
        if(hover){
            for(int i=1;i<=7;i++){
                Pen light(color(0xff9d29,(9-i)*(9-i)/2),1.25f*i);
                light.SetLineJoin(LineJoinRound);
                g.DrawPath(&light,&letters);
            }
        }
        SolidBrush shadow(color(0x050706,200));
        auto state=g.Save();
        g.TranslateTransform(0,1);
        g.FillPath(&shadow,&letters);
        g.Restore(state);
        LinearGradientBrush metalInk(PointF(cx,cy-8),PointF(cx,cy+8),
            color(hover?0xffedbc:0xe0be86),color(hover?0xffb34c:0xb78b54));
        g.FillPath(&metalInk,&letters);
    }
    void spaced(const W& s,float cx,float cy,float size,float space,C c,const wchar_t* font=L"Georgia"){
        float x=cx-space*(float(s.size())-1)/2;
        for(auto ch:s){label(W(1,ch),x-size,cy-size,size*2,2*size,size,c,1,false,font);x+=space;}
    }
    void screw(float x,float y,float r,int angle){
        disc(x,y+1,r+1,0xa98c60,95);disc(x,y,r+1,0x060807);metal(x,y,r,true);
        arc(x,y,r-.7f,190,127,0xfbd898,.8f,155);
        float dx=cos(angle*pi/180)*(r-.9f),dy=sin(angle*pi/180)*(r-.9f);
        line(x-dx,y-dy+.65f,x+dx,y+dy+.65f,0xf3bb6c,.95f,130);
        line(x-dx,y-dy,x+dx,y+dy,0x201912,1.2f);
    }
    void lamp(float x,float y,C c,bool lit=true){
        if(lit)for(int i=11;i>4;i--)disc(x,y,float(i),c,8);
        disc(x,y,5.6f,0x080a09);ring(x,y,5.8f,0x856441,.8f);
        disc(x,y,4,c,lit?225:85);disc(x-1,y-1,2.1f,0xfff9ce,lit?170:50);
    }
    void crest(float x,float y,float r){
        auto st=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(r/24,r/24);
        metal(0,0,24);disc(0,0,21.7f,0x152426);ring(0,0,19.3f,0xc79150,.8f);
        for(float side:{-1.f,1.f})for(int j=0;j<3;j++)
            line(side*(10+j),float(2*j)-2,side*(17-j),float(2*j)-2,gold,1.2f);
        poly({{-13,12},{0,-17},{13,12},{7,12},{0,-7},{-8,12}},0xf5ce8c);
        poly({{4,-5},{-6,5},{0,5},{-3,16},{7,1},{1,1}},amber);
        g.Restore(st);
    }
    void chassis(float w,float h){
        gradient(0,0,w,h,0,0x634d35,0x271d16);
        gradient(2,2,w-4,h-4,9,0x283334,0x101617);
        gradient(6,6,w-12,h-12,7,0x223031,0x111515);
        unsigned seed=71;
        auto random=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
        // Short irregular hairlines in the brushed backplate. No bitmap dependency.
        for(int i=0;i<2400;i++){
            float x=10+random()%int(w-25),y=9+random()%int(h-17);
            line(x,y,std::min(w-9,x+float(random()%57)),y,random()&1?0xdcb883:0x000000,.47f,5);
        }
        edge(2,2,w-4,h-4,9,0x090a09,2);
        edge(5,5,w-10,h-10,7,0xbd9460,1,180);
        edge(8,8,w-16,h-16,5,0x040909,1,240);
        for(float x:{17.f,w-17})for(float y:{17.f,h-17})screw(x,y,3.6f,int(x+y*1.7f));
    }
    void divider(float x,float y,float w){
        line(x,y,x+w,y,0x030606,1.7f);
        line(x,y+1,x+w,y+1,0xaf8c60,.8f,140);
    }
    void gauge(float x,float y,float r,int pct,float needle,bool ru,bool low,int threshold){
        auto state=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(r/125,r/125);
        for(int i=9;i>0;i--)disc(0,4,124.f+i,0x000000,25);
        disc(0,0,126,0x080807);metal(0,0,124,true);metal(0,0,121);
        ring(0,0,118,0x4b3019,1);ring(0,0,116.3f,0xffdaa3,1,170);
        for(int j=0;j<180;j++){
            float a=2*j*pi/180;
            line(119.5f*cos(a),119.5f*sin(a),120.7f*cos(a),120.7f*sin(a),0x513315,.65f,136);
        }
        metal(0,0,114,true);disc(0,0,110,0x1a130d);ring(0,0,108,0xc09960,1.5f);
        gradient(-106,-106,212,212,106,0xd6b57b,0xfaebc2);
        for(int i=0;i<13;i++)ring(0,0,105.f-i,0x422607,1.5f,(14-i)*2);
        ring(0,0,99,0x734c28,.7f);ring(0,0,96.4f,0x896336,.65f);
        arc(0,0,92,157,2.26f*threshold,0xa33d26,4.5f);
        arc(0,0,92,157+threshold*2.26f,226-threshold*2.26f,0x64401d,1);
        for(int i=0;i<=50;i++){
            float a=(157+226*i/50.f)*pi/180,dx=cos(a),dy=sin(a);
            float l=i%5==0?77.f:i%5==2?82.f:85.f;
            line(dx*l,dy*l,dx*90,dy*90,i*2<threshold?0x993017:ink,i%5==0?2.f:1.f);
            if(i%10==0)label(std::to_wstring(i*2),dx*62-19,dy*62-10,38,20,14.4f,ink,1,true,L"Georgia");
        }
        spaced(ru?L"ЗАРЯД":L"CHARGE",0,83,10.5f,10.f,0x583912);
        arc(0,0,36,198,144,0x947442,.7f);
        for(int i=0;i<=12;i++){
            float a=(198+i*12)*pi/180;
            line(32*cos(a),32*sin(a),35*cos(a),35*sin(a),0x9b743a,.8f);
        }
        arc(0,0,43,26,128,0x9d7b46,.8f);
        for(float k:{-1.f,1.f}){screw(68*k,53,3.8f,35);line(54*k,53,61*k,53,0x997241,.85f);}
        if(pct>=0){
            auto st=g.Save();g.RotateTransform(157+2.26f*needle);
            poly({{-21,-2},{-9,-4},{87,1},{-9,6},{-21,4}},0x35200f,72);
            poly({{-23,-3},{0,-4},{89,0},{0,3},{-23,3}},0x822a15);
            poly({{-21,-2},{0,-3},{87,0},{0,0},{-21,0}},0xda5e28);
            g.Restore(st);
        }
        disc(0,1,11,0x311f12);metal(0,0,9);disc(0,0,5,0x342a21);ring(0,0,4,0x9c743d);
        gradient(-46,29,92,44,6,0x5b3b1e,0xf6dca5);
        gradient(-44,31,88,40,5,0x0b0e0d,0x2e271c);
        edge(-43,32,86,38,4,0x896735,.8f);
        label(pct<0?L"—":std::to_wstring(pct)+L"%",-42,30,84,41,27,low?0xff8355:0xffc870,1,true,L"Georgia");
        
        // Curved reflection of the cover glass.
        GraphicsPath glass;
        glass.AddBezier(-95.f,-30.f,-73.f,-119.f,54.f,-127.f,93.f,-40.f);
        glass.AddBezier(93.f,-40.f,36.f,-56.f,-23.f,1.f,-95.f,-30.f);
        SolidBrush shine(color(0xfffbea,34));g.FillPath(&shine,&glass);
        arc(0,0,102,205,75,0xfff8d9,2,120);
        g.Restore(state);
    }
    void rocker(float x,float y,float p,bool enabled){
        gradient(x,y,84,42,21,0x080b0b,0x80613d);
        gradient(x+1.6f,y+1.6f,80.8f,38.8f,20,0xba925c,0x503319);
        gradient(x+4,y+4,76,34,17,0x070908,0x30261d);
        if(p>.01f)box(x+6,y+6,72,30,15,0xe08524,int(p*180));
        line(x+22,y+16,x+22,y+26,0xffe7a1,2);
        ring(x+62,y+21,5,0xb0a58d,1.5f);
        float cx=x+22+40*p,cy=y+21;
        disc(cx+1,cy+2,17,0,140);metal(cx,cy,16);ring(cx,cy,14,0x5b3314);
        metal(cx,cy,12.8f,true);
        for(int j=-2;j<=2;j++){
            float u=cx+j*3.3f;
            line(u,cy-7,u,cy+7,0x21160f,1.8f);
            line(u+.8f,cy-7,u+.8f,cy+7,0xe5bb7c,1);
        }
        if(!enabled)box(x,y,84,42,21,0x0a1111,135);
    }
};
}
