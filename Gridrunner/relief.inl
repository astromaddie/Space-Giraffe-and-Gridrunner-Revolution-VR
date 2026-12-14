#include "fieldPS.h"
#include "shellVS.h"
#include "shellPS.h"

// Keep this history separate from the game's feedback targets. Only the
// display mesh uses it, once for each of the two already located eyes.
struct Relief {
    static constexpr unsigned w=112,h=64;
    IDirect3DVertexShader9* shell=nullptr;
    IDirect3DPixelShader9 *filter=nullptr,*paint=nullptr;
    Texture* image[2]{};
    Surface* field[2]{};
    unsigned current=0;
    bool valid=false;
    void clear(){
        for(auto& f:field)release(f);
        for(auto& t:image)release(t);
        release(shell);release(filter);release(paint);
        valid=false;
    }
    bool create(Device* d){
        for(int i=0;i<2;i++){
            if(!checked(d->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,
                                         D3DPOOL_DEFAULT,&image[i],nullptr)) ||
               !checked(image[i]->GetSurfaceLevel(0,&field[i])))return false;
        }
        return checked(d->CreateVertexShader(reinterpret_cast<const DWORD*>(shellVS),&shell)) &&
               checked(d->CreatePixelShader(reinterpret_cast<const DWORD*>(shellPS),&paint)) &&
               checked(d->CreatePixelShader(reinterpret_cast<const DWORD*>(fieldPS),&filter));
    }
    void sampling(Device* d,DWORD i){
        g_set_sampler(d,i,D3DSAMP_ADDRESSU,D3DTADDRESS_MIRROR);
        g_set_sampler(d,i,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
        g_set_sampler(d,i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
        g_set_sampler(d,i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
        g_set_sampler(d,i,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
        g_set_sampler(d,i,D3DSAMP_SRGBTEXTURE,0);
    }
    bool update(Device* d){
        struct Tap {float x,y,z,w,u,v;};
        const Tap taps[]={{-.5f,-.5f,0,1,0,0},{w-.5f,-.5f,0,1,1,0},
                          {-.5f,h-.5f,0,1,0,1},{w-.5f,h-.5f,0,1,1,1}};
        if(!valid){
            if(!checked(g_set_rt(d,0,field[current])) ||
               !checked(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0)))return false;
            valid=true;
        }
        if(!checked(g_set_rt(d,0,field[1-current])))return false;
        sampling(d,1);
        sampling(d,D3DVERTEXTEXTURESAMPLER0);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
        d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
        g_set_texture(d,0,sky);g_set_texture(d,1,image[current]);
        d->SetPixelShader(filter);
        bool ok=checked(g_draw_up(d,D3DPT_TRIANGLESTRIP,2,taps,sizeof(Tap)));
        d->SetPixelShader(nullptr);
        g_set_texture(d,1,nullptr);
        d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
        current=1-current;
        return checked(g_set_rt(d,0,color)) && ok;
    }
    void begin(Device* d,const D3DMATRIX& proj,float amount){
        const float gain[]={amount,0,0,0};
        checked(g_set_texture(d,D3DVERTEXTEXTURESAMPLER0,image[current]));
        d->SetVertexShader(shell);d->SetPixelShader(paint);
        d->SetVertexShaderConstantF(0,&proj.m[0][0],4);
        d->SetVertexShaderConstantF(4,gain,1);
    }
    void end(Device* d){
        d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
        g_set_texture(d,D3DVERTEXTEXTURESAMPLER0,nullptr);
    }
} relief;
