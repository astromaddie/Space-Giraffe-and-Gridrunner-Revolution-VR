// Probe the shared 3D camera, before the feedback and final HUD composites.
// Hold the original vertex buffers only for the duration of the incoming draw.
namespace stereo {
IDirect3DSurface9* eye[4]{};
IDirect3DSurface9* z[4]{};
IDirect3DSurface9* source=nullptr;
unsigned replayed=0,failed=0;
void reset(){
  for(int i=0;i<4;i++){
    drop(eye[i]);eye[i]=nullptr;
    drop(z[i]);z[i]=nullptr;
  }
  drop(source);source=nullptr;
  replayed=failed=0;
}
bool begin(Device* d,IDirect3DSurface9* target,const D3DSURFACE_DESC& desc){
  source=target;source->AddRef();
  for(int i=0;i<4;i++){
    if(FAILED(d->CreateRenderTarget(desc.Width,desc.Height,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&eye[i],nullptr)) ||
       FAILED(d->CreateDepthStencilSurface(desc.Width,desc.Height,D3DFMT_D16,D3DMULTISAMPLE_NONE,0,TRUE,&z[i],nullptr))){
      reset();return false;
    }
  }
  return true;
}
void replay(Device* d,Kind kind,UINT first,UINT n){
  if(!sample() || frame<1080 || !n)return;
  float m[16]{};
  if(FAILED(d->GetVertexShaderConstantF(0,m,4)))return;
  // In this build c0..c3 are dot-product rows. The level camera uses
  // near=100, far=10000. Identify it by the relation of clip Z to W,
  // including scaled/rotated models. The orthographic quads fail this test.
  float error=m[11]-(m[15]-100.f)*100.f/99.f;
  if(error<-.02f || error>.02f)return;
  for(int i=0;i<3;i++){
    float delta=m[8+i]-m[12+i]*100.f/99.f;
    if(delta<-.001f || delta>.001f)return;
  }
  IDirect3DSurface9 *target=nullptr,*depth=nullptr;
  D3DVIEWPORT9 view{};
  D3DSURFACE_DESC desc{};
  RECT rect{};
  if(FAILED(d->GetRenderTarget(0,&target)))return;
  if(FAILED(target->GetDesc(&desc)) || desc.Width!=512 || desc.Height!=512 ||
     (source && source!=target) || FAILED(d->GetViewport(&view)) || FAILED(d->GetScissorRect(&rect)) ||
     (!source && !begin(d,target,desc))){
    drop(target);return;
  }
  d->GetDepthStencilSurface(&depth);
  const float offset[]={-16.f,16.f,0.f,60.f};
  for(int i=0;i<4;i++){
    // Parallel cameras with an off-axis shift at W = 900. Translation
    // contributes a constant clip X term, so disparity varies as 1/W.
    float row[4];
    float shift=offset[i]*1.5625f;
    for(int k=0;k<4;k++)row[k]=m[k]+shift*m[12+k]/900.f;
    row[3]-=shift;
    if(FAILED(d->SetRenderTarget(0,eye[i])) || FAILED(d->SetDepthStencilSurface(z[i])) ||
       FAILED(d->SetViewport(&view)) || FAILED(d->SetScissorRect(&rect)) ||
       (!replayed && FAILED(d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1.f,0))) ||
       FAILED(d->SetVertexShaderConstantF(0,row,1)) || FAILED(dp(d,kind,first,n)))failed++;
  }
  if(FAILED(d->SetVertexShaderConstantF(0,m,1)))failed++;
  if(FAILED(d->SetRenderTarget(0,target)))failed++;
  if(FAILED(d->SetDepthStencilSurface(depth)))failed++;
  if(FAILED(d->SetViewport(&view)))failed++;
  if(FAILED(d->SetScissorRect(&rect)))failed++;
  ++replayed;
  drop(depth);drop(target);
}
void finish(Device* d){
  if(!source)return;
  Log("stereo %u source %p draws %u failures %u\n",frame,source,replayed,failed);
  const wchar_t* labels[]={L"left-",L"right-",L"centre-",L"lean-"};
  if(!failed)for(int i=0;i<4;i++)screenshot(d,eye[i],labels[i]);
  reset();
}
}
