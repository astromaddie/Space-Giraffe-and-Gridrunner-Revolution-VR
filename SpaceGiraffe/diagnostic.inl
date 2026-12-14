// Optional local D3D9 draw inventory. No additional simulation or Present.
// Read back only a few frames and never keep a COM reference across draws.
namespace probe {
using Device=IDirect3DDevice9;
using Kind=D3DPRIMITIVETYPE;
using DP=HRESULT(STDMETHODCALLTYPE*)(Device*,Kind,UINT,UINT);
using DIP=HRESULT(STDMETHODCALLTYPE*)(Device*,Kind,INT,UINT,UINT,UINT,UINT);
using UP=HRESULT(STDMETHODCALLTYPE*)(Device*,Kind,UINT,const void*,UINT);
using IUP=HRESULT(STDMETHODCALLTYPE*)(Device*,Kind,UINT,UINT,UINT,const void*,D3DFORMAT,const void*,UINT);
DP dp;
DIP dip;
UP up;
IUP iup;
unsigned frame=0,draws=0;
FILE* trace=nullptr;
bool sample(){
  return frame==120 || frame==360 || frame==720 || frame==1080 || frame==1680 ||
         frame==2400 || frame==3600 || frame==4800 || frame==6000;
}
template<class T> void drop(T* p){if(p)p->Release();}
void record(Device* d,const char* call,Kind type,UINT n,const void* data=nullptr,UINT stride=0){
  ++draws;
  if(!sample() || draws>16000)return;
  if(!trace){
    trace=_wfopen((ExeDir()+L"pass.csv").c_str(),L"w");
    if(!trace)return;
    fprintf(trace,"frame,draw,call,type,n,rt,width,height,vw,vh,vs,ps,texture,fvf,stride,pos,depth,write,blend,src,dst,m11,m22,m33,m34,m43,m44,v0,v1,v2,v3,x,y,z,w\n");
  }
  IDirect3DSurface9* rt=nullptr;
  D3DSURFACE_DESC desc{};
  if(SUCCEEDED(d->GetRenderTarget(0,&rt)) && rt)rt->GetDesc(&desc);
  IDirect3DVertexShader9* vs=nullptr;
  IDirect3DPixelShader9* ps=nullptr;
  IDirect3DBaseTexture9* tex=nullptr;
  d->GetVertexShader(&vs);d->GetPixelShader(&ps);d->GetTexture(0,&tex);
  DWORD fvf=0;
  d->GetFVF(&fvf);
  D3DVIEWPORT9 vp{};
  d->GetViewport(&vp);
  IDirect3DVertexDeclaration9* decl=nullptr;
  D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH+1]{};
  UINT count=MAXD3DDECLLENGTH+1;
  unsigned pos=255,offset=0;
  if(SUCCEEDED(d->GetVertexDeclaration(&decl)) && decl && SUCCEEDED(decl->GetDeclaration(el,&count))){
    for(unsigned i=0;i<count && el[i].Stream!=0xff;i++)
      if(el[i].Usage==D3DDECLUSAGE_POSITION || el[i].Usage==D3DDECLUSAGE_POSITIONT){
        pos=el[i].Type+(el[i].Usage==D3DDECLUSAGE_POSITIONT?100:0);
        offset=el[i].Offset;
        break;
      }
  }
  IDirect3DVertexBuffer9* vb=nullptr;
  UINT base=0;
  if(!data)d->GetStreamSource(0,&vb,&base,&stride);
  auto state=[&](D3DRENDERSTATETYPE key){DWORD v=0;d->GetRenderState(key,&v);return v;};
  D3DMATRIX m{};
  d->GetTransform(D3DTS_PROJECTION,&m);
  float c[16]{},p[4]{};
  if(vs && draws<=16000 && SUCCEEDED(d->GetVertexShaderConstantF(0,c,4))){
    static FILE* matrices=_wfopen((ExeDir()+L"matrices.csv").c_str(),L"w");
    if(matrices){
      fprintf(matrices,"%u,%u",frame,draws);
      for(float f:c)fprintf(matrices,",%.7g",f);
      fprintf(matrices,"\n");
      if(draws==1)fflush(matrices);
    }
  }
  if(data && n && offset<=stride && (pos==2 || pos==3 || pos==103)){
    unsigned bytes=pos==2?12:16;
    if(stride-offset>=bytes)std::memcpy(p,static_cast<const BYTE*>(data)+offset,bytes);
  }
  fprintf(trace,"%u,%u,%s,%d,%u,%p,%u,%u,%u,%u,%p,%p,%p,%lx,%u,%u,%lu,%lu,%lu,%lu,%lu,"
    "%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g\n",
    frame,draws,call,int(type),n,rt,desc.Width,desc.Height,vp.Width,vp.Height,vs,ps,tex,fvf,stride,pos,
    state(D3DRS_ZENABLE),state(D3DRS_ZWRITEENABLE),state(D3DRS_ALPHABLENDENABLE),state(D3DRS_SRCBLEND),state(D3DRS_DESTBLEND),
    m._11,m._22,m._33,m._34,m._43,m._44,c[0],c[1],c[2],c[3],p[0],p[1],p[2],p[3]);
  drop(vb);drop(decl);drop(tex);drop(ps);drop(vs);drop(rt);
}
void screenshot(Device*,IDirect3DSurface9*,const wchar_t*);
#include "stereo.inl"
HRESULT STDMETHODCALLTYPE draw(Device*d,Kind t,UINT i,UINT n){
  record(d,"dp",t,n);stereo::replay(d,t,i,n);return dp(d,t,i,n);
}
HRESULT STDMETHODCALLTYPE indexed(Device*d,Kind t,INT base,UINT i,UINT v,UINT start,UINT n){
  record(d,"dip",t,n);return dip(d,t,base,i,v,start,n);
}
HRESULT STDMETHODCALLTYPE user(Device*d,Kind t,UINT n,const void* p,UINT stride){
  record(d,"up",t,n,p,stride);return up(d,t,n,p,stride);
}
HRESULT STDMETHODCALLTYPE indexedUser(Device*d,Kind t,UINT i,UINT v,UINT n,const void* idx,D3DFORMAT f,const void* p,UINT stride){
  record(d,"iup",t,n,p,stride);return iup(d,t,i,v,n,idx,f,p,stride);
}
void screenshot(Device* d,IDirect3DSurface9* src,const wchar_t* tag){
  D3DSURFACE_DESC desc{};
  if(!src || FAILED(src->GetDesc(&desc)) || (desc.Format!=D3DFMT_X8R8G8B8 && desc.Format!=D3DFMT_A8R8G8B8))return;
  IDirect3DSurface9* copy=nullptr;
  if(FAILED(d->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)))return;
  D3DLOCKED_RECT lock{};
  if(SUCCEEDED(d->GetRenderTargetData(src,copy)) && SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY))){
    auto path=ExeDir()+tag+std::to_wstring(frame)+L".ppm";
    if(FILE* f=_wfopen(path.c_str(),L"wb")){
      fprintf(f,"P6\n%u %u\n255\n",desc.Width,desc.Height);
      for(unsigned y=0;y<desc.Height;y++){
        const BYTE* row=static_cast<BYTE*>(lock.pBits)+lock.Pitch*y;
        for(unsigned x=0;x<desc.Width;x++){
          fputc(row[4*x+2],f);fputc(row[4*x+1],f);fputc(row[4*x],f);
        }
      }
      fclose(f);
    }
    copy->UnlockRect();
  }
  drop(copy);
}
void present(Device* d){
  if(sample()){
    stereo::finish(d);
    IDirect3DSurface9* back=nullptr;
    d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back);
    Log("sample %u draws %u back %p\n",frame,draws,back);
    screenshot(d,back,L"stock-");
    drop(back);
    if(trace)fflush(trace);
    std::fflush(nullptr);
  }
  draws=0;
  ++frame;
#ifdef SG_MENU_TEST
  // The attract-mode probe feeds Return to this game's own message
  // handler, just as the language selector calls the original dialog proc.
  // No system input, other processes, or edits to the game executable.
  if(frame>=180 && frame<=914 && (frame%144==36 || frame%144==50)){
    auto proc=reinterpret_cast<WNDPROC>(GetWindowLongPtrA(g_window,GWLP_WNDPROC));
    DWORD pid=0;
    GetWindowThreadProcessId(g_window,&pid);
    if(proc && pid==GetCurrentProcessId()){
      if(frame%144==36)CallWindowProcA(proc,g_window,WM_KEYDOWN,VK_RETURN,0x001c0001);
      else CallWindowProcA(proc,g_window,WM_KEYUP,VK_RETURN,0xc01c0001);
    }
  }
#endif
}
void install(Device* device){
  PatchVtbl(device,81,reinterpret_cast<void*>(&draw),reinterpret_cast<void**>(&dp));
  PatchVtbl(device,82,reinterpret_cast<void*>(&indexed),reinterpret_cast<void**>(&dip));
  PatchVtbl(device,83,reinterpret_cast<void*>(&user),reinterpret_cast<void**>(&up));
  PatchVtbl(device,84,reinterpret_cast<void*>(&indexedUser),reinterpret_cast<void**>(&iup));
}
}
