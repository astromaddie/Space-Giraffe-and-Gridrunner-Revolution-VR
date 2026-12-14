#pragma once
#include "camera.h"
#include <algorithm>

namespace grjoy {
struct BeamVertex {float x,y,z,rhw;unsigned colour;};

// Gridrunner++ play pointer. Metres in tracking space, pixels in one eye.
// Three strips across ten spans need at most 180 XYZRHW vertices.
inline unsigned beam(BeamVertex* out,const sgmath::Camera& eye,unsigned size,
                     sgmath::Vec hand,sgmath::Vec craft,double seconds=0,float pulse=0){
    auto delta=craft-hand;
    float distance=std::sqrt(delta.dot(delta));
    if(!(distance>=.1f) || !std::isfinite(distance))return 0;
    auto dir=delta*(1.f/distance);
    auto start=hand+dir*.03f-eye.origin;
    float run=distance-.06f;
    auto step=dir*run;

    // Clip before the perspective divide, keeping the fades in their
    // original positions when the controller passes behind the near plane.
    float z0=eye.forward.dot(start),z1=eye.forward.dot(start+step);
    constexpr float nearZ=.05f;
    if(!(z0>nearZ || z1>nearZ))return 0;
    float first=z0<nearZ?(nearZ-z0)/(z1-z0):0.f;
    float last=z1<nearZ?(nearZ-z0)/(z1-z0):1.f;
    auto project=[&](float t){
        auto p=start+step*t;
        float w=eye.forward.dot(p);
        float x=size*(eye.right.dot(p)/w-eye.l)/(eye.r-eye.l);
        float y=size*(eye.t-eye.up.dot(p)/w)/(eye.t-eye.b);
        return BeamVertex{x,y,std::clamp((w-nearZ)*20.f/(19.95f*w),0.f,1.f),1.f/w,0};
    };
    auto a=project(first),b=project(last);
    float dx=b.x-a.x,dy=b.y-a.y;
    float pixels=std::sqrt(dx*dx+dy*dy);
    if(!(pixels>.01f) || !std::isfinite(pixels))return 0;

    // One six-second turn of the colour wheel, lifted a quarter to white.
    float tint[3];
    for(int i=0;i<3;i++)
        tint[i]=.625f+.375f*float(std::cos(6.283185307179586*(seconds/6+i/3.0)));
    float light=.85f*(.55f+.45f*std::clamp(pulse,0.f,1.f));
    auto smooth=[](float x){
        x=std::clamp(x,0.f,1.f);
        return x*x*(3-2*x);
    };
    float fade=std::clamp(1.f-.35f/run,0.f,.99f);
    float tail=(std::max)(.08f,fade);
    BeamVertex prev[4];
    unsigned count=0;
    float previous=-1;
    for(int i=0;i<=10;i++){
        float t=i<=4?i*.02f:tail+(1-tail)*((i-5)/5.f);
        t=std::clamp(t,first,last);
        if(t<=previous)continue;
        auto centre=project(t);
        float alpha=light*smooth(t/.08f)*smooth((1-t)/(1-fade));
        auto byte=[&](float c){return unsigned(c*alpha*255+.5f);};
        unsigned colour=(byte(1)<<24)|(byte(tint[0])<<16)|(byte(tint[1])<<8)|byte(tint[2]);
        // Constant 1.2 px core with feathered edges, premultiplied for ONE + ONE.
        constexpr float offset[]={-1.5f,-.6f,.6f,1.5f};
        BeamVertex row[4];
        for(int j=0;j<4;j++){
            row[j]=centre;
            row[j].x-=dy/pixels*offset[j];
            row[j].y+=dx/pixels*offset[j];
            if(j==1 || j==2)row[j].colour=colour;
        }
        if(previous>=0)for(int j=0;j<3;j++){
            out[count++]=prev[j];out[count++]=prev[j+1];out[count++]=row[j+1];
            out[count++]=prev[j];out[count++]=row[j+1];out[count++]=row[j];
        }
        std::copy(row,row+4,prev);
        previous=t;
    }
    return count;
}
}
