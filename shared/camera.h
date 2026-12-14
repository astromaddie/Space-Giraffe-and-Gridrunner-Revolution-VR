#pragma once
#include <algorithm>
#include <cmath>

namespace sgmath {
struct Vec {
    float x,y,z;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(float k)const{return {x*k,y*k,z*k};}
    float dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
    Vec cross(Vec b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
};
struct Rotation {
    Vec xyz;
    float w;
    Vec rotate(Vec v)const{return v+xyz.cross(v*w+xyz.cross(v))*2;}
};
// Design rays match the level projection throughout the game's image.
// Only the extension beyond the original rectangle curves around the head.
// Camera::transform takes positive game Z and converts it to OpenXR -Z.
constexpr float designX=.93f,designY=designX*.75f;
inline Vec backdrop(float x,float y){
    float u=std::fmax(0.f,std::abs(x)-1),v=std::fmax(0.f,std::abs(y)-1);
    Vec ray{designX*x,designY*y,1-.86f*(u*u+v*v)};
    return ray*(5.2f/std::sqrt(ray.dot(ray)));
}
// Weight for pulling the source end of a thread onto the live backdrop.
// Store it in the blue byte of the stream vertex, zero past the listener.
inline unsigned sourceWeight(Vec p,Vec source){
    return unsigned(.5f+255.f*std::pow(std::clamp(p.z/source.z,0.f,1.f),1.3f));
}
struct Filament {Vec center,half;float light;};
inline Filament filament(Vec source,float age,bool wake){
    float r=std::hypot(source.x,source.y);
    float a=std::atan2(source.y,source.x);
    float t=age+(wake?.44f*age*(1-age):0.f);
    float radius=r+(2.1f-.55f*r)*t*t;
    float turn=.55f*t;
    if(wake)turn-=t*(1.8f+.28f*std::sin(3*a));
    Vec radial{std::cos(a),std::sin(a),0},side{-radial.y,radial.x,0};
    auto p=radial*radius+side*turn;
    p.z=source.z*(1-t)-2.1f*t;
    // Leave the web centre clear, and ease both ends down to black.
    float reach=std::hypot(p.x,p.y);
    float clear=std::fmin(1.f,std::fmax(0.f,(reach-.22f*p.z)*1.7f));
    float envelope=4*age*(1-age);
    float width=wake?.011f+.016f*envelope:.02f;
    return {p,Vec{-p.y,p.x,0}*(width/reach),clear*envelope};
}
inline bool level(const float* m){
    constexpr float z=100.f/99.f;
    if(!(std::abs(m[11]-(m[15]-100)*z)<.02f))return false;
    for(int i=0;i<3;i++)if(!(std::abs(m[8+i]-m[12+i]*z)<.001f))return false;
    return true;
}

// The game uses rows c0..3. Recover its camera coordinates from X,Y,W,
// with forward along -Z in the local OpenXR space. One metre is 450 units.
// The 4:3 composition at two metres covers about 86 by 70 degrees.
struct Camera {
    Vec origin,right,up,forward;
    float l,r,b,t;
    void ribbon(float* out)const{
        constexpr float clip[]={1,0,0,0, 0,1,0,0, 0,0,0,0, 0,0,1,0};
        transform(clip,out);
    }
    void transform(const float* m,float* out)const{
        for(int i=0;i<4;i++){
            Vec v{m[i]*designX,m[4+i]*designY,-m[12+i]};
            if(i==3)v=v-origin*450.f;
            float w=forward.dot(v);
            out[i]=(2*right.dot(v)-(r+l)*w)/(r-l);
            out[4+i]=(2*up.dot(v)-(t+b)*w)/(t-b);
            out[8+i]=(w-(i==3?36.f:0.f))*12000.f/11964.f;
            out[12+i]=w;
        }
    }
};
}
