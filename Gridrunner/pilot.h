#pragma once
#include "camera.h"
#include <algorithm>

namespace grjoy {
using sgmath::Vec;

// Board coordinates are normalised, Y up. The ship is on the same sightline
// as the design plane in points.hlsl, with its hull at about 1.46 metres.
constexpr float depth=1.46f, halfWidth=1.58f*depth/2.15f, halfHeight=.75f*halfWidth;
struct Hit {
    float x=0,y=0;
    bool valid=false;
    Vec world()const{return {x*halfWidth,y*halfHeight,-depth};}
};
struct Ray {
    Vec hand{},dir{};
    bool tracked=false;
    Hit hit()const{
        if(!tracked || !(dir.z<-.05f) || !(hand.z>-depth))return {};
        auto p=hand+dir*((-depth-hand.z)/dir.z);
        float x=p.x/halfWidth,y=p.y/halfHeight;
        return {x,y,std::abs(x)<=1 && std::abs(y)<=1};
    }
};
struct Point {float x,y,z;unsigned colour;};
struct Marker {
    Point last{},centre{};
    bool pair=false;
    void add(Point p){
        pair=last.colour==0x70ffcf00u && p.colour==0x40ff2f00u &&
             p.x==last.x && p.y==last.y && p.z==last.z && p.z==200;
        last=p;
        if(pair)centre=p;
    }
    Hit exhaust(const float* m){
        if(!pair)return {};
        pair=false;
        auto row=[&](int i){return centre.x*m[i]+centre.y*m[i+1]+centre.z*m[i+2]+m[i+3];};
        float w=row(12);
        if(!(w>.001f))return {};
        float x=row(0)/w,y=row(4)/w;
        return {x,y,std::abs(x)<=1 && std::abs(y)<=1};
    }
};

// DirectInput reports a POV in hundredths of a degree, clockwise from up.
// The menus read this separately from the movement axes. A firm deflection
// starts a direction. Return nearer the centre to release it.
struct Hat {
    static constexpr unsigned neutral=0xffffffffu;
    unsigned value=neutral;
    unsigned update(float x,float y){
        const float strength=x*x+y*y;
        if(strength<.32f*.32f)return value=neutral;
        if(strength<.56f*.56f && value==neutral)return neutral;
        // Hold the current octant a little past the boundary to avoid chatter.
        int next=int(std::lround(std::atan2(x,-y)*(4.f/3.14159265f))) & 7;
        if(value!=neutral && value!=unsigned(next)*4500){
            float theta=float(value)*(3.14159265f/18000.f);
            if(x*std::sin(theta)-y*std::cos(theta)>.8660254f*std::sqrt(strength))return value;
        }
        return value=unsigned(next)*4500;
    }
};

// Opposing D-pad directions cancel. Keep analog movement when the stick is active.
inline bool arrows(float* axis,const bool* down){
    if(axis[0]==0 && axis[1]==0){
        float x=float(down[3]-down[2]),y=float(down[1]-down[0]);
        float k=x && y?.70710678f:1.f;
        axis[0]=x*k;axis[1]=y*k;
    }
    return down[0] || down[1] || down[2] || down[3];
}

// Keep native acceleration, limits and collision checks by steering the same
// pad axes as the left stick. Never write the ship position or move the mouse.
struct Pilot {
    Hit origin{};
    bool follow=false,resting=false;
    int settle=0;
    float x=0,y=0;
    void overrideStick(){
        *this={};settle=12;
    }
    void update(Hit ship,Hit aim,bool stick){
        x=y=0;
        if(stick){overrideStick();return;}
        if(!ship.valid || !aim.valid){*this={};return;}
        if(settle>0){--settle;origin=aim;return;}
        if(!origin.valid)origin=aim;
        if(!follow && std::hypot(aim.x-origin.x,.75f*(aim.y-origin.y))<.06f)return;
        follow=true;
        float dx=aim.x-ship.x,dy=.75f*(ship.y-aim.y);
        float gap=std::hypot(dx,dy);
        // The game suppresses small pushes on each axis. Keep enough
        // authority on diagonals, then stop within two design units.
        // Use a wider threshold to restart so a resting hand stays still.
        resting=gap<(resting?.018f:.010f);
        if(resting)return;
        float push=std::min(1.f,.39f+gap*8.f)/gap;
        x=dx*push;y=dy*push;
    }
};
}
