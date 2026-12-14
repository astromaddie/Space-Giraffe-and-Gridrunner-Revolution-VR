// Track the offscreen feedback separately from the final composite.
// Leave the history intact. Route only the on-screen feedback draws to
// their own surface, before the sprites, interface and text are drawn.
namespace vr {
using Device=IDirect3DDevice9;
using Surface=IDirect3DSurface9;
using Texture=IDirect3DTexture9;
using sgmath::Camera;
using sgmath::Vec;
template<class T> void release(T*& p){if(p)p->Release();p=nullptr;}
Camera eyes[2];
unsigned size=2160,frames=0,errors=0,background=0,foreground=0;
Device* game=nullptr;
Texture *stereo=nullptr,*flat=nullptr,*sky=nullptr;
Surface *color=nullptr,*screen=nullptr,*horizon=nullptr,*back=nullptr;
D3DFORMAT format=D3DFMT_A8R8G8B8;
bool active=false,onScreen=true;
bool checked(HRESULT hr){
    if(SUCCEEDED(hr))return true;
    if(++errors<=6)Log("VR D3D error %08lx at %u\n",hr,frames);
    return false;
}
#include "transfer.inl"
#include "deck.inl"
#include "frame.inl"
#include "relief.inl"
D3DMATRIX projection(const Camera& e);

Texture *lettering=nullptr,*art=nullptr;
Surface *textLayer=nullptr,*actorLayer=nullptr;
unsigned letters=0,actors=0;
#include "pointer.inl"
#include "points.inl"
void reset(){
    sprites.clear();
    marker={};ship={};pilot={};ray={};hat={};Upload::ready=false;
    release(textLayer);release(lettering);release(actorLayer);release(art);letters=actors=0;
    relief.clear();
    active=false;
    stop();
    release(back);release(screen);release(horizon);release(color);
    release(flat);release(sky);release(stereo);
    background=foreground=0;onScreen=true;
}
bool allocate(Device* d){
    D3DSURFACE_DESC desc{};
    if(!checked(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)) || !checked(back->GetDesc(&desc)))return false;
    auto make=[&](unsigned w,unsigned h,D3DFORMAT fmt,Texture** tex,Surface** surface){
        return checked(d->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,fmt,D3DPOOL_DEFAULT,tex,nullptr))
            && checked((*tex)->GetSurfaceLevel(0,surface));
    };
    Log("VR backing %ux%u format %d\n",desc.Width,desc.Height,desc.Format);
    if(!make(desc.Width,desc.Height,desc.Format,&art,&actorLayer))return false;
    if(!make(desc.Width,desc.Height,desc.Format,&lettering,&textLayer))return false;
    return relief.create(d) && make(2*size,size,format,&stereo,&color)
        && make(desc.Width,desc.Height,desc.Format,&flat,&screen)
        && make(desc.Width,desc.Height,desc.Format,&sky,&horizon);
}
void target(Surface* surface){onScreen=surface && surface==back;}
struct Layer {
    D3DVIEWPORT9 view{};
    RECT clip{};
    bool redirected=false;
    Layer(Device* d){
        if(!active || d!=game || !onScreen)return;
        IDirect3DBaseTexture9* t=nullptr;
        d->GetTexture(0,&t);
        bool feedback=t && g_rt_textures.count(t);
        Surface* dest=feedback?horizon:nullptr;
        unsigned* count=&background;
        // Text, including the counters and tutorial prompts, uses two atlases.
        // The textured triangles use a separate 64-square atlas.
        if(!feedback && t && t->GetType()==D3DRTYPE_TEXTURE){
            D3DSURFACE_DESC desc{};
            static_cast<Texture*>(t)->GetLevelDesc(0,&desc);
            if((desc.Width==928 && desc.Height==768) || (desc.Width==256 && desc.Height==128)){
                dest=textLayer;
                count=&letters;
            }else if(desc.Width==64 && desc.Height==64){
                dest=actorLayer;
                count=&actors;
            }
        }
        release(t);
        if(!feedback)++foreground;
        if(!dest)return;
        if(FAILED(d->GetViewport(&view)) || FAILED(d->GetScissorRect(&clip)) ||
            !checked(g_set_rt(d,0,dest)))return;
        if(!(*count)++)checked(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0));
        d->SetViewport(&view);d->SetScissorRect(&clip);
        redirected=true;
    }
    ~Layer(){
        if(!redirected)return;
        checked(g_set_rt(game,0,back));
        game->SetViewport(&view);game->SetScissorRect(&clip);
    }
};
struct Vertex {float x,y,z;DWORD rgb;float u,v;};
using Mesh=std::vector<Vertex>;
constexpr float pi=3.14159265f;
void quad(Mesh& m,Vertex a,Vertex b,Vertex c,Vertex d){m.insert(m.end(),{a,b,c,c,d,a});}
Vec direction(float a,float b){return {sinf(a)*cosf(b),sinf(b),-cosf(a)*cosf(b)};}
DWORD tint(float x){
    DWORD c=DWORD(std::clamp(x,0.f,1.f)*255+.5f);
    return 0xff000000u+c*0x10101u;
}
Mesh sphere(){
    Mesh m;
    auto point=[](int x,int y){
        float s=x/160.f,t=y/80.f,lon=(s-.5f)*2*pi,lat=(.5f-t)*pi;
        Vec p=direction(lon,lat)*7.f;
        float v=.5f-lat*.56f;
        float intensity=std::clamp(1.f-(fabsf(v-.5f)-.45f)*6.f,0.f,1.f);
        intensity*=.65f;
        return Vertex{p.x,p.y,p.z,tint(intensity),s*2-.5f,v};
    };
    for(int y=0;y<80;y++)for(int x=0;x<160;x++)
        quad(m,point(x,y),point(x+1,y),point(x+1,y+1),point(x,y+1));
    return m;
}
// Direct3D row-vector, positive clip W along the tracked forward vector.
D3DMATRIX projection(const Camera& e){
    D3DMATRIX p{};
    auto project=[&](int i,Vec v){
        float z=e.forward.dot(v);
        p.m[i][0]=(2*e.right.dot(v)-(e.r+e.l)*z)/(e.r-e.l);
        p.m[i][1]=(2*e.up.dot(v)-(e.t+e.b)*z)/(e.t-e.b);
        p.m[i][2]=(z-(i==3?.05f:0.f))*20.f/19.95f;
        p.m[i][3]=z;
    };
    project(0,{1,0,0});project(1,{0,1,0});project(2,{0,0,1});project(3,e.origin*(-1));
    return p;
}
bool composite(Device* d){
    static const Mesh dome=sphere();
    static const Mesh board=[]{
        Mesh m;
        // The grid, sharp arrowheads and plasma points are one playfield.
        // The lettering atlases also carry gameplay sprites such as sheep.
        constexpr float x=grjoy::halfWidth,y=grjoy::halfHeight,z=-grjoy::depth;
        quad(m,{-x,y,z,~0u,0,0},{x,y,z,~0u,1,0},{x,-y,z,~0u,1,1},{-x,-y,z,~0u,0,1});
        return m;
    }();
    Surface *saved=nullptr,*savedZ=nullptr;
    IDirect3DStateBlock9* state=nullptr;
    if(!checked(d->StretchRect(back,nullptr,screen,nullptr,D3DTEXF_NONE)) ||
       !checked(d->CreateStateBlock(D3DSBT_ALL,&state)))return false;
    if(!checked(d->GetRenderTarget(0,&saved)) || !checked(g_begin_scene(d))){
        release(saved);release(state);return false;
    }
    d->GetDepthStencilSurface(&savedZ);
    bool ok=checked(d->SetDepthStencilSurface(nullptr)) && checked(g_set_rt(d,0,color));
    if(ok){
        d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
        d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
        for(auto s:{D3DRS_ZENABLE,D3DRS_LIGHTING,D3DRS_FOGENABLE,D3DRS_ALPHATESTENABLE,
                    D3DRS_SCISSORTESTENABLE,D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_SRGBWRITEENABLE})
            d->SetRenderState(s,FALSE);
        d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
        d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
        d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);
        d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
        d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
        d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
        d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
        d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
        d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
        d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);
        d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
        d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
        g_set_sampler(d,0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);g_set_sampler(d,0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
        g_set_sampler(d,0,D3DSAMP_ADDRESSU,D3DTADDRESS_MIRROR);g_set_sampler(d,0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
        D3DMATRIX identity{};
        for(int i=0;i<4;i++)identity.m[i][i]=1;
        d->SetTransform(D3DTS_WORLD,&identity);d->SetTransform(D3DTS_VIEW,&identity);
        if(background)ok=relief.update(d) && ok;
        else relief.valid=false;
        ok=sprites.flush(d) && ok;
        // Point batches may already have written both eyes this tick.
        if(!sprites.draws)
            checked(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0));
        auto draw=[&](Texture* tex,const Mesh& mesh,bool additive){
            g_set_texture(d,0,tex);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE,additive);
            ok=checked(g_draw_up(d,D3DPT_TRIANGLELIST,UINT(mesh.size()/3),mesh.data(),sizeof(Vertex))) && ok;
        };
        for(unsigned i=0;i<2;i++){
            auto proj=projection(eyes[i]);
            D3DVIEWPORT9 vp{i*size,0,size,size,0,1};
            checked(d->SetViewport(&vp));checked(d->SetTransform(D3DTS_PROJECTION,&proj));
            if(background){
                relief.begin(d,proj,.25f);
                draw(sky,dome,sprites.draws!=0);
                relief.end(d);
            }
            draw(flat,board,background || sprites.draws);
            if(actors)draw(art,board,true);
            if(letters)draw(lettering,board,true);
            ok=drawBeam(d,i) && ok;
        }
    }
    checked(g_set_rt(d,0,saved));checked(d->SetDepthStencilSurface(savedZ));
    checked(state->Apply());checked(g_end_scene(d));
    release(saved);release(savedZ);release(state);
    return ok;
}
#ifdef VR_CHECK
#include "capture.inl"
void checkPad(){
    pad::live={};
    if(frames>=518 && frames<526)pad::live.axis[1]=.85f;
    if(frames>=545 && frames<553){
        const bool up[]={true,false,false,false};
        grjoy::arrows(pad::live.axis,up);
    }
    pad::live.button[0]=frames>400 && frames<1190 && (frames%115)<11;
    if(frames>=1190 && (frames<1553 || frames>=1850) && frames<2130){
        pad::live.axis[0]=.8f*cosf(frames*.028f);pad::live.axis[1]=.6f*sinf(frames*.028f);
        pad::live.axis[2]=.9f;pad::live.axis[3]=-.4f;
    }
}
#endif
void present(Device* d){
    if(d!=game)return;
    if(active){
        if(composite(d)){
#ifdef VR_CHECK
            if(frames%10==0 || (frames>=1551 && frames<=1650) || frames==2013)
                Log("Pilot %u ship %d %.4f %.4f follow %d push %.3f %.3f\n",frames,int(ship.valid),ship.x,ship.y,
                    int(pilot.follow),pilot.x,pilot.y);
            if(frames==515 || frames==540 || frames==568 || frames==1551 || frames==1552 ||
               frames==1615 || frames==1650 || frames==2013 || frames==2055)capture(d);
#endif
            submit();
        }else reset();
    }
    if(frames%120==0)Log("VR tick %u feedback %u scene %u errors %u\n",frames,background,foreground,errors);
    if(frames%120==0)Log("VR sprite batches %u art %u lettering %u\n",sprites.draws,actors,letters);
    sprites.discard();sprites.draws=0;letters=actors=0;
    background=foreground=0;
    if(++frames<3)return;
    if(!stereo && !errors && (!initialize() || !allocate(d))){reset();++errors;return;}
    if(stereo)active=start();
#ifdef VR_CHECK
    checkPad();
#endif
    updatePilot();
}
}
