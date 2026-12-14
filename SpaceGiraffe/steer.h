#pragma once
#include "camera.h"
#include <algorithm>
#include <cstdint>
#include <limits>

namespace sgsteer {
using sgmath::Vec;
inline float length(Vec v){return std::sqrt(v.dot(v));}
inline Vec world(Vec clip){
    return {clip.x*(sgmath::designX/450),clip.y*(sgmath::designY/450),-clip.z/450};
}
struct Ray {
    Vec hand{},dir{};
    bool valid()const{return dir.z<-.05f && hand.z>-1.25f;}
    Vec tip()const{return hand+dir*((-1.65f-hand.z)/dir.z);}
};
struct Vertex {Vec ndc;float attributes[7];unsigned colour;};
static_assert(sizeof(Vertex)==44);

// The player's two side pods (16 triangles apiece) immediately precede
// its centre model. Enemies can also draw 24 triangles on their own.
struct Player {
    int pods=0;
    Vec clip{};
    void model(unsigned triangles,const float* m){
        if(triangles==24 && pods==2)clip={m[3],m[7],m[15]};
        pods=triangles==16?pods+1:0;
    }
};
struct Web {
    static constexpr int limit=64;
    Vec edge[limit+1]{},backEdge[limit+1]{};
    int count=0;
    bool loop=false;
    float position=0;

    // A pickup can append the Giraffe's whip to the web in the same
    // triangle list. Follow each tail backwards in projected XY. Unlike
    // the lane ribbons, each segment starts where the previous one ends.
    // Keep the complete draw for rendering and validate the web as usual.
    static Web read(const Vertex* v,unsigned vertices,const float* m,Vec player){
        if(!(player.z>100) || vertices%6)return {};
        while(vertices>=3*18){
            auto w=readStrip(v,vertices,m,player);
            if(w.count)return w;
            unsigned tail=vertices-6;
            while(tail>=6){
                auto q=v+tail;
                auto start=(q[2].ndc+q[5].ndc)*.5f;
                auto prev=q-6;
                auto end=(prev[0].ndc+prev[1].ndc)*.5f;
                if(!(std::abs(start.x-end.x)<.00005f && std::abs(start.y-end.y)<.00005f))break;
                tail-=6;
            }
            // A single shared endpoint is also common on the web itself.
            if(vertices-tail<3*6)break;
            vertices=tail;
        }
        return {};
    }

    // Each lane has a longitudinal line, the front and back rims, and
    // optionally the power-zone line. Their shared start is the midpoint
    // of vertices 2 and 5. Undo the very same projection as ribbonVS.
    static Web readStrip(const Vertex* v,unsigned vertices,const float* m,Vec player){
        Vec x{m[0],m[4],m[12]},y{m[1],m[5],m[13]},origin{m[3],m[7],m[15]};
        Vec normal=x.cross(y);
        float depth=normal.dot(player-origin);
        auto point=[](const Vertex* q){
            auto p=(q[2].ndc+q[5].ndc)*.5f;
            return Vec{p.x,p.y,1}*(100.f/(1-.99f*p.z));
        };
        for(unsigned stride:{18u,24u}){
            unsigned lanes=vertices/stride;
            if(lanes<3 || lanes>limit || (vertices%stride!=6 && vertices%stride!=0))continue;
            Web w;
            float best=24;
            Vec start{},last{};
            for(unsigned i=0;i<lanes;i++){
                const auto* q=v+i*stride;
                auto front=point(q),back=point(q+12);
                if(!i)start=front;
                auto end=i+1==lanes && vertices%stride==0?start:point(q+stride);
                // Verify the strip is continuous, including the join of a
                // closed web. An incomplete or unrelated draw cannot steer.
                auto dest=(q[6].ndc+q[7].ndc)*.5f;
                if(!(front.z>100 && end.z>100 && back.z>100 &&
                     length(front-point(q+6))<.2f &&
                     std::abs(dest.x-end.x/end.z)<.001f && std::abs(dest.y-end.y/end.z)<.001f))break;
                float span=normal.dot(back-front);
                if(!(std::abs(span)>1))break;
                // Project the player onto the actual lane at its current
                // jump height. The back end can twist relative to the rim.
                auto rail=[&](Vec a,Vec b){return a+(b-a)*(depth/span);};
                auto a=rail(front,back);
                auto farXY=(q[12].ndc+q[13].ndc)*.5f;
                Vec direction{farXY.x,farXY.y,1};
                auto backEnd=direction*(normal.dot(back)/normal.dot(direction));
                auto b=rail(end,backEnd);
                w.backEdge[i]=world(back);
                if(i+1==lanes)w.backEdge[i+1]=world(backEnd);
                auto delta=b-a;
                float along=std::clamp((player-a).dot(delta)/delta.dot(delta),0.f,1.f);
                float distance=length(player-(a+delta*along));
                if(distance<best){best=distance;w.position=i+along;}
                w.edge[i]=world(front);
                last=end;
                ++w.count;
            }
            if(w.count==int(lanes) && best<24){
                w.edge[lanes]=world(last);
                w.loop=length(start-last)<1;
                return w;
            }
        }
        return {};
    }

    int nearest(Ray ray,int previous)const{
        if(!ray.valid())return -1;
        // Project each rim vertex to the same plane as the physical sweep.
        Vec rim[limit+1],hub{};
        for(int i=0;i<=count;i++){
            auto v=edge[i]-ray.hand;
            rim[i]=ray.hand+v*((1.65f+ray.hand.z)/std::max(.05f,-v.z));
            if(i<count)hub=hub+rim[i]*(1.f/count);
        }
        auto point=ray.tip();
        float reach=previous>=0?std::numeric_limits<float>::max():.86f;
        if(loop && count>=3){
            // Follow the actual rim along the direction from its centre.
            // Keep the old lane right at the centre, where aim is ambiguous.
            auto dir=point-hub;
            float radius=length(dir);
            if(radius<.065f)return previous;
            float best=reach;
            for(int i=0;i<count;i++){
                auto a=rim[i]-hub,b=rim[i+1]-hub;
                float det=dir.cross(b-a).z;
                if(std::abs(det)<1e-6f)continue;
                float t=a.cross(b).z/det,u=a.cross(dir).z/det;
                float gap=std::abs(t-1)*radius;
                if(t>0 && u>=0 && u<=1 && gap<best){
                    best=gap;point=hub+dir*t;
                }
            }
        }
        // Squared distances keep lateral hysteresis independent of how
        // far the pointer is above or below a flat web.
        float best=previous>=0?reach:reach*reach;
        int lane=-1;
        for(int i=0;i<count;i++){
            auto d=rim[i+1]-rim[i],p=point-rim[i];
            float u=std::clamp(p.dot(d)/std::max(1e-6f,d.dot(d)),0.f,1.f);
            auto offset=p-d*u,mid=p-d*.5f;
            float gap=offset.dot(offset)+.012f*mid.dot(mid);
            if(i==previous)gap-=std::min(.000225f,d.dot(d)*.0064f);
            if(gap<best){best=gap;lane=i;}
        }
        return lane;
    }
    float difference(float d)const{
        if(loop && std::abs(d)>count*.5f)d+=d>0?-count:count;
        return d;
    }
};

// One marker in metres for both eyes. Colours are premultiplied, with
// a dark edge to separate the white centre from bright Neon backgrounds.
struct Marker {
    struct Point {Vec position;unsigned colour;};
    Vec center{};
    Point vertices[6*32];
    unsigned count=0;
    static void project(const sgmath::Camera& eye,float* m){
        // The marker is already in tracking space, with forward at -Z.
        const float metric[]={450/sgmath::designX,0,0,0, 0,450/sgmath::designY,0,0, 0,0,0,0, 0,0,-450,0};
        eye.transform(metric,m);
    }
    void quad(Point a,Point b,Point c,Point d){
        vertices[count++]=a;vertices[count++]=b;vertices[count++]=c;
        vertices[count++]=c;vertices[count++]=b;vertices[count++]=d;
    }
    void build(const Web& web,int lane){
        count=0;
        if(lane<0 || lane>=web.count)return;
        auto a=web.edge[lane],b=web.edge[lane+1];
        auto c=web.backEdge[lane],d=web.backEdge[lane+1];
        center=(a+b)*.5f;
        auto tangent=b-a,normal=tangent.cross(center);
        float width=length(tangent);
        if(!(width>.001f && length(normal)>1e-5f && length(c)<30 && length(d)<30))return;
        auto along=tangent*(1/width),up=normal*(1/length(normal));
        // Lift the light just clear of the ribbons without changing sightlines.
        auto lit=[](Vec v,unsigned tint){return Point{v*.994f,tint};};
        auto edge=[&](float t,float u){
            return (a+(c-a)*t)*(1-u)+(b+(d-b)*t)*u;
        };
        // A tapered wash follows the measured lane as it twists into the web.
        for(float side:{-1.f,1.f}){
            auto row=[&](float t,float span,unsigned tint){
                return lit(edge(t,.5f+side*span),tint);
            };
            quad(row(0,0,0x76146074),row(0,.49f,0),row(.2f,0,0x42053442),row(.2f,.42f,0));
            quad(row(.2f,0,0x42053442),row(.2f,.42f,0),row(.62f,0,0),row(.62f,.2f,0));
        }
        float unit=std::min(.003f,width*.024f);
        static constexpr unsigned ink=0xcd040c24,blue=0xf01ad5f0,white=0xffeaffff;
        auto stroke=[&](Vec p,Vec q,Vec axis){
            constexpr float offsets[]={-2.3f,-1.7f,-.85f,0,.85f,1.7f,2.3f};
            constexpr unsigned tint[]={0,ink,blue,white,blue,ink,0};
            auto at=[&](Vec v,int k){return lit(v+axis*(unit*offsets[k]),tint[k]);};
            for(int k=0;k<6;k++)quad(at(p,k),at(q,k),at(p,k+1),at(q,k+1));
        };
        stroke(a,b,up);
        for(auto tip:{a,b})stroke(tip-up*(4*unit),tip+up*(4*unit),along);
        // Small diamond at the stop, independent of the Giraffe's position.
        auto diamond=[&](float radius,unsigned tint){
            auto x=along*(unit*radius),y=up*(unit*radius);
            quad(lit(center-x,tint),lit(center+y,tint),lit(center-y,tint),lit(center+x,tint));
        };
        diamond(5,ink);diamond(3.6f,blue);diamond(2.2f,white);
    }
};

struct Pilot {
    int selected=-1,count=0;
    bool loop=false;
    Vec origin{};
    float previous=0,axis=0,coast=0;
    int snapped=0;
    Ray tracked{};
    int64_t stamp=0;
    Ray sample(Ray measured,int64_t now){
        if(measured.valid()){tracked=measured;stamp=now;return measured;}
        // Only a missing optical sample may hold the last real pose.
        if(selected>=0 && measured.dir.dot(measured.dir)==0 &&
           now>=stamp && now-stamp<=65000000)return tracked;
        tracked={};
        return {};
    }
    void overrideStick(Ray ray){
        if(ray.valid())origin=ray.tip();
        else count=0;
        selected=-1;axis=coast=0;snapped=0;tracked={};
    }
    void update(const Web& w,Ray ray,bool manual){
        if(!w.count || !ray.valid()){*this={};return;}
        auto tip=ray.tip();
        if(manual || count!=w.count || loop!=w.loop){
            overrideStick(ray);
            count=w.count;loop=w.loop;previous=w.position;
            return;
        }
        // Re-pick only after a physical sweep. Panning the web under a
        // still controller must not make the player chase the camera.
        if(length(tip-origin)>=(selected<0?.014f:.007f)){
            selected=w.nearest(ray,selected);origin=tip;
        }
        float speed=w.difference(w.position-previous);
        // With no power zone the game snaps from centre to centre.
        // A whole-lane step is not an analog velocity to brake against.
        // Estimate momentum through those steps from the input we sent.
        if(std::abs(speed)>.23f)snapped=12;
        coast=.9f*coast+axis/60;
        if(snapped>0){--snapped;speed=coast;}
        previous=w.position;
        axis=0;
        if(selected<0)return;
        float error=w.difference(selected+.5f-w.position);
        // The game coasts at about 90% of the previous speed each tick.
        // Brake before the centre, and release within a small rest band.
        if(std::abs(error)<.07f && std::abs(speed)<.012f)return;
        float push=std::clamp(2.8f*error-12.f*speed,-1.f,1.f);
        if(std::abs(push)>.09f)axis=std::copysign(.28f+.72f*std::abs(push),push);
    }
};
}
