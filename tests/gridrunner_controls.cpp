#include "pilot.h"
#include "impact.h"
#include "laser.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace grjoy;
using namespace sgmath;
static void impacts(){
    using namespace grfx;
    static_assert(sizeof(Direction)==4*sizeof(float));
    float sums[3]{},squares[3]{};
    for(unsigned i=0;i<burst;i++){
        auto d=direction(i),later=direction(i+10*burst);
        assert(d.x==later.x && d.y==later.y && d.z==later.z);
        float xyz[]={d.x,d.y,d.z};
        assert(d.x*d.x+d.y*d.y+d.z*d.z<=1.00001f);
        assert(d.wing>=-1 && d.wing<=1);
        for(int k=0;k<3;k++){sums[k]+=xyz[k];squares[k]+=xyz[k]*xyz[k];}
    }
    for(int k=0;k<3;k++){
        assert(std::abs(sums[k])<.005f*burst);
        assert(squares[k]>.19f*burst && squares[k]<.22f*burst);
    }
    Sample s{};
    for(int a=207;a>=0;--a){
        for(unsigned i=0;i<8;i++)s.data[i*stride+23]=i==unsigned(a)%8?255:a;
        assert(std::abs(s.phase(burst)-(1-a/207.f))<1.e-6f);
    }
    float x=5.89f/2;
    std::memcpy(s.data+stride,&x,4);
    assert(std::abs(s.phase(100)-.5f)<1.e-6f);
    x=38.51f;
    std::memcpy(s.data+stride,&x,4);
    assert(s.phase(600)==1 && s.phase(3)<0);
    // Rotate a four-dot nose and check that the two arms stay symmetric.
    for(float step:{1.5f,6.3f,10.8f}){
        Fan fan;
        for(int i=0;i<4;i++)assert(!fan.point(-90,31+i*step,i?0xfe808080:0xfecfcfcf));
        assert(!fan.point(-90-10*step,31+2*step,0xfe808080));
        float left=fan.point(-90-19*step,31-8*step,0xfe808080);
        float right=fan.point(-90-19*step,31+11*step,0xfe808080);
        assert(left==right && left>=.214f && left<=.62f);
        assert(!fan.point(-90,31,0x70ffcf00) && !fan.next);
    }
    Fan other;
    assert(!other.point(1,1,0xfecfcfcf) && !other.point(2,1,0xff808080) && !other.next);
}

static void sparks(){
    using namespace grfx;
    Spark p[1200]{};
    Dot dots[100]{};
    assert(!sparkStep(nullptr,1200) && !sparkStep(p,19));
    // All three effects occur in draws of this length. A random opaque
    // point shouldn't split a group or restart the phase.
    for(auto step:{burst,debris}){
        for(unsigned i=0;i<1200;i++){
            unsigned a=i%7?140-i/step:255;
            p[i]={15,-78,200,{},(a<<24)|0xff3300};
        }
        assert(sparkStep(p,1200)==step);
        assert(std::abs(phaseOf(p,step)-(1-140/207.f))<1e-6f);
        assert(phaseOf(p+1199,1,true)<0);
    }
    p[1].colour=0x08ff3300;
    assert(sparkStep(p,1200)==spray && sparkStep(p,400)==spray);
    scatter(dots,p,spray,1000);
    for(unsigned j=0;j<spray;j++)assert(!dots[j].lift);
    float prior[spray]{};
    for(int t=1;t<=128;t++){
        for(unsigned j=0;j<spray;j++){
            p[j].x=15+.1f*t*(int(j)-10);
            p[j].y=-78+.08f*t*(int(j*7%20)-10);
            p[j].colour^=0xff000000;
            p[j+spray]=p[j];
            p[j+spray].colour^=0x80000000;
        }
        scatter(dots,p,spray,1000);
        scatter(dots+spray,p+spray,spray,1000);
        for(unsigned j=0;j<spray;j++){
            assert(dots[j].colour==p[j].colour && dots[j].x==p[j].x && dots[j].y==p[j].y);
            float z=dots[j].lift;
            assert((j%2?z>0:z<0) && z==dots[j+spray].lift);
            assert(std::abs(z)<=.691f && std::abs(z-prior[j])<.021f);
            prior[j]=z;
        }
    }
    // A short shower followed by two large ones, even with the same ink.
    for(unsigned i=0;i<851;i++)p[i]={float(i),0,200,{},0xb3ff5000};
    for(unsigned start:{0u,51u,451u}){
        float x=float(start);
        for(float dx:{0.f,1.f,-3.015944f,-.484152f,1.454746f}){
            x+=dx;p[start++].x=x;
        }
    }
    assert(showerStart(p) && showerSize(p,851)==51 && showerSize(p+51,800)==400);
    for(unsigned i=0;i<600;i++)p[i]={12,15,200,{},0xffffffff};
    assert(!showerStart(p));
    for(unsigned i=0;i<200;i++){
        float angle=i*6.2831853f/200;
        p[i]={13+60*std::sin(angle),-24+60*std::cos(angle),200,{},0xffff9100};
    }
    auto centre=wave(p,200);
    assert(centre.valid && centre.x==13 && std::abs(centre.y+24)<.001f);
    assert(!wave(p,100).valid && ring(p,100) && !trails(p,100));
    for(unsigned j=200;j<300;j++)p[j].colour=0xffff0000-((j%25)*10<<24);
    assert(!ring(p+200,100) && trails(p+200,100));
    p[212].colour=p[211].colour;
    assert(!trails(p+200,100));
    p[100].x+=1;
    assert(!wave(p,200).valid && !wave(nullptr,200).valid);
    p[100].x-=1;
    // One small ring, a spray of ten and the start of a trailing wake.
    for(unsigned i=0;i<50;i++)p[i]=p[4*i];
    for(unsigned i=50;i<60;i++)p[i]={float(i*6),0,200,{},0xe37600ff};
    assert(aftershock(dots,p,60));
    assert(dots[12].lift>0 && dots[37].lift<0 && dots[50].lift<0 && dots[51].lift>0);
    for(unsigned i=60;i<67;i++)p[i]={float(i),0,200,{},0x7f7600ff-((i-60)<<24)};
    assert(aftershock(dots,p,67) && dots[60].lift==0 && dots[66].lift<0);
    for(unsigned i=0;i<10;i++)p[i]={3,4,200,{},0x3f3c00ff};
    assert(!aftershock(dots,p,10));
    p[0].colour=0xfcff51df;p[1]={7,42,200,{},0xbeff77e3};p[2]={1,-30,200,{},0xfaff91ee};
    assert(aftershock(dots,p,3) && dots[0].lift==0 && dots[1].lift>0 && dots[2].lift<0);
}


static void stageEffects(){
    using namespace grfx;
    Sample s{};
    float last=0;
    for(float x:{6.4f,19.3f,38.51f,70.6f,109.1f,250.3f}){
        std::memcpy(s.data+stride,&x,sizeof x);
        float phase=s.phase(600);
        assert(phase>last);
        last=phase;
    }
    assert(last>6 && s.phase(100)==1);
    float x=-64;
    std::memcpy(s.data+3*stride,&x,sizeof x);
    assert(std::abs(s.phase(burst,true)-314.3f/315)<1.e-5f);
    assert(!haloLift(48) && haloLift(240)>.2f && haloLift(480)==.49f);
    assert(flightLift(200)==0 && flightLift(32)>.5f && flightLift(448)<0);
    assert(flightLift(9184)<-3 && flightLift(9184)>-3.6f);
    // Two complete tally entries moving at different heights beside a
    // collectible. Removing the first entry must not move the second.
    Dot dots[5*fleece]{};
    auto icon=[](Dot* p,float y,float step){
        for(unsigned j=0;j<fleece;j++){
            p[j]={0,y,200,{},0xa6ffffff,1200,0,1,1};
        }
        p[1].x=step;p[2].y+=step;
        p[19].colour=0xa6808080;p[77].colour=0;p[190].colour=0xa6707070;
        p[80].y+=step*10;
    };
    auto a=dots,b=dots+fleece,c=b+fleece;
    icon(a,-174,-1.7f);icon(b,20,-1.7f);icon(c,-174,1.7f);
    assert(!sheep(a,fleece-1));
    assert(shape(a,3*fleece,5*fleece)==5*fleece);
    auto rear=a+3*fleece;
    assert(rear[80].lift<a[80].lift-.045f && rear[80].lift>a[80].lift-.05f);
    assert(rear[80].opacity+a[80].opacity==1);
    assert(rear[0].lift==a[0].lift);
    assert(a[80].lift>.70f && b[80].lift>.26f && b[80].lift<.30f);
    assert(a[80].lift>a[0].lift+.02f && std::abs(c[80].lift)<.04f);
    float hold=b[80].lift;
    assert(shape(b,2*fleece,2*fleece)==2*fleece && b[80].opacity==1);
    assert(hold==b[80].lift);
    icon(a,-312,-1.7f);
    assert(sheep(a,fleece) && !a[80].opacity);
    a[77].colour=1;
    assert(!sheep(a,fleece));
    Dot flare[184]{};
    for(int i=0;i<4;i++){
        flare[i].colour=i?0x71808080:0x71cfcfcf;
        flare[i].y=18.3f*i;
    }
    flare[10].x=-18.3f*10;flare[10].y=18.3f;
    flare[182].colour=0x70ffcf00;flare[183].colour=0x40ff2f00;
    assert(!formation(flare,183) && formation(flare,184));
    assert(flare[10].lift>.55f && flare[0].lift>0 && !flare[182].lift);
    assert(!rosette(flare,184));
    Dot ring[10]{};
    for(unsigned j=0;j<10;j++){
        float angle=j*.62831853f;
        ring[j]={180*std::cos(angle),180*std::sin(angle),200,{},0x7f80ffff,1100,0,1,1};
    }
    assert(rosette(ring,10) && ring[3].lift>.3f);
    ring[9].x=0;
    assert(!rosette(ring,10));
}

static void scoring(){
    using namespace grfx;
    unsigned char ring[100*stride]{};
    auto point=[&](int i,float x,float y){
        float p[]={x,y,200};
        std::memcpy(ring+i*stride,p,sizeof p);
    };
    point(0,-68,46.54f);point(25,-30.1f,7);
    point(50,-68,-34.3f);point(75,-108.5f,7);
    auto centre=Orbit::read(ring,sizeof ring);
    assert(centre.valid && centre.x==-68 && centre.y==7);
    assert(!Orbit::read(ring,sizeof ring-1).valid);
    point(50,-69,-34.3f);
    assert(!Orbit::read(ring,sizeof ring).valid);
    Dot glow[2]{};
    glow[0].colour=0xa0ffff00;glow[1].colour=0x60ff0040;
    assert(!sun(glow,1).valid && sun(glow,2).valid);
    glow[1].x=1;assert(!sun(glow,2).valid);

    float q[66]{};
    q[2]=q[13]=q[24]=200;
    auto glyph=[&](float h,float w,float y,float angle,unsigned ink,bool banner=false){
        float dx=w*std::cos(angle),dy=w*std::sin(angle);
        float hx=-h*std::sin(angle),hy=h*std::cos(angle);
        q[0]=(dx-hx)/2;q[1]=y+(dy-hy)/2;
        q[11]=q[0]+hx;q[12]=q[1]+hy;
        q[22]=q[0]-dx;q[23]=q[1]-dy;
        q[7]=banner?.14251f:.762485f;q[18]=banner?.26188f:.856273f;
        std::memcpy(q+10,&ink,sizeof ink);
        return notice(q);
    };
    float last=0;
    for(int i=0;i<=200;i++){
        unsigned a=unsigned(255*(200-i)/200)<<24;
        auto giant=glyph(200+i,120,0,0,a|0x7020c0);
        auto cross=glyph(40+.2f*i,20,0,0,a|0x7020c0);
        auto gold=glyph(56,56,35,0,a|0xffff00);
        auto banner=glyph(80,240,0,0,a|0xc060f0,true);
        assert(giant.matched && giant.pickup && giant.lift>last);
        assert(giant.lift==cross.lift && cross.lift==gold.lift && gold.lift==banner.lift);
        last=giant.lift;
    }
    assert(last>.8f && last<.82f);
    for(int i=0;i<=10;i++){
        auto score=glyph(23.1f,15.3f,-12.f*i,i*.83f,0xff7a00ff);
        assert(score.matched && !score.pickup && score.lift<last);
        if(!i)assert(score.lift==tallyLift);
        last=score.lift;
    }
    assert(last==0);
    assert(!glyph(23.1f,15.3f,24,0,0xff7a00ff).matched);
    assert(!glyph(23.1f,11,-24,0,0xff7a00ff).matched);
    assert(!glyph(200,120,0,0,0xff707070).matched);
    assert(glyph(200,120,0,0,0xff7020c0).matched);
    q[18]=.397077f;assert(!notice(q).matched);
    printf("Orbit centres, pickup groups and rotating tally passed\n");
}


static void control(){
    Marker marker;
    const float projection[]={1.3636f,0,0,0,0,-1.7308f,0,0,0,0,1.025f,0,0,0,1,100};
    Point glow{-116,-135,200,0x70ffcf00u},halo=glow;
    halo.colour=0x40ff2f00u;
    marker.add(halo);
    assert(!marker.exhaust(projection).valid);
    marker.add(glow);halo.x+=1;
    marker.add(halo);assert(!marker.exhaust(projection).valid);
    halo.x-=1;
    marker.add(glow);marker.add(halo);
    auto ship=marker.exhaust(projection);
    assert(ship.valid && std::abs(ship.x+.52726f)<.0001f && std::abs(ship.y-.77886f)<.0001f);
    assert(!marker.exhaust(projection).valid);
    glow.y=halo.y=223;
    marker.add(glow);marker.add(halo);assert(!marker.exhaust(projection).valid);
    Vec hand={.22f,-.24f,-.43f};
    Ray ray{hand,ship.world()-hand,true};
    auto hit=ray.hit();
    assert(hit.valid && std::hypot(hit.x-ship.x,hit.y-ship.y)<1.e-6f);
    ray.dir={0,0,1};assert(!ray.hit().valid);
    ray.dir={1,0,-.2f};assert(!ray.hit().valid);
    ray.dir=ship.world()-hand;ray.tracked=false;assert(!ray.hit().valid);

    float axis[4]={0,0,.3f,.7f};
    bool buttons[4]={true,false,false,true};
    assert(arrows(axis,buttons) && axis[0]>.707f && axis[1]<-.707f && axis[2]==.3f && axis[3]==.7f);
    axis[0]=-.4f;axis[1]=0;
    assert(arrows(axis,buttons) && axis[0]==-.4f && !axis[1]);
    axis[0]=0;buttons[1]=true;buttons[3]=false;
    assert(arrows(axis,buttons) && axis[0]==0 && axis[1]==0);
    Hat hat;
    assert(hat.update(0,0)==Hat::neutral && hat.update(0,.55f)==Hat::neutral);
    assert(hat.update(0,.85f)==18000 && hat.update(0,.33f)==18000);
    assert(hat.update(0,.31f)==Hat::neutral);
    assert(hat.update(.32f,-.6f)==4500 && hat.update(.25f,-.6f)==4500);
    assert(hat.update(.14f,-.6f)==0 && hat.update(.25f,-.6f)==0);
    for(int k=0;k<8;k++){
        const bool down[]={k==0||k==1||k==7,k>=3&&k<=5,k>=5,k>=1&&k<=3};
        axis[0]=axis[1]=0;
        assert(arrows(axis,down) && hat.update(axis[0],axis[1])==4500u*k);
        assert(hat.update(0,0)==Hat::neutral);
    }
    Pilot p;
    Hit target{.42f,-.25f,true};
    p.update(ship,target,false);assert(!p.follow);
    p.update(ship,{.43f,-.23f,true},false);assert(!p.follow);
    p.update(ship,{.5f,-.25f,true},false);
    assert(p.follow && p.x>0 && p.y>0 && std::hypot(p.x,p.y)<1.00001f);
    p.update(target,target,false);assert(p.follow && !p.x && !p.y);
    p.update(target,{.434f,-.25f,true},false);assert(p.resting && !p.x && !p.y);
    p.update(target,{.445f,-.25f,true},false);assert(!p.resting && p.x>.5f);
    p.update(target,{.434f,-.25f,true},false);assert(!p.resting && p.x>0);
    p.update(target,{.429f,-.25f,true},false);assert(p.resting && !p.x && !p.y);
    p.update(ship,target,true);assert(!p.follow && !p.x && !p.y);
    for(int i=0;i<20;i++)p.update(ship,target,false);
    assert(!p.follow);
    p.update(ship,{-.9f,.85f,true},false);assert(p.follow && p.x<0 && p.y<0);
    p.update(ship,{},false);assert(!p.follow && !p.x && !p.y);
    p.update(ship,target,false);assert(!p.follow);
    p.update(ship,ship,false);assert(p.follow);
    p.update({},target,false);assert(!p.follow && !p.x && !p.y);
}

int main(){
    impacts();sparks();stageEffects();scoring();
    control();
    static_assert(sizeof(BeamVertex)==20);
    BeamVertex v[181]{};
    v[180].colour=0xcafef00d;
    auto check=[&](unsigned n){
        assert(n<=180 && !(n%3) && v[180].colour==0xcafef00d);
        for(unsigned i=0;i<n;i++)
            assert(std::isfinite(v[i].x)&&std::isfinite(v[i].y)&&v[i].z>=0&&v[i].z<=1&&v[i].rhw>0&&v[i].rhw<20.001f);
    };
    Camera e={{0,0,0},{1,0,0},{0,1,0},{0,0,-1},-1,1,-1,1};
    Vec h{0,0,-1},c{1,0,-1};
    assert(!beam(v,e,1000,h,h));
    assert(!beam(v,e,1000,h,{0,0,-2}));
    assert(!beam(v,e,1000,{0,0,1},{.5f,0,2}));
    assert(!beam(v,e,0,h,c));
    assert(!beam(v,e,1000,h,{NAN,0,-1}));
    unsigned n=beam(v,e,1000,h,c);
    check(n);
    assert(n==180);
    for(unsigned i=0;i<n;i++){
        assert(v[i].x>=515-.001f && v[i].x<=985+.001f);
        assert(std::abs(v[i].y-500)<=1.5f);
        if(v[i].x<516 || v[i].x>984 || std::abs(v[i].y-500)>1)assert(!v[i].colour);
    }
    assert(std::abs(v[0].x-515)<.001f && std::abs(v[n-1].x-985)<.001f);
    assert(std::abs(v[5*18].x-810)<.001f);
    assert((v[5*18+1].colour>>24)==119 && (v[5*18+1].colour&255)==52);
    assert((v[6*18+1].colour>>24)==107 && (v[9*18+1].colour>>24)==12);
    printf("1000px: endpoints %.1f %.1f fade starts %.1f peak ARGB %08x\n",v[0].x,v[n-1].x,v[5*18].x,v[5*18+1].colour);
    beam(v,e,1000,h,c,2,1);
    assert((v[5*18+1].colour&255)==217);
    n=beam(v,e,1000,{.2f,.2f,.1f},c);check(n);
    assert(n && v[0].z<.0001f);
    Vec hand{.2f,-.12f,-.55f},craft{-.22f,.26f,-2.15f};
    Vec d=craft-hand;d=d*(.03f/std::sqrt(d.dot(d)));
    for(int eye:{-1,1}){
        e.origin.x=eye*.032f;e.l=-1+eye*.05f;e.r=1+eye*.05f;e.b=-1.1f;e.t=.9f;
        n=beam(v,e,1000,hand,craft,2.5,1);
        assert(n==180);check(n);
        for(Vec p:{hand+d,craft-d}){
            int j=p.z>-1?0:n-18;
            float x=(v[j+(j?5:0)].x+v[j+(j?14:13)].x)*.5f;
            float y=(v[j+(j?5:0)].y+v[j+(j?14:13)].y)*.5f;
            float expectx=500.f*(1-(p.x-e.origin.x)/p.z-eye*.05f),expecty=500.f*(.9f+p.y/p.z);
            assert(std::abs(x-expectx)<.001f && std::abs(y-expecty)<.001f);
            printf("eye %+d z=%.4f projected (%.3f,%.3f) errors (%.6f,%.6f)\n",eye,p.z,x,y,x-expectx,y-expecty);
        }
    }
    std::mt19937 rng(1001);std::uniform_real_distribution<float> u(-2,2);
    for(int i=0;i<10000;i++)check(beam(v,e,2160,{u(rng),u(rng),u(rng)},{u(rng),u(rng),u(rng)},i/60.,u(rng)));
    printf("10000 mixed poses passed\n");
}
