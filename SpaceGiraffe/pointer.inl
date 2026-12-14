constexpr int ControlsMenu=7; // DirectInput Start button
sgsteer::Player player;
sgsteer::Web web;
sgsteer::Pilot pilot;
sgsteer::Ray ray;
bool paused=false,hud=false;

// Observe only the game's dynamic Neon triangle ring while it is mapped
// for upload. Never map for reading or retain a pointer after Unlock.
namespace rim {
using Buffer=IDirect3DVertexBuffer9;
using Vertex=sgsteer::Vertex;
HRESULT (STDMETHODCALLTYPE *create)(Device*,UINT,DWORD,DWORD,D3DPOOL,Buffer**,HANDLE*);
HRESULT (STDMETHODCALLTYPE *lock)(Buffer*,UINT,UINT,void**,DWORD);
HRESULT (STDMETHODCALLTYPE *unlock)(Buffer*);
Buffer* ring=nullptr;
const void* mapped=nullptr;
// Leave room for appended effects even on a maximum-size open web.
constexpr unsigned whipVertices=15*6;
Vertex copy[sgsteer::Web::limit*24+6+2*whipVertices];
unsigned offset=0,count=0;
bool ready=false;

HRESULT STDMETHODCALLTYPE begin(Buffer* b,UINT pos,UINT bytes,void** ptr,DWORD flags){
    auto hr=lock(b,pos,bytes,ptr,flags);
    if(b==ring){
        offset=pos;count=bytes/sizeof(Vertex);ready=false;
        mapped=SUCCEEDED(hr) && active && !(flags&D3DLOCK_READONLY) && bytes<=sizeof copy &&
               bytes%sizeof(Vertex)==0 && (count==4 || count==6 || (count>=54 && count%6==0))?*ptr:nullptr;
    }
    return hr;
}
HRESULT STDMETHODCALLTYPE end(Buffer* b){
    if(b!=ring || !mapped)return unlock(b);
    memcpy(copy,mapped,count*sizeof(Vertex));
    mapped=nullptr;
    auto hr=unlock(b);
    ready=SUCCEEDED(hr);
    // The level picker also previews the web. Require the in-game
    // life icon, which is drawn after the level and before any menus.
    if(ready && count==6 && copy[0].ndc.x==158 && copy[0].ndc.y==288 &&
       copy[2].ndc.x==62 && copy[1].ndc.y==192)hud=true;
    // A full-width dark panel overlays the frozen level in the pause menu.
    if(ready && count==4 && copy[0].colour==0xa0000000u &&
       copy[0].ndc.x<-500 && copy[1].ndc.x>500 &&
       copy[0].ndc.y<-300 && copy[2].ndc.y>300)paused=true;
    return hr;
}
HRESULT STDMETHODCALLTYPE buffer(Device* d,UINT bytes,DWORD usage,DWORD fvf,D3DPOOL pool,Buffer** out,HANDLE* h){
    auto hr=create(d,bytes,usage,fvf,pool,out,h);
    if(SUCCEEDED(hr) && d==game && bytes==32768*sizeof(Vertex) && (usage&D3DUSAGE_DYNAMIC) && !fvf){
        ring=*out;ready=false;mapped=nullptr;
        PatchVtbl(ring,11,reinterpret_cast<void*>(&begin),reinterpret_cast<void**>(&lock));
        PatchVtbl(ring,12,reinterpret_cast<void*>(&end),reinterpret_cast<void**>(&unlock));
    }
    return hr;
}
void observe(Buffer* b,UINT off,UINT first,UINT n,const float* m){
    if(ready && b==ring && count==3*n && offset==off+first*sizeof(Vertex)){
        auto w=sgsteer::Web::read(copy,count,m,player.clip);
        if(w.count)web=w;
    }
}
}

sgsteer::Ray handRay(){
#if !defined(SG_PREVIEW) && !defined(SG_INTEROP_TEST)
    auto& c=xr.controls;
    if(!active || !c.neutral || pad::center || !c.pointerSpace)return {};
    XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
    get.action=c.pointer;
    XrActionStatePose pose{XR_TYPE_ACTION_STATE_POSE};
    XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
    constexpr auto valid=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                         XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    if(XR_FAILED(xrGetActionStatePose(xr.session,&get,&pose)) || !pose.isActive ||
       XR_FAILED(xrLocateSpace(c.pointerSpace,xr.local,xr.frame.predictedDisplayTime,&loc)) ||
       (loc.locationFlags&valid)!=valid)return pilot.sample({},xr.frame.predictedDisplayTime);
    const auto& p=loc.pose.position;
    const auto& q=loc.pose.orientation;
    sgmath::Rotation r{{q.x,q.y,q.z},q.w};
    return pilot.sample({xr.inverse.rotate(sgmath::Vec{p.x,p.y,p.z}-xr.anchor),
                         xr.inverse.rotate(r.rotate({0,0,-1}))},xr.frame.predictedDisplayTime);
#else
    return {};
#endif
}

#ifdef SG_TEST
bool whipTest(){
    static const bool enabled=[]{
        char mode[16]{};
        return GetEnvironmentVariableA("SG_CAPTURE",mode,sizeof mode) && !strcmp(mode,"whip");
    }();
    return enabled;
}
#endif

void updatePilot(){
    ray=handRay();
#ifdef SG_TEST
    if(active && web.count>=6 && frames>=1440 && (frames<1830 || whipTest())){
        sgmath::Vec hand{.21f,-.25f,-.38f};
        static sgmath::Vec target;
        if(frames==1440 || frames==1450 || frames==1570){
            int lane=frames==1450?web.count/2-3:web.count/2+2;
            target=(web.edge[lane]+web.edge[lane+1])*.5f;
        }
        if(frames==1690 && !web.loop){
            // Aim well past the first open end, then hold still.
            auto project=[&](sgmath::Vec p){
                return hand+(p-hand)*((1.65f+hand.z)/std::max(.05f,hand.z-p.z));
            };
            auto end=project(web.edge[0]);
            auto out=end-project(web.edge[1]);
            target=end+out*(1.8f/std::max(.001f,sgsteer::length(out)));
        }
        // Follow the first pickup, then cross the web with the whip out.
        if(whipTest() && frames>=1830 && frames%75==0){
            int lane=(frames/75)%2?1:web.count-2;
            target=(web.edge[lane]+web.edge[lane+1])*.5f;
        }
        auto dir=target-hand;
        if(sgsteer::length(dir)>.1f)ray={hand,dir*(1/sgsteer::length(dir))};
    }
#endif
    if(!hud || paused || pad::live.button[ControlsMenu])ray={};
    pilot.update(web,ray,pad::live.axis[0]!=0 || pad::live.axis[1]!=0);
#ifdef SG_TEST
    if(frames%30==0 || (whipTest() && frames>=2300))Log("Rim %u lanes %d position %.3f target %d axis %.3f paused %d hud %d\n",
        frames,web.count,web.position,pilot.selected,pilot.axis,paused,hud);
#endif
    web={};player={};paused=hud=false;rim::ready=false;
}

void steer(DIJOYSTATE& j){
    if(j.rgbButtons[ControlsMenu] || pad::live.axis[0]!=0 || pad::live.axis[1]!=0 ||
       std::hypot(float(j.lX-pad::scale(0)),float(j.lY-pad::scale(0)))>.09f*(pad::high-pad::low)){
        pilot.overrideStick(ray);
        return;
    }
    if(pilot.axis!=0)j.lX=pad::scale(pilot.axis);
}

bool drawBeam(Device* d,unsigned eye,const sgsteer::Marker& marker){
    if(!marker.count)return true;
    grjoy::BeamVertex v[180];
    unsigned n=grjoy::beam(v,eyes[eye],size,ray.hand,marker.center,frames/60.,.55f);
    for(unsigned i=0;i<n;i++){
        v[i].x+=eye*size;
        v[i].z=std::clamp((1-36.f/450*v[i].rhw)*12000.f/11964,0.f,1.f);
    }
    RECT clip{LONG(eye*size),0,LONG((eye+1)*size),LONG(size)};
    checked(setRect(d,&clip));
    d->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
    d->SetRenderState(D3DRS_ZENABLE,TRUE);
    d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
    d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    d->SetTexture(0,nullptr);
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    bool ok=checked(setZ(d,depth)) && (!n || checked(up(d,D3DPT_TRIANGLELIST,n/3,v,sizeof(*v))));
    float m[16];marker.project(eyes[eye],m);
    D3DMATRIX projection{};
    for(int j=0;j<16;j++)projection.m[j%4][j/4]=m[j];
    d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE);
    d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    ok=ok && checked(d->SetTransform(D3DTS_PROJECTION,&projection)) &&
       checked(up(d,D3DPT_TRIANGLELIST,marker.count/3,marker.vertices,sizeof(marker.vertices[0])));
    d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
    checked(setZ(d,nullptr));
    d->SetRenderState(D3DRS_ZENABLE,FALSE);
    d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    d->SetFVF(D3DFVF_XYZ|D3DFVF_TEX1);
    d->SetTexture(0,flat);
    return ok;
}
