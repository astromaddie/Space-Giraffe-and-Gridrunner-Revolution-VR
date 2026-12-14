#include "historyPS.h"
#include "bowlVS.h"
#include "streamVS.h"
#include "streamPS.h"

namespace feedback {
using sgmath::Vec;
constexpr UINT columns=24,rows=18,ticks=60;
struct Vertex {Vec pos;DWORD tint;float u,v;};
DWORD tint(float amount){
    return 0xff000000u+0x10101u*DWORD(255.f*amount+.5f);
}
struct Mesh {
    IDirect3DVertexBuffer9* vb=nullptr;
    IDirect3DIndexBuffer9* ib=nullptr;
    UINT count=0,faces=0;
    void reset(){release(vb);release(ib);}
    bool create(Device* d,const std::vector<Vertex>& verts,const std::vector<WORD>& indices){
        count=UINT(verts.size());faces=UINT(indices.size()/3);
        void* ptr=nullptr;
        if(!checked(d->CreateVertexBuffer(count*sizeof(Vertex),D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&vb,nullptr))
           || !checked(vb->Lock(0,0,&ptr,0)))return false;
        memcpy(ptr,verts.data(),count*sizeof(Vertex));
        if(!checked(vb->Unlock()) ||
           !checked(d->CreateIndexBuffer(indices.size()*sizeof(WORD),D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,
                                         D3DPOOL_DEFAULT,&ib,nullptr)) || !checked(ib->Lock(0,0,&ptr,0)))return false;
        memcpy(ptr,indices.data(),indices.size()*sizeof(WORD));
        return checked(ib->Unlock());
    }
    bool render(Device* d){
        return checked(d->SetStreamSource(0,vb,0,sizeof(Vertex))) && checked(d->SetIndices(ib))
            && checked(dip(d,D3DPT_TRIANGLELIST,0,0,count,0,faces));
    }
} bowl,streams;

bool geometry(Device* d){
    std::vector<Vertex> verts;
    std::vector<WORD> indices;
    auto quad=[&](unsigned pitch){
        WORD i=WORD(verts.size()-1);
        indices.insert(indices.end(),{i,WORD(i-1),WORD(i-pitch),WORD(i-pitch),WORD(i-1),WORD(i-pitch-1)});
    };
    // Continue a narrow band of edge colour around the sides. Sampling
    // deeper into the scene here would repeat the score and player cues.
    auto extend=[](float x){
        float t=fabsf(x)-1;
        return t<=0?x:copysignf(1-t*expf(-16*t),x);
    };
    for(int j=-60;j<=60;j++)for(int i=-80;i<=80;i++){
        float x=i/32.f,y=j/24.f;
        float edge=fmaxf(fabsf(x),fabsf(y));
        float fade=std::clamp((edge-1)*2.f,0.f,1.f);
        fade=fade*fade*(3-2*fade);
        float gain=(1-.76f*fade)*fminf(1,(2.5f-edge)*2);
        verts.push_back({sgmath::backdrop(x,y),tint(gain*.86f),.5f+.5f*extend(x),.5f-.5f*extend(y)});
        if(i>-80 && j>-60)quad(161);
    }
    if(!bowl.create(d,verts,indices))return false;
    verts.clear();indices.clear();
    for(UINT j=0;j<rows;j++)for(UINT i=0;i<columns;i++){
        float u=(i+.5f)/columns,v=(j+.5f)/rows,x=u*2-1,y=1-v*2;
        Vec source=sgmath::backdrop(x,y);
        float weight=std::clamp(5.2f-7.6f*(x*x+y*y),0.f,1.f);
        if(weight==0)continue;
        if(verts.size()+4*ticks>65536)return false;
        // A steady thread and its faster curling wake leave the same
        // point of the Neon image. Both use the same one-second history.
        for(bool wake:{false,true})for(UINT k=0;k<ticks;k++){
            float age=float(k)/(ticks-1);
            auto path=sgmath::filament(source,age,wake);
            DWORD gain=DWORD(255*weight*path.light+.5f);
            // Red stores intensity, green the branch, blue the depth
            // weight and alpha the side.
            DWORD data=(gain<<16)|(wake?0xff00u:0)|sgmath::sourceWeight(path.center,source);
            verts.push_back({path.center-path.half,data,u,(k+v)/ticks});
            verts.push_back({path.center+path.half,data|0xff000000u,u,(k+v)/ticks});
            if(k)quad(2);
        }
    }
    return streams.create(d,verts,indices);
}
IDirect3DVertexShader9 *transport=nullptr,*shape=nullptr;
IDirect3DPixelShader9 *reduce=nullptr,*glow=nullptr;
Texture *light[2]{},*image=nullptr;
Surface *slices[2]{},*layer=nullptr;
unsigned current=0;
bool valid=false,split=false;
void finish(){split=false;}

// The final scene is drawn from a square Neon target onto the backbuffer
// before the HUD. Capture that actual draw, including its UVs and blend,
// instead of guessing which intermediate texture holds this level's VLM.
bool scene(Device* d,Kind type,UINT first,UINT n){
    if(!draws || n!=2 || (type!=D3DPT_TRIANGLEFAN && type!=D3DPT_TRIANGLESTRIP &&
                          type!=D3DPT_TRIANGLELIST))return false;
    IDirect3DBaseTexture9* src=nullptr;
    if(FAILED(d->GetTexture(0,&src)) || !src)return false;
    D3DSURFACE_DESC desc{};
    bool copy=src->GetType()==D3DRTYPE_TEXTURE &&
        SUCCEEDED(static_cast<Texture*>(src)->GetLevelDesc(0,&desc)) &&
        desc.Width==feedbackSize && desc.Height==feedbackSize && (desc.Usage&D3DUSAGE_RENDERTARGET);
    release(src);
    if(!copy)return false;
    Surface *dst=nullptr,*back=nullptr;
    if(FAILED(d->GetRenderTarget(0,&dst)))return false;
    bool final=SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back)) && back==dst;
    release(back);
    D3DVIEWPORT9 vp{};
    RECT clip{};
    if(!final || FAILED(d->GetViewport(&vp)) || FAILED(d->GetScissorRect(&clip)) ||
       !checked(setTarget(d,0,layer))){release(dst);return false;}
    bool ok=split || checked(clear(d,0,nullptr,D3DCLEAR_TARGET,0,1,0));
    ok=ok && checked(setView(d,&vp)) && checked(setRect(d,&clip)) && checked(dp(d,type,first,n));
    checked(setTarget(d,0,dst));checked(setView(d,&vp));checked(setRect(d,&clip));
    release(dst);
    split|=ok;
    return ok;
}
void reset(){
    bowl.reset();streams.reset();release(shape);release(transport);release(reduce);release(glow);
    finish();release(image);release(layer);
    for(unsigned i=0;i<2;i++){release(light[i]);release(slices[i]);}
    valid=split=false;
}
bool create(Device* d,const D3DSURFACE_DESC& desc){
    for(unsigned i=0;i<2;i++){
        if(!checked(d->CreateTexture(columns,rows*ticks,1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,
                                      D3DPOOL_DEFAULT,&light[i],nullptr))
           || !checked(light[i]->GetSurfaceLevel(0,&slices[i])))return false;
    }
    return checked(d->CreateTexture(desc.Width,desc.Height,1,D3DUSAGE_RENDERTARGET,desc.Format,
                                    D3DPOOL_DEFAULT,&image,nullptr))
        && checked(image->GetSurfaceLevel(0,&layer))
        && checked(d->CreateVertexShader(reinterpret_cast<const DWORD*>(bowlVS),&shape))
        && checked(d->CreateVertexShader(reinterpret_cast<const DWORD*>(streamVS),&transport))
        && checked(d->CreatePixelShader(reinterpret_cast<const DWORD*>(historyPS),&reduce))
        && checked(d->CreatePixelShader(reinterpret_cast<const DWORD*>(streamPS),&glow))
        && geometry(d);
}
void filter(Device* d,DWORD stage,DWORD mode){
    d->SetSamplerState(stage,D3DSAMP_MINFILTER,mode);
    d->SetSamplerState(stage,D3DSAMP_MAGFILTER,mode);
    d->SetSamplerState(stage,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
    d->SetSamplerState(stage,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
    d->SetSamplerState(stage,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
    d->SetSamplerState(stage,D3DSAMP_SRGBTEXTURE,0);
}
// Advance once per new game image, without reading back the visualizer
// or touching either of its own ping-pong targets.
bool advance(Device* d){
    if(!valid && (!checked(setTarget(d,0,slices[current])) ||
       !checked(clear(d,0,nullptr,D3DCLEAR_TARGET,0,1,0))))return false;
    if(!checked(setTarget(d,0,slices[1-current])))return false;
    d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
    struct Blit {float x,y,z,w,u,v;};
    auto copy=[&](Texture* src,float top,float bottom,float v){
        const Blit vertices[]={{-.5f,top-.5f,0,1,0,0},{columns-.5f,top-.5f,0,1,1,0},
            {-.5f,bottom-.5f,0,1,0,v},{columns-.5f,bottom-.5f,0,1,1,v}};
        return checked(d->SetTexture(0,src)) && checked(up(d,D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Blit)));
    };
    filter(d,0,D3DTEXF_POINT);
    bool ok=valid?copy(light[current],rows,rows*ticks,1.f-1.f/ticks)
                 :checked(clear(d,0,nullptr,D3DCLEAR_TARGET,0,1,0));
    filter(d,0,D3DTEXF_LINEAR);
    filter(d,1,D3DTEXF_POINT);
    ok=ok && checked(d->SetTexture(1,light[current])) &&
       checked(d->SetPixelShader(reduce)) && copy(image,0,rows,1);
    d->SetTexture(1,nullptr);
    d->SetPixelShader(nullptr);
    current=1-current;
    valid=ok;
    d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    return checked(setTarget(d,0,color)) && ok;
}
bool render(Device* d,const Camera& eye){
    // Undo just the game's 4:3 normalization. These meshes are in metres.
    const float metric[]={450/.93f,0,0,0, 0,450/.6975f,0,0, 0,0,0,0, 0,0,450,0};
    float m[16];eye.transform(metric,m);
    d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    filter(d,D3DVERTEXTEXTURESAMPLER0,D3DTEXF_LINEAR);
    bool ok=checked(d->SetTexture(0,image)) &&
        checked(d->SetTexture(D3DVERTEXTEXTURESAMPLER0,light[current])) &&
        checked(d->SetVertexShader(shape)) && checked(d->SetVertexShaderConstantF(0,m,4)) &&
        bowl.render(d);
    filter(d,D3DVERTEXTEXTURESAMPLER0,D3DTEXF_POINT);
    d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    // Screen the light against the game so the brighter parts of the web
    // retain their colour instead of immediately clipping to white.
    d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCCOLOR);
    ok=ok && checked(d->SetPixelShader(glow)) && checked(d->SetVertexShader(transport)) && streams.render(d);
    d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
    d->SetVertexShader(nullptr);
    d->SetPixelShader(nullptr);
    d->SetTexture(D3DVERTEXTEXTURESAMPLER0,nullptr);
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    d->SetFVF(D3DFVF_XYZ|D3DFVF_TEX1);
    d->SetTexture(0,flat);
    return ok;
}
}
