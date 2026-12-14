#include "ribbonVS.h"
// The same renderer drives preview captures and live DXVK/OpenXR frames.
namespace vr {
using sgmath::Camera;using sgmath::level;
using Device=IDirect3DDevice9;
using Surface=IDirect3DSurface9;
using Texture=IDirect3DTexture9;
using Kind=D3DPRIMITIVETYPE;
template<class T> void release(T*& p){if(p)p->Release();p=nullptr;}
Camera eyes[2];
unsigned size=2160,frames=0,draws=0,batches=0,errors=0;
Device* game=nullptr;
// The game's Neon textures share the same square design coordinates.
// Increase their physical samples before they accumulate multiple generations.
constexpr UINT feedbackSize=768;
HRESULT(STDMETHODCALLTYPE *createTex)(Device*,UINT,UINT,UINT,DWORD,D3DFORMAT,D3DPOOL,Texture**,HANDLE*);
HRESULT STDMETHODCALLTYPE texture(Device* d,UINT w,UINT h,UINT levels,DWORD usage,D3DFORMAT fmt,
                                  D3DPOOL pool,Texture** out,HANDLE* shared){
    if(d==game && w==512 && h==512 && (usage&D3DUSAGE_RENDERTARGET)){
        w=h=feedbackSize;
        if(frames<300)Log("Neon target %ux%u format %d\n",w,h,int(fmt));
    }
    return createTex(d,w,h,levels,usage,fmt,pool,out,shared);
}
IDirect3DVertexShader9* ribbon=nullptr;
Texture *stereo=nullptr,*flat=nullptr;
Surface *color=nullptr,*depth=nullptr,*screen=nullptr,*original=nullptr,*oldZ=nullptr,*levelRT=nullptr;
D3DVIEWPORT9 oldView{};
RECT oldRect{};
bool internal=false,active=false;
D3DFORMAT format=D3DFMT_A8R8G8B8;
using DP=HRESULT(STDMETHODCALLTYPE*)(Device*,Kind,UINT,UINT);
using UP=HRESULT(STDMETHODCALLTYPE*)(Device*,Kind,UINT,const void*,UINT);
DP dp;
UP up;
HRESULT(STDMETHODCALLTYPE *dip)(Device*,Kind,INT,UINT,UINT,UINT,UINT);
HRESULT(STDMETHODCALLTYPE *iup)(Device*,Kind,UINT,UINT,UINT,const void*,D3DFORMAT,const void*,UINT);
HRESULT(STDMETHODCALLTYPE *setTarget)(Device*,DWORD,Surface*);
HRESULT(STDMETHODCALLTYPE *setZ)(Device*,Surface*);
HRESULT(STDMETHODCALLTYPE *setView)(Device*,const D3DVIEWPORT9*);
HRESULT(STDMETHODCALLTYPE *setRect)(Device*,const RECT*);
HRESULT(STDMETHODCALLTYPE *endScene)(Device*);
HRESULT(STDMETHODCALLTYPE *clear)(Device*,DWORD,const D3DRECT*,DWORD,D3DCOLOR,float,DWORD);

bool checked(HRESULT hr);
#ifdef SG_PREVIEW
bool initialize(){return true;}
bool start(){
    for(int i=0;i<2;i++)eyes[i]={{i?.032f:-.032f,0,0},{1,0,0},{0,1,0},{0,0,-1},-1,1,-1,1};
    return true;
}
void submit(){}
void stop(){}
#else
#include "transfer.inl"
#ifdef SG_INTEROP_TEST
#include "interop_test.inl"
#else
#include "frame.inl"
#endif
#endif

bool checked(HRESULT hr){
    if(SUCCEEDED(hr))return true;
    if(++errors<=5)Log("stereo D3D error %08lx at %u\n",hr,frames);
    return false;
}
void restore(Device* d){
    if(!original || d!=game)return;
    checked(setTarget(d,0,original));checked(setZ(d,oldZ));
    checked(setView(d,&oldView));checked(setRect(d,&oldRect));
    release(original);release(oldZ);
}
#include "shader.inl"
#include "feedback.inl"
#include "pointer.inl"
void reset(){
    restore(game);
    stop();
    clearShaders();release(ribbon);
    feedback::reset();
    release(levelRT);release(screen);release(color);release(depth);release(flat);release(stereo);
    active=internal=false;
    rim::ring=nullptr;rim::mapped=nullptr;rim::ready=false;
    pilot={};player={};web={};ray={};paused=hud=false;
    draws=batches=0;
}
bool allocate(Device* d){
    Surface* back=nullptr;
    D3DSURFACE_DESC desc{};
    if(!checked(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)))return false;
    back->GetDesc(&desc);release(back);
    Log("stereo %ux%u each, backing %ux%u\n",size,size,desc.Width,desc.Height);
    auto target=[&](UINT w,UINT h,D3DFORMAT f,Texture** tex,Surface** surface){
        return checked(d->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,f,D3DPOOL_DEFAULT,tex,nullptr))
            && checked((*tex)->GetSurfaceLevel(0,surface));
    };
    return target(size*2,size,format,&stereo,&color)
        && target(desc.Width,desc.Height,desc.Format,&flat,&screen)
        && checked(d->CreateVertexShader(reinterpret_cast<const DWORD*>(ribbonVS),&ribbon))
        && feedback::create(d,desc)
        && checked(d->CreateDepthStencilSurface(size*2,size,D3DFMT_D16,D3DMULTISAMPLE_NONE,0,FALSE,&depth,nullptr));
}
bool bind(Device* d){
    if(original)return true;
    Surface* rt=nullptr;
    D3DSURFACE_DESC desc{};
    if(FAILED(d->GetRenderTarget(0,&rt)))return false;
    if((levelRT && levelRT!=rt) || FAILED(rt->GetDesc(&desc)) || desc.Width!=feedbackSize || desc.Height!=feedbackSize
        || FAILED(d->GetViewport(&oldView)) || FAILED(d->GetScissorRect(&oldRect))){
        release(rt);return false;
    }
    original=rt;
    d->GetDepthStencilSurface(&oldZ);
    if(!checked(setTarget(d,0,color)) || !checked(setZ(d,depth)) ||
       (!draws && !checked(clear(d,0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0)))){
        restore(d);return false;
    }
    if(!levelRT){levelRT=rt;rt->AddRef();}
    ++batches;
    return true;
}
HRESULT STDMETHODCALLTYPE draw(Device* d,Kind type,UINT first,UINT n){
    float m[16],rows[16];
    bool camera=!internal && active && d==game && n && SUCCEEDED(d->GetVertexShaderConstantF(0,m,4)) && level(m);
    bool mesh=camera && perspective(d);
    // The CPU-projected ribbon uses XYZ, normal, diffuse and two UV pairs.
    // Its vertex shader leaves c0..c3 untouched and only uses c4..c7.
    IDirect3DVertexShader9* previous=nullptr;
    if(camera && !mesh && type==D3DPT_TRIANGLELIST && m[15]>100 && levelRT){
        IDirect3DVertexBuffer9* vb=nullptr;
        UINT off=0,stride=0;
        if(SUCCEEDED(d->GetStreamSource(0,&vb,&off,&stride)) && stride==44){
            d->GetVertexShader(&previous);
            if(previous)rim::observe(vb,off,first,n,m);
        }
        release(vb);
    }
    if((!mesh && !previous) || !bind(d)){
        release(previous);
        restore(d);
        if(!internal && active && d==game && feedback::scene(d,type,first,n))return D3D_OK;
        return dp(d,type,first,n);
    }
    // Keep a single wide attachment bound across contiguous level draws.
    // No buffer retention: consume dynamic vertices before the game reuses them.
    if(mesh)player.model(type==D3DPT_TRIANGLELIST?n:0,m);
    HRESULT result=D3D_OK;
    if(previous && !checked(d->SetVertexShader(ribbon))){
        release(previous);restore(d);return dp(d,type,first,n);
    }
    for(unsigned i=0;i<2;i++){
        if(previous)eyes[i].ribbon(rows);
        else eyes[i].transform(m,rows);
        D3DVIEWPORT9 view{i*size,0,size,size,oldView.MinZ,oldView.MaxZ};
        RECT clip{LONG(i*size),0,LONG((i+1)*size),LONG(size)};
        if(!checked(setView(d,&view)) || !checked(setRect(d,&clip)) ||
           !checked(d->SetVertexShaderConstantF(0,rows,4)) ||
           !checked(result=dp(d,type,first,n)))break;
    }
    checked(d->SetVertexShaderConstantF(0,m,4));
    if(previous){checked(d->SetVertexShader(previous));release(previous);}
    ++draws;
    return result;
}
// Restore before any foreign draw, clear, render-target or viewport change.
HRESULT STDMETHODCALLTYPE indexed(Device*d,Kind t,INT base,UINT i,UINT v,UINT start,UINT n){
    restore(d);return dip(d,t,base,i,v,start,n);
}
HRESULT STDMETHODCALLTYPE user(Device*d,Kind t,UINT n,const void* p,UINT stride){
    restore(d);return up(d,t,n,p,stride);
}
HRESULT STDMETHODCALLTYPE indexedUser(Device*d,Kind t,UINT i,UINT v,UINT n,const void* idx,D3DFORMAT f,const void* p,UINT stride){
    restore(d);return iup(d,t,i,v,n,idx,f,p,stride);
}
HRESULT STDMETHODCALLTYPE target(Device*d,DWORD i,Surface* p){restore(d);return setTarget(d,i,p);}
HRESULT STDMETHODCALLTYPE zbuffer(Device*d,Surface* p){restore(d);return setZ(d,p);}
HRESULT STDMETHODCALLTYPE viewport(Device*d,const D3DVIEWPORT9* p){restore(d);return setView(d,p);}
HRESULT STDMETHODCALLTYPE rect(Device*d,const RECT* p){restore(d);return setRect(d,p);}
HRESULT STDMETHODCALLTYPE end(Device*d){restore(d);return endScene(d);}
HRESULT STDMETHODCALLTYPE erase(Device*d,DWORD n,const D3DRECT* r,DWORD flags,D3DCOLOR c,float z,DWORD s){
    restore(d);return clear(d,n,r,flags,c,z,s);
}

// Keep menus and the HUD on the original image plane.
// Let hardware clip behind the viewer, including when looking away.
bool composite(Device* d){
    Surface *back=nullptr,*saved=nullptr,*savedZ=nullptr;
    IDirect3DStateBlock9* state=nullptr;
    if(!checked(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)))return false;
    bool ok=checked(d->StretchRect(back,nullptr,screen,nullptr,D3DTEXF_NONE));
    release(back);
    if(!ok || !checked(d->CreateStateBlock(D3DSBT_ALL,&state)))return false;
    if(!checked(d->GetRenderTarget(0,&saved)) || !checked(d->BeginScene())){
        release(saved);release(state);return false;
    }
    d->GetDepthStencilSurface(&savedZ);
    internal=true;
    ok=checked(setZ(d,nullptr)) && checked(setTarget(d,0,color));
    if(ok){
        if(!draws)checked(clear(d,0,nullptr,D3DCLEAR_TARGET,0,1,0));
        d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
        d->SetFVF(D3DFVF_XYZ|D3DFVF_TEX1);
        d->SetRenderState(D3DRS_ZENABLE,FALSE);d->SetRenderState(D3DRS_LIGHTING,FALSE);
        d->SetRenderState(D3DRS_FOGENABLE,FALSE);d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
        d->SetRenderState(D3DRS_COLORWRITEENABLE,15);d->SetRenderState(D3DRS_ALPHABLENDENABLE,draws!=0);
        d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);
        d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
        d->SetTexture(0,flat);
        d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
        d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
        d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
        d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
        d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);
        d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
        d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
        d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
        d->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);d->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
        D3DMATRIX identity{};
        for(int i=0;i<4;i++)identity.m[i][i]=1;
        d->SetTransform(D3DTS_WORLD,&identity);d->SetTransform(D3DTS_VIEW,&identity);
        if(feedback::split)ok=feedback::advance(d);
        else feedback::valid=false;
        const float plane[]={900,0,0,0, 0,900,0,0, 0,0,0,0, 0,0,0,900};
        struct Vertex{float x,y,z,u,v;};
        const Vertex vertices[]={{-1,1,0,0,0},{1,1,0,1,0},{-1,-1,0,0,1},{1,-1,0,1,1}};
        sgsteer::Marker marker;
        if(hud && !paused && ray.valid())marker.build(web,pilot.selected);
        for(UINT i=0;i<2;i++){
            float m[16];eyes[i].transform(plane,m);
            D3DMATRIX proj{};
            for(int j=0;j<16;j++)proj.m[j%4][j/4]=m[j];
            D3DVIEWPORT9 vp{i*size,0,size,size,0,1};
            ok=ok && checked(setView(d,&vp)) && (!feedback::split || feedback::render(d,eyes[i]))
                && checked(d->SetTransform(D3DTS_PROJECTION,&proj))
                && checked(up(d,D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex)));
            d->SetPixelShader(nullptr);
            d->SetTexture(1,nullptr);
            ok=ok && drawBeam(d,i,marker);
        }
    }
    checked(setTarget(d,0,saved));checked(setZ(d,savedZ));
    checked(state->Apply());checked(endScene(d));
    release(saved);release(savedZ);release(state);
    internal=false;
    return ok;
}
#ifdef SG_TEST
#include "capture.inl"
void test(){
#ifndef SG_TEST_DXVK
    pad::live={};
    pad::live.axis[0]=frames>=1210 && frames<1230?.6f:0.f;
    pad::live.button[0]=(frames>=180 && frames<=914 && (frames%144>=36 && frames%144<50)) ||
                        (whipTest() && frames>1030);
#endif
    if(frames==(whipTest()?2940:1920))PostMessageA(g_window,WM_CLOSE,0,0);
}
#endif
void present(Device* d){
    if(game!=d)return;
    restore(d);
    if(active){
        if(composite(d)){
#ifdef SG_TEST
            if(whipTest()){
                if(frames==2520)capture(d);
            }else if(frames==1680 || frames==1710){
                char mode[16]{};
                if(GetEnvironmentVariableA("SG_CAPTURE",mode,sizeof mode) &&
                   frames==(!strcmp(mode,"move")?1710u:1680u))capture(d);
            }
#endif
            submit();
        }else reset();
    }
    if(frames%120==0)Log("VR tick %u draws %u batches %u errors %u feedback %u\n",frames,draws,batches,errors,feedback::split);
    feedback::finish();
    draws=batches=0;release(levelRT);
    ++frames;
    if(frames<3)return; // Allow the game to initialise audio before waiting on XR.
    if(!stereo && !errors && (!initialize() || !allocate(d))){reset();++errors;return;}
    if(stereo)active=start();
#ifdef SG_TEST
    test();
#endif
    updatePilot();
}
void install(Device* d){
    game=d;
#define HOOK(idx,func,orig) PatchVtbl(d,idx,reinterpret_cast<void*>(&func),reinterpret_cast<void**>(&orig))
    HOOK(23,texture,createTex);HOOK(26,rim::buffer,rim::create);
    HOOK(37,target,setTarget);HOOK(39,zbuffer,setZ);
    HOOK(42,end,endScene);HOOK(43,erase,clear);HOOK(47,viewport,setView);HOOK(75,rect,setRect);
    HOOK(81,draw,dp);HOOK(82,indexed,dip);HOOK(83,user,up);HOOK(84,indexedUser,iup);
#undef HOOK
}
}
