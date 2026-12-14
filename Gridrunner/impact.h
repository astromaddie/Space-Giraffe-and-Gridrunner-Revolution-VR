#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace grfx {
// Gridrunner appends several independent explosions to one point list.
// The lists compact whenever an older effect dies. Keep the direction
// local to each explosion, never to a draw number or the global clock.
constexpr unsigned burst=400, stride=24, spray=20, debris=300;
struct Direction {float x,y,z,wing;};
inline Direction direction(unsigned slot){
    unsigned i=slot%burst;
    // Staggered spherical shells with a denser, slower core.
    float z=1.f-2.f*((i*137)%burst+.5f)/burst;
    float a=i*2.39996323f;
    float r=std::sqrt(1.f-z*z);
    float speed=i%5==0?.27f:.72f+.28f*((i*73)%397)/396.f;
    return {speed*r*std::cos(a),speed*r*std::sin(a),speed*z,(float(i%10)-4.5f)/4.5f};
}

// Copy a bounded prefix while the game still owns the write mapping.
// A discard can cover the whole ring. Only interpret records confirmed
// by the following draw, and only for the recognised particle batches.
struct Sample {
    unsigned char data[8*stride];
    float phase(unsigned count,bool shower=false)const{
        // Blue and violet showers fall under gravity. Their alpha flashes,
        // but horizontal spread increases continuously within each group.
        if(shower && count>=8){
            float lo=0,hi=0;
            for(unsigned j=0;j<8;j++){
                float x;
                std::memcpy(&x,data+j*stride,sizeof x);
                if(!std::isfinite(x))return -1;
                if(!j)lo=hi=x;
                lo=std::min(lo,x);hi=std::max(hi,x);
            }
            return std::min(1.f,(hi-lo)/315.f);
        }
        if(count==burst || count==debris){
            // Individual particles flash opaque at random. The other
            // vertices share a fade from 207 to zero for this impact.
            unsigned alpha=255;
            for(unsigned i=0;i<8;i++)alpha=std::min(alpha,unsigned(data[i*stride+23]));
            return 1.f-std::min(207u,alpha)/207.f;
        }
        if(count!=100 && count!=600)return -1;
        float a[2],b[2];
        std::memcpy(a,data,sizeof a);
        std::memcpy(b,data+stride,sizeof b);
        // A pickup starts at 38.51, but the spawn starts beyond 250.
        // Keep the entire convergence, including the part outside the grid.
        float span=std::hypot(a[0]-b[0],a[1]-b[1]);
        if(!std::isfinite(span))return -1;
        return count==100?std::min(1.f,span/5.89f):span/38.51f;
    }
};

// The opening ship's dotted V is a run of single points. Its four nose
// pixels give us both axes, even when the ship rotates or the whole sprite
// expands on pickup. Leave other sprite patterns and the hull centre alone.
struct Fan {
    unsigned next=0,alpha=0;
    float x0=0,y0=0,dx=0,dy=0,inv=0,reach=0;
    float point(float x,float y,unsigned colour){
        unsigned rgb=colour&0xffffffu;
        if(!next){
            if(rgb==0xcfcfcf){
                x0=x;y0=y;alpha=colour>>24;next=1;
            }
            return 0;
        }
        if((colour>>24)!=alpha || (next<4 && rgb!=0x808080)){
            next=0;
            return 0;
        }
        if(next==1){
            dx=x-x0;dy=y-y0;
            float dist2=dx*dx+dy*dy;
            if(!(dist2>1.f && dist2<4900.f)){next=0;return 0;}
            inv=1.f/dist2;
            reach=std::min(.62f,.215f+.05f*(std::sqrt(dist2)-1.5f));
        }
        float col=((x-x0)*dx+(y-y0)*dy)*inv;
        float row=((y-y0)*dx-(x-x0)*dy)*inv;
        if(!(row>=-.02f && row<=19.02f && std::abs(col-2.f)<12.1f) ||
           (next<4 && (std::abs(col-next)>.02f || std::abs(row)>.02f))){
            next=0;
            return 0;
        }
        if(++next==182)next=0;
        float along=std::clamp((std::round(row)-10.f)/9.f,0.f,1.f);
        float side=std::clamp((std::abs(std::round(col)-1.5f)-2.5f)/7.f,0.f,1.f);
        return reach*along*side;
    }
};

// The game emits its pixel art one point at a time. Keep the XYZ and
// D3DCOLOR offsets of the live point ring. The last four floats replace
// the direction stream for the deferred draw.
struct Dot {
    float x,y,z,pad[2];
    unsigned colour;
    float size,lift,opacity,compensation;
    unsigned rgb()const{return colour&0xffffff;}
};
static_assert(sizeof(Dot)==40);
inline float ramp(float a,float b,float x){
    float t=std::clamp((x-a)/(b-a),0.f,1.f);
    return t*t*(3.f-2.f*t);
}

// The game packs three kinds of 1000-size sparks in the same point
// format. A 1200-point list could be three big impacts, four smaller
// ones or sixty sprays. An impact shares its RGB and fade, with some
// points briefly flashing at full alpha. Sprays age independently.
struct Spark {
    float x,y,z,pad[2];
    unsigned colour;
};
static_assert(sizeof(Spark)==stride);
inline float phaseOf(const Spark* p,unsigned n,bool shower=false){
    Sample sample;
    if(n<sizeof sample.data/stride)return -1;
    std::memcpy(sample.data,p,sizeof sample.data);
    return sample.phase(n,shower);
}
inline bool uniformBursts(const Spark* p,unsigned count,unsigned step){
    for(unsigned first=0;first<count;first+=step){
        unsigned alpha=255;
        for(unsigned j=first;j<first+step;j++){
            unsigned c=p[j].colour;
            if((c^p[first].colour)&0xffffff)return false;
            if((c>>24)==255)continue;
            if(alpha!=255 && alpha!=(c>>24))return false;
            alpha=c>>24;
        }
    }
    return true;
}
inline unsigned sparkStep(const Spark* p,unsigned count){
    if(!count || count%spray || !p)return 0;
    if(!(count%burst) && uniformBursts(p,count,burst))return burst;
    if(!(count%debris) && uniformBursts(p,count,debris))return debris;
    return spray;
}

// The fine particles leave the sun in groups of 20. Their brightness
// flickers. RMS distance from each group's centre grows by about half
// a unit per tick and stays smooth as other groups disappear.
inline void scatter(Dot* dst,const Spark* src,unsigned count,float size){
    float x=0,y=0;
    for(unsigned j=0;j<count;j++){
        x+=src[j].x;y+=src[j].y;
    }
    x/=count;y/=count;
    float spread=0;
    for(unsigned j=0;j<count;j++){
        float dx=src[j].x-x,dy=src[j].y-y;
        spread+=dx*dx+dy*dy;
    }
    float rms=std::sqrt(spread/count);
    float age=std::min(1.f,rms/64.f);
    float reach=age*(2-age);
    float s=std::sin(1.9f*age),c=std::cos(1.9f*age);
    for(unsigned j=0;j<count;j++){
        const auto& p=src[j];
        float dx=p.x-x,dy=p.y-y;
        // Turn the plane of the spray as it travels. Split it into
        // two streams that arc out on opposite sides of the board.
        float tilt=std::clamp((s*dx+c*dy)/std::max(1.f,rms),-1.f,1.f);
        float speed=.25f+.28f*((j*7)%10)/9.f;
        float lift=reach*((j&1?speed:-speed)+.16f*tilt);
        dst[j]={p.x,p.y,p.z,{},p.colour,size*(1+.36f*reach),lift,1,.82f};
    }
}

// Later levels mix smaller showers (50, 51, 52... points) with the
// 400-point ones. Their first five horizontal velocities are shared.
// Test the ratios of differences so the origin, speed and age cancel.
inline bool showerStart(const Spark* p){
    float dx=p[1].x-p[0].x;
    if(p[0].colour==0xffffffff)return false; // converging white spawn
    if(dx==0)return p[0].y==p[1].y && p[0].x==p[4].x && p[0].y==p[4].y;
    return std::abs(p[2].x-p[1].x+3.015944f*dx)<.005f &&
           std::abs(p[3].x-p[2].x+.484152f*dx)<.005f &&
           std::abs(p[4].x-p[3].x-1.454746f*dx)<.005f;
}
inline unsigned showerSize(const Spark* p,unsigned count){
    for(unsigned i=50;i+50<=count;i++){
        if(p[i].x==p[i-1].x && p[i].y==p[i-1].y)continue;
        if(showerStart(p+i))return i;
    }
    return count;
}

// Bursts of ten and expanding rings of fifty share size 2000 with
// the ship exhaust and enemy trails. Check the whole draw before
// accepting it. Neither the exhaust nor a trail flashes above 127.
inline bool aftershock(Dot* out,const Spark* p,unsigned count){
    unsigned i=0;
    // Pink fragments precede the rings. The list compacts as they die.
    // Use their displacement from the moving source, never the index.
    while(i<count){
        auto& a=p[i];
        if(((a.colour>>16)&255)!=255 || (a.colour&255)<207 || (a.colour>>24)<128 || a.z!=200)break;
        float x=a.x-p[0].x,y=a.y-p[0].y;
        float lift=(.48f*y+.25f*x)/std::sqrt(625.f+x*x+y*y);
        out[i++]={a.x,a.y,a.z,{},a.colour,2000,lift,1,.82f};
    }
    while(i<count){
        auto q=p+i;
        // A wake can follow the final ring in the same upload.
        if(i && (q->colour>>24)==127){
            for(;i<count;i++){
                unsigned alpha=p[i].colour>>24;
                if(alpha>127 || p[i].z!=200)return false;
                float lift=-.61f*(1-alpha/127.f);
                out[i]={p[i].x,p[i].y,p[i].z,{},p[i].colour,2000,lift,1,1};
            }
            return true;
        }
        if(count-i<10)return false;
        bool ring=count-i>=50 && q[0].colour==q[25].colour &&
                  std::abs(q[0].x-q[25].x)<.002f && q[0].y>q[25].y &&
                  q[12].x>q[0].x && q[37].x<q[0].x;
        unsigned n=ring?50:10,top=0;
        for(unsigned j=0;j<n;j++){
            if(q[j].z!=200 || ((q[0].colour^q[j].colour)&0xffffff))return false;
            top=std::max(top,q[j].colour>>24);
        }
        if(ring){
            float r=(q[0].y-q[25].y)*.5f;
            float t=std::min(1.f,r/100.f);
            for(unsigned j=0;j<n;j++){
                float rise=.22f*t+.4f*t*std::clamp((q[j].x-q[0].x)/r,-1.f,1.f);
                out[i+j]={q[j].x,q[j].y,q[j].z,{},q[j].colour,2000,rise,1,1};
            }
        }else{
            if(top<=127)return false;
            scatter(out+i,q,n,2000);
        }
        i+=n;
    }
    return true;
}

// Four cardinal samples identify the moving centre without averaging
// the particles. Their varying radii would make an average wobble.
struct Orbit {
    float x=0,y=0;
    bool valid=false;
    static Orbit read(const unsigned char* data,unsigned bytes){
        if(bytes<100*stride)return {};
        float p[4][3];
        for(unsigned j=0;j<4;j++){
            std::memcpy(p[j],data+(j*25)*stride,sizeof p[j]);
            if(p[j][2]!=200)return {};
        }
        float x=p[0][0],y=p[1][1];
        if(!(std::abs(p[2][0]-x)<.002f && std::abs(p[3][1]-y)<.002f &&
             p[0][1]>y+9 && p[2][1]<y-9 && p[1][0]>x+9 && p[3][0]<x-9))return {};
        return {x,y,true};
    }
};

inline Orbit wave(const Spark* p,unsigned left){
    // The extra-life shockwave has twice as many points as a pickup.
    if(!p || left<200 || p[0].colour!=p[100].colour || (p[0].colour>>24)!=255 ||
       !(std::abs(p[0].x-p[100].x)<.002f && std::abs(p[50].y-p[150].y)<.002f &&
         p[0].y>p[50].y && p[100].y<p[50].y && p[50].x>p[0].x && p[150].x<p[0].x))return {};
    return {p[0].x,p[50].y,true};
}

// A 100-point ring can be followed by another ring, a 200-point
// shockwave, or a group of fading trails. A trailing run can itself
// be 100 points long, so length alone would lift its live tips.
inline bool ring(const Spark* p,unsigned left){
    if(left<100)return false;
    for(unsigned j=1;j<100;j++)if(p[j].colour!=p[0].colour)return false;
    return true;
}
inline bool trails(const Spark* p,unsigned left){
    if(left<2 || (p[0].colour>>24)!=255 || (p[1].colour>>24)==255)return false;
    for(unsigned i=1;i<left;i++){
        unsigned a=p[i].colour>>24;
        if(a!=255 && a>=(p[i-1].colour>>24))return false;
    }
    return true;
}

inline Orbit sun(const Dot* dots,unsigned used){
    if(used<2)return {};
    auto& a=dots[used-2];auto& b=dots[used-1];
    if(a.colour!=0xa0ffff00 || b.colour!=0x60ff0040 || a.x!=b.x || a.y!=b.y)return {};
    return {a.x,a.y,true};
}

constexpr float tallyLift=.258f;
struct Notice {
    float lift=0;
    bool pickup=false,matched=false;
};
inline Notice notice(const float* q){
    // The 1024-square atlas uses one row for digits and one for
    // HYPER SCORING. The counter and tutorial use different atlases.
    if(q[2]!=200 || q[13]!=200 || q[24]!=200)return {};
    bool digits=std::abs(q[7]-.762485f)<.0005f && std::abs(q[18]-.856273f)<.0005f;
    bool banner=std::abs(q[7]-.14251f)<.0005f && std::abs(q[18]-.26188f)<.0005f;
    if(!digits && !banner)return {};
    float h=std::hypot(q[0]-q[11],q[1]-q[12]);
    float y=(q[12]+q[23])*.5f;
    unsigned ink;
    std::memcpy(&ink,q+10,sizeof ink);
    // The spinning digits travel 12 units a tick towards the score.
    // Use the two opposite corners so rotation can't change the depth.
    if(digits && (ink>>24)==255 && std::abs(h-23.1f)<.02f &&
       std::abs(std::hypot(q[0]-q[22],q[1]-q[23])-15.3f)<.02f &&
       y>=-120.01f && y<=.01f)return {tallyLift*(1-ramp(0,120,-y)),false,true};
    // Every part of a pickup shares the same fade, even though the
    // banner expands while its gold multiplier shrinks.
    unsigned rgb=ink&0xffffff;
    bool large=digits && rgb==0x7020c0 && std::abs(y)<.01f && h>=39.9f && h<=400.1f;
    bool gold=digits && rgb==0xffff00 && h<=56.1f &&
              (std::abs(y-.625f*h)<.02f || std::abs(y-1.75f*h)<.02f);
    if(q[1]!=q[23] || !(large || gold || (banner && std::abs(y)<.01f)))return {};
    float t=1-(ink>>24)/255.f;
    return {.09f+.72f*t*(2-t),true,true};
}


// A flash expands to about 480 game units while the ring travels 94.
inline float haloLift(float width){
    return .49f*std::clamp((width-48.f)/432.f,0.f,1.f);
}

// Paired 64/128 sprites travel down the game's Z axis in the intro.
// Ease the distant end into the panorama and cross the deck at Z=200.
inline float flightLift(float z){
    float d=200-z;
    return d>0?.72f*d/200.f:3.6f*d/(790.f-d);
}

constexpr unsigned fleece=191;
inline bool sheep(Dot* p,unsigned left,Dot* rear=nullptr){
    // The same wool pattern is used upside down in the level tally.
    // Check a complete icon, including the transparent gap. A single
    // white spark, an incomplete upload or a text draw can't start it.
    if(left<fleece || p->rgb()!=0xffffff || p[1].colour!=p->colour ||
       p[19].rgb()!=0x808080 || p[77].colour || p[190].rgb()!=0x707070)return false;
    float dx=p[1].x-p->x,dy=p[1].y-p->y;
    float s=dx*dx+dy*dy;
    if(!(s>1 && s<1400) || std::abs(p[2].x-p->x+dy)>.02f ||
       std::abs(p[2].y-p->y-dx)>.02f)return false;
    bool bonus=dx<0;
    // The first pixel settles at y=20 and then accelerates upwards.
    // Use this sheep's travel, independent of the number left to score.
    float rise=ramp(0,207,20-p->y);
    float entry=ramp(20,350,p->y);
    float centre=bonus?tallyLift+.47f*rise+.32f*entry:0;
    float fade=bonus?1-ramp(220,312,-p->y):1;
    for(unsigned j=0;j<fleece;j++){
        float x=p[j].x-p->x,y=p[j].y-p->y;
        float u=((x*dx+y*dy)/s-.5f)/6.7f;
        float v=((y*dx-x*dy)/s-10.f)/10.f;
        float wool=std::sqrt(std::max(0.f,1-u*u-v*v));
        float radius=(bonus?.024f:.013f)*wool;
        p[j].lift=centre+radius;
        p[j].compensation=bonus?.83f:1.f;
        p[j].opacity=fade;
        if(bonus && rear){
            // Split the original light across both sides of the fleece.
            // A single deep cap folds into a crescent when viewed obliquely.
            rear[j]=p[j];
            rear[j].lift=centre-radius;
            rear[j].opacity*=.44f;
            p[j].opacity*=.56f;
        }
    }
    return true;
}

inline bool formation(Dot* p,unsigned left){
    // The first ship has a four-pixel nose and two engine glows. At
    // spawn the spacing starts above 60 units. It settles at 1.5.
    if(left<184 || p->rgb()!=0xcfcfcf || p[182].colour!=0x70ffcf00 ||
       p[183].colour!=0x40ff2f00)return false;
    float dx=p[1].x-p->x,dy=p[1].y-p->y;
    float step=std::hypot(dx,dy);
    if(!(step>1.5f && step<70))return false;
    for(unsigned j=1;j<4;j++)
        if(p[j].rgb()!=0x808080 || std::abs(p[j].x-p->x-j*dx)>.02f ||
           std::abs(p[j].y-p->y-j*dy)>.02f)return false;
    float spread=ramp(1.5f,13,step);
    if(!spread)return true;
    for(unsigned j=0;j<182;j++){
        float x=p[j].x-p->x,y=p[j].y-p->y;
        float u=((x*dx+y*dy)/(step*step)-1.5f)/12;
        float v=((y*dx-x*dy)/(step*step)-9.5f)/10;
        float dome=std::max(0.f,1-.58f*u*u-.55f*v*v);
        float front=.15f+.54f*dome+.115f*direction(j).z;
        p[j].lift+=spread*(front-p[j].lift);
        p[j].compensation=1-.18f*spread;
    }
    return true;
}

inline bool rosette(Dot* p,unsigned left){
    // The rotating score pattern consists of concentric ten-point rings.
    if(left<10 || (p->colour>>24)%32!=31)return false;
    float r=std::hypot(p->x,p->y);
    if(!(r>1))return false;
    for(unsigned j=1;j<10;j++)
        if(p[j].colour!=p->colour || p[j].size!=p->size ||
           std::abs(std::hypot(p[j].x,p[j].y)-r)>.05f)return false;
    float front=.11f+.61f*ramp(15,390,r);
    for(unsigned j=0;j<10;j++){
        p[j].lift=front;
        p[j].compensation=.74f;
    }
    return true;
}

inline unsigned shape(Dot* p,unsigned n,unsigned capacity){
    unsigned end=n;
    for(unsigned i=0;i<n;){
        bool room=end+fleece<=capacity;
        if(sheep(p+i,n-i,room?p+end:nullptr)){
            if(room && p[i+1].x<p[i].x)end+=fleece;
            i+=fleece;
        }else if(formation(p+i,n-i))i+=184;
        else if(rosette(p+i,n-i))i+=10;
        else ++i;
    }
    return end;
}
}
