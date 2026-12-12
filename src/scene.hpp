#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <vector>
#include <cassert>
#include <cstdint>
#include <ctime>
#include "poems.hpp"
constexpr float pi=3.14159265358979323846f;
constexpr float W=1672, H=941;
constexpr int switchAt[]={300,660,990,1200};
constexpr float fixedTime[]={425,800,1057,1350};
constexpr int fpsList[]={15,24,30,60};
const wchar_t* names[]={L"清晨",L"正午",L"傍晚",L"深夜"};
const wchar_t* schedule[]={L"05:00 – 11:00",L"11:00 – 16:30",L"16:30 – 20:00",L"20:00 – 05:00"};
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float smooth(float x){x=sat(x);return x*x*(3-2*x);}
inline float fract(float x){return x-floorf(x);}
struct Frame {
    float light[4]{};
    float time=0,dx=1,dy=1,painting=0;
    float season[4]{};
    float anchor[4]{};
};
int segment(float minute) {
    for(int k=3;k>=0;k--) if(minute>=switchAt[k])return k;
    return 3;
}
Frame cycle(float minute) {
    Frame f;
    minute=fmodf(minute+1440.f,1440.f);
    int i=segment(minute);
    float now=minute+(minute<switchAt[0]?1440.f:0.f)-switchAt[i];
    int duration=(switchAt[(i+1)%4]+(i==3?1440:0)-switchAt[i]);
    f.light[i]=smooth(now/30.f);
    f.light[(i+3)%4]=1-f.light[i];
    f.season[i]=smooth(now/duration);
    f.season[(i+3)%4]=1;
    return f;
}
Frame mixFrame(const Frame& x, const Frame& y,float v) {
    Frame out;
    for(int i=0;i<4;i++){
        out.light[i]=x.light[i]+(y.light[i]-x.light[i])*v;
        out.season[i]=x.season[i]+(y.season[i]-x.season[i])*v;
    }
    return out;
}
struct Vec {
    float x,y;
    Vec operator +(Vec b)const{return{x+b.x,y+b.y};}
    Vec operator -(Vec b)const{return{x-b.x,y-b.y};}
    Vec operator *(float f)const{return{x*f,y*f};}
};
struct Color4 {float r,g,b,a;};
struct Vertex {Vec xy;Color4 c;};
struct Motion {
    std::vector<Vertex> v;
    void tri(Vec a,Vec b,Vec c,Color4 col){v.insert(v.end(),{{a,col},{b,col},{c,col}});}
    void strip(Vec a,Vec b,Vec c,Vec d,Color4 col){tri(a,b,c,col);tri(c,b,d,col);}
    void glow(Vec p,Vec r,Color4 col){
        Vec prev=p+Vec{r.x,0};
        Color4 end=col;end.a=0;
        for(int i=1;i<=12;i++){
            float a=i*pi/6.f;
            Vec next=p+Vec{r.x*cosf(a),r.y*sinf(a)};
            v.insert(v.end(),{{p,col},{prev,end},{next,end}});prev=next;
        }
    }
    // Wing tips lag behind the elbow. The bank projects the two wings differently.
    void crow(Vec p,float span,float t,float heading,float bank,float a){
        Color4 ink{.065f,.062f,.081f,a};
        float power=smooth(.68f+1.32f*sinf(.96f*t));
        float limb=power*sinf(t*14.f);
        float hand=power*sinf(t*14.f-1.1f);
        auto pt=[&](float x,float y){return p+Vec{x*heading,y}*span;};
        for(int k=-1;k<=1;k+=2){
            float shoulder=-.25f+limb*.68f;
            float y=shoulder+.39f*hand-.04f;
            float x=(1-.16f*limb*limb)*k;
            Vec el=pt(k*.52f,shoulder+.55f*k*bank);
            Vec tip=pt(x*1.14f,y+k*bank);
            Vec inner=pt(k*.47f,shoulder+.18f+.55f*k*bank);
            strip(pt(.05f,-.03f),pt(-.075f,.16f),el,inner,ink);
            tri(el,inner,tip,ink);
            for(int n=0;n<3;n++) tri(inner,el*.43f+tip*.57f,tip*.86f+inner*.14f+Vec{-.04f*n*span,.052f*n*span},ink);
        }
        tri(pt(-.33f,.014f),pt(.35f,.018f),pt(-.05f,.2f),ink);
        tri(pt(-.22f,.045f),pt(.36f,.045f),pt(.15f,-.093f),ink);
        tri(pt(-.14f,.03f),pt(-.5f,.041f),pt(-.43f,.18f),ink);
    }
    void shapeLeaf(Vec p,float length,float roll,float angle,float hue,float alpha,float day) {
        Vec axis={cosf(angle)*length,sinf(angle)*length};
        Vec side=Vec{-axis.y,axis.x}*(.18f+.33f*fabsf(cosf(roll)));
        Vec mid=p+axis*.04f;
        Color4 top={day*(.71f+hue*.21f),day*(.177f+hue*.24f),day*.057f,alpha};
        Color4 under={top.r*.71f,top.g*.65f,top.b*.78f,alpha};
        tri(p-axis,p+axis,mid+side,top);
        tri(p-axis,p+axis,mid-side,under);
        tri(p+axis*1.45f-side*.2f,p+axis*.62f,p+axis*.62f-side*.18f,under);
    }
    void poetry(const Frame& f,int id);
    void animate(const Frame& f){
        v.clear();
        if(f.painting!=Autumn){poetry(f,int(f.painting));return;}
        float t=f.time, night=f.light[3], dusk=f.light[2];
        float day=1-.61f*night-.1f*dusk;
        // Long quiet glides through the middle distance, with a sparse second flock.
        for(int flock=0;flock<2;flock++)for(int i=0;i<(flock?3:5);i++){
            float k=i*5.398f;
            float u=fract((t+(flock?33.f:7.f))/(flock?51.f:37.f)-i*.029f);
            float opacity=smooth(u*12)*smooth((.62f-u)*12)*(.74f+.22f*dusk)*(1-night);
            if(opacity<.002f)continue;
            float z=u/.62f;
            Vec p={564.f+z*472.f-13*sinf(k),375-34*z+sinf(z*5.5f+k*.075f)*34+24*sinf(k)+4*sinf(t*.93f+k)};
            if(flock){p.x=1632-p.x;p.y=338+z*54+17*sinf(k)+6*sinf(k+t*.65f);}
            float span=(flock?6:11)*(1+.16f*cosf(k))*(.7f+.66f*z);
            crow(p,span,t*(.952f+.05f*sinf(k))+k,flock?-1:1,.31f*sinf(k+.84f*t),opacity);
        }
        // Autumn gusts: each leaf has its own depth, pitching speed and terminal velocity.
        for(int i=0;i<33;i++){
            float r=i*2.317f;
            float dep=fract(i*.618f+.12f);
            float u=fract(t/(10+8*dep)+i*.382f);
            float z=u+.026f*sinf(11*u+r);
            float dx=(.16f*dep+.84f)*(-485*u+37*sinf(t*.91f+r)+31*sinf(u*19+r)+34*sinf(t*.39f+r*.15f));
            bool west=i%4==1;
            float x=(west?406.f+139*sinf(r):1220.f+332*sinf(r*3.07f))+dx;
            float y=(west?413.f:132.f+64*cosf(r))+(west?304:792)*z+14*sinf(t*1.71f+r);
            float op=smooth(u*8)*smooth((1-u)*6)*(.59f+.38f*dep)*(1-.3f*night);
            shapeLeaf({x,y},(west?2.f:2.4f)+dep*5.7f,t*3+r,t*1.36f+r+sinf(t*1.5f+r),fract(i*.631f),op,day);
        }
        // A few drifting leaves follow the current, with a diffuse reflection.
        for(int i=0;i<6;i++){
            float u=fract(t/(24.f+i)+i*.269f);
            Vec p={563-477*u+56*cosf(i*2.27f)+13*sinf(t*.71f+i),701+208*u+5*sinf(i+t)};
            float a=smooth(u*6)*smooth((1-u)*6);
            glow(p+Vec{0,3},{11,2},{.13f,.06f,.015f,a*.43f});
            shapeLeaf(p,3.6f+u*2,pi/2,.08f+sinf(i+t*.7f)*.2f,.7f,a*.9f,day);
        }
        // Reed-bank fireflies. They blink independently at night.
        for(int i=0;i<26;i++){
            float k=i*2.4f;
            float op=smooth(.28f+.7f*sinf(k+t*.86f))*(night+.26f*dusk);
            if(op<.01f)continue;
            Vec p={(i%2?215.f:1038.f)+175*cosf(k)+20*sinf(k+t*.52f),(i%2?606.f:735.f)+66*sinf(k*.69f)+18*sinf(k+t*.68f)};
            glow(p,{9,9},{1,.73f,.24f,.24f*op});
            glow(p,{2.4f,2.4f},{1,.878f,.416f,op});
        }
    }
};
#include "motions.hpp"

