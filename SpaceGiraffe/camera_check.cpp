#include "camera.h"
#include "steer.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
using namespace sgmath;
void require(bool ok,const char* name){
    if(!ok){std::fprintf(stderr,"Failed %s\n",name);std::exit(1);}
}
void pointing(){
    using namespace sgsteer;
    // Exercise the production parser with both Neon ribbon layouts.
    float m[]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,1,700};
    Player player;
    player.model(24,m);
    require(player.clip.z==0,"enemy does not claim pointer");
    player.model(16,m);player.model(16,m);player.model(24,m);
    require(player.clip.z==700,"centre model");
    Web w;
    for(int stride:{18,24}){
        Vertex v[4*24+6+2*15*6]{};
        auto point=[](Vertex* q,float x,float z){
            auto ndc=Vec{x/z,0,(z-100)*100/(99*z)};
            q[2].ndc=q[5].ndc=ndc;
        };
        for(int i=0;i<=4;i++){
            float x=100.f*(i-2);
            auto q=v+i*stride;
            point(q,x,700);
            if(i==4)break;
            point(q+6,x,700);point(q+12,x+60,1300);
            q[6].ndc=q[7].ndc={(x+100)/700,0,0};
            q[12].ndc=q[13].ndc={(x+160)/1300,0,0};
        }
        int n=4*stride+6;
        w=Web::read(v,n,m,{-70,0,500});
        require(w.count==4 && !w.loop && std::abs(w.position-1.5f)<.001f,"airborne on twisting web");
        Marker mark;
        mark.build(w,3);
        auto stop=world({150,0,700});
        require(mark.count && mark.count%6==0 && mark.count<=sizeof(mark.vertices)/sizeof(*mark.vertices)
                && length(mark.center-stop)<.0001f,"stop at selected opening during jump");
        auto path=(stop*.8f+world({210,0,1300})*.2f)*.994f;
        bool lit=false;
        for(unsigned i=0;i<mark.count;i++){
            auto pt=mark.vertices[i];
            require(length(pt.position)<3,"finite lane highlight");
            if(length(pt.position-path)<.0001f && pt.colour)lit=true;
        }
        require(lit,"glow follows twisting lane");
        for(float dx:{-.032f,.032f}){
            Camera eye{{dx,.03f,.05f},{1,0,0},{0,1,0},{0,0,-1},-1.1f,.9f,-1,1};
            float p[16];mark.project(eye,p);
            auto clip=[&](int i){
                return mark.center.x*p[i]+mark.center.y*p[i+1]+mark.center.z*p[i+2]+p[i+3];
            };
            require(std::abs(clip(0)/clip(12)-((stop.x-dx)/(.05f-stop.z)+.1f))<1e-5f &&
                    std::abs(clip(4)/clip(12)+.03f/(.05f-stop.z))<1e-5f,"stereo stop alignment");
        }
        mark.build(Web::read(v,n,m,{150,0,700}),3);
        require(mark.count && length(mark.center-stop)<.0001f,"stop stays put on arrival");
        mark.build(w,-1);require(!mark.count,"no marker after release");
        mark.build(w,4);require(!mark.count,"no marker beyond last lane");
        // Whip quads join at their projected endpoints even as Z changes.
        // Preserve the target and both rails when the ribbon batch grows.
        for(int tail=0;tail<2;tail++){
            auto first=v+n+tail*15*6;
            for(int i=0;i<15;i++){
                auto q=first+i*6;
                float x=.04f*i-.35f*tail;
                q[2].ndc=q[5].ndc={x,-.5f,.82f-.003f*i};
                q[0].ndc=q[1].ndc={x+.04f,-.5f,.82f-.003f*i};
            }
            auto attached=Web::read(v,n+(tail+1)*15*6,m,{-70,0,500});
            require(attached.count==w.count && attached.loop==w.loop && attached.position==w.position,
                    "whip leaves the player on the same lane");
            for(int i=0;i<=w.count;i++)
                require(length(attached.edge[i]-w.edge[i])==0 &&
                        length(attached.backEdge[i]-w.backEdge[i])==0,"whip cannot move lane markers");
        }
        require(!Web::read(v+n,15*6,m,player.clip).count,"whip alone is not a web");
        require(!Web::read(v,n-6,m,player.clip).count,"incomplete web");
        require(!Web::read(v,n,m,{}).count,"missing player");
        v[6].ndc.x=.8f;
        require(!Web::read(v,n,m,player.clip).count,"broken rim");
        require(!Web::read(v,n+15*6,m,player.clip).count,"whip cannot mask a broken rim");
    }
    Pilot p;
    auto aim=[&](int i){
        Vec hand{.18f,-.24f,-.32f},v=(w.edge[i]+w.edge[i+1])*.5f-hand;
        return Ray{hand,v*(1/length(v))};
    };
    auto left=aim(0),right=aim(3);
    p.update(w,left,false);require(p.selected<0,"idle hand");
    p.update(w,right,false);require(p.selected==3 && p.axis>0,"sweep right");
    for(auto& e:w.edge)e.x+=.45f;
    p.update(w,right,false);require(p.selected==3,"camera motion cannot steer");
    for(auto& e:w.edge)e.x-=.45f;
    p.update(w,left,true);require(p.selected<0 && p.axis==0,"stick takes over");
    p.update(w,right,true); // Still holding the stick as the hand moves.
    for(int i=0;i<18;i++)p.update(w,right,false);
    require(p.selected<0 && p.axis==0,"stick release requires a fresh sweep");
    p.update(w,left,false);require(p.selected==0 && p.axis<0,"sweep left");
    p.update(w,{},false);require(p.selected<0 && p.axis==0,"tracking loss");
    p.update(w,left,false);require(p.selected<0,"tracking returns stationary");
    p.update(w,right,false);p.update({},right,false);
    require(p.selected<0 && p.axis==0,"no gameplay");
    // Aim at the -1.65 m reference plane. A broad miss may acquire
    // steering, but a distant idle hand cannot take over the pad.
    auto at=[](float x,float y){
        Vec dir{x,y,-1.65f};
        return Ray{{},dir*(1/length(dir))};
    };
    p.update(w,at(-.1f,.65f),false);
    p.update(w,at(-.09f,.65f),false);require(p.selected<0,"ignore idle tremor");
    p.update(w,at(-.085f,.65f),false);require(p.selected==1,"wider initial acquisition");
    p.update(w,at(8,4),false);require(p.selected==3,"past right end");
    p.update(w,at(-8,-4),false);require(p.selected==0,"past left end");
    p.update(w,at(-.08f,6),false);require(p.selected==1,"follow well above rim");
    p.update(w,at(.08f,6),false);require(p.selected==2,"cross lanes above rim");
    p.update(w,at(.08f,6),true);p.update(w,at(.08f,6),false);
    require(p.selected<0 && p.axis==0,"stationary stick release");
    p.update(w,at(-.08f,6),false);require(p.selected<0,"distant hand cannot acquire");
    p.update(w,left,true);p.update(w,right,false);
    require(p.selected==3,"fresh sweep immediately after stick");
    p.update(w,at(.005f,0),false);
    p.update(w,at(.01f,0),false);require(p.selected==2,"small motion filtered");
    p.update(w,at(.013f,0),false);
    require(std::abs(p.origin.x-.013f)<1e-5f,"eight millimetre update");
    auto held=p.sample(right,100000000);
    require(p.sample({},165000000).dir.x==held.dir.x,"hold last pose for 65 ms");
    p.update(w,p.sample({},165000001),false);
    require(p.selected<0 && p.axis==0,"gap timeout never refreshes itself");
    p.update(w,left,false);p.update(w,p.sample(right,200000000),false);
    p.update(w,{},false);require(!p.sample({},210000000).valid(),"focus or recenter clears grace");
    p.update(w,left,false);p.update(w,p.sample(right,300000000),false);
    p.update(w,right,true);require(!p.sample({},310000000).valid(),"stick clears grace");
    p.update(w,p.sample(left,400000000),false);
    p.update({},left,false);require(!p.sample({},410000000).valid(),"no gameplay clears grace");
    Web ring;
    ring.count=4;ring.loop=true;
    ring.edge[0]=ring.edge[4]={-.6f,-.35f,-1.65f};
    ring.edge[1]={.6f,-.35f,-1.65f};ring.edge[2]={.6f,.35f,-1.65f};
    ring.edge[3]={-.6f,.35f,-1.65f};
    require(ring.nearest(at(4,3),1)==2,"radial reach across noncircular loop");
    require(ring.nearest(at(-8,1),2)==3,"loop follows far sweep");
    require(ring.nearest(at(0,0),3)==3,"ambiguous loop centre holds lane");
    w.loop=true;w.position=.5f;
    p.update(w,left,false);p.update(w,right,false);
    require(p.axis<0,"take shortcut on loop");
    w.position=3.5f;
    for(int i=0;i<20;i++)p.update(w,right,false);
    require(p.axis==0 && p.selected==3,"hold lane");
}
void trails(){
    unsigned count=0;
    float closest=10,litClosest=10;
    for(int j=0;j<18;j++)for(int i=0;i<24;i++){
        float x=(i+.5f)/12-1,y=1-(j+.5f)/9;
        if(5.2f-7.6f*(x*x+y*y)<=0)continue;
        Vec source=backdrop(x,y);
        for(bool wake:{false,true}){
            float last=6,litLast=8,dimLast=8;
            for(int k=0;k<60;k++){
                auto p=filament(source,float(k)/59,wake);
                require(p.center.z<last,"continuous outward travel");
                require(p.light>=0 && p.light<=1,"finite brightness");
                if(!k || k==59)require(p.light==0,"fade ends");
                if(!k)require(sgsteer::length(p.center-source)<1e-5f,"same source");
                closest=std::fmin(closest,sgsteer::length(p.center)-sgsteer::length(p.half));
                float weight=sourceWeight(p.center,source)/255.f;
                float lit=1.f/(1+1.36f*weight),dim=1.f/(1-.22f*weight);
                require(p.center.z*lit<litLast && p.center.z*dim<dimLast,"no reversal as relief fades");
                require(k || weight==1,"thread leaves moving image");
                require(p.center.z>0 || weight==0,"fixed behind listener");
                litLast=p.center.z*lit;dimLast=p.center.z*dim;
                litClosest=std::fmin(litClosest,lit*(sgsteer::length(p.center)-sgsteer::length(p.half)));
                last=p.center.z;count+=2;
            }
            require(last<0,"passes viewer");
        }
    }
    require(litClosest>1,"lit thread clearance");
    std::printf("Brightest backdrop, minimum %.3f m from centre\n",litClosest);
    require(count<65536 && closest>1,"16-bit indices and viewer clearance");
    std::printf("Neon strands %u vertices, minimum %.3f m from centre\n",count,closest);
}
int main(){
    pointing();trails();
    float m[]={1,0,0,0, 0,1,0,0, 0,0,100.f/99.f,-10000.f/99.f, 0,0,1,0};
    require(level(m),"perspective");
    m[10]=1;require(!level(m),"reject orthographic");m[10]=100.f/99.f;
    Camera eye{{},{1,0,0},{0,1,0},{0,0,-1},-1,1,-1,1};
    auto x=[&](float origin,float z){
        eye.origin.x=origin;
        float c[16];eye.transform(m,c);
        return (z*c[2]+c[3])/(z*c[14]+c[15]);
    };
    float maxGap=0;
    for(int i=-32;i<=32;i++)for(int j=-24;j<=24;j++){
        float u=i/32.f,v=j/24.f;
        auto p=backdrop(u,v);
        float gap=std::hypot(p.x/p.z-designX*u,p.y/p.z-designY*v);
        maxGap=std::fmax(gap,maxGap);
        require(p.z>0 && gap<1e-6f,"web and backdrop share central rays");
    }
    std::printf("Maximum source ray mismatch %.8f\n",maxGap);
    require(backdrop(2.4f,0).z<0 && backdrop(0,-2.4f).z<0,"light extends past shoulders");
    // Compare a ribbon after perspective division and a matching mesh
    // point through the same centred, translated and asymmetric views.
    for(float dx:{-.18f,-.032f,.032f,.18f}){
        eye.origin={dx,.04f,.12f};
        eye.l=-1.2f;eye.r=1.05f;
        float a[16],b[16];
        eye.transform(m,a);eye.ribbon(b);
        for(float z:{210.f,567.99f,1120.f,2200.f}){
            float u=-1.43234f,v=-.492455f,ndc=(z-100)*100/(99*z);
            float w=100/(1-.99f*ndc);
            auto projected=[&](float* mat,float depth,int row){
                auto dot=[&](int i){return depth*(u*mat[i]+v*mat[i+1]+mat[i+2])+mat[i+3];};
                return dot(row)/dot(12);
            };
            for(int row:{0,4,8})
                require(std::abs(projected(a,z,row)-projected(b,w,row))<2.e-6f,"ribbon matches web");
        }
    }
    eye.origin={};eye.l=-1;eye.r=1;
    float last=1;
    for(float z:{300.f,900.f,1800.f,4000.f}){
        float delta=x(-.032f,z)-x(.032f,z);
        require(delta>0 && delta<last,"disparity falls with depth");
        require(std::abs(delta*z-.064f*450.f)<.001f,"IPD preserved");
        require(std::abs(x(.1f,z)*z+45.f)<.001f,"lateral tracking");
        last=delta;
    }
    eye.l=-1.2f;eye.r=1.35f;
    require(std::abs(x(0,900)+.15f/2.55f)<.00001f,"asymmetric projection");
    eye.l=-1;eye.r=1;
    eye.forward={1,0,0};eye.right={0,0,1};
    float c[16];eye.transform(m,c);
    require(c[12]>.9f && c[2]<-.99f && c[14]==0,"head turn");
    std::puts("Camera checks passed");
}
