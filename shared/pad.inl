// The controller exists only in this game's DirectInput device list.
// Preserve a real gamepad when available. Otherwise expose a standard
// joystick with two sticks, ten buttons and a neutral hat.
namespace pad {
struct State {
    float axis[4]{};
    bool button[10]{};
};
State live;
bool center=false;
const GUID id={0x35f07e5a,0x3c70,0x43f1,{0xa8,0xde,0x75,0x72,0x3f,0x90,0x06,0x52}};
LONG low=0,high=65535;
LONG scale(float v){
#ifdef SG_VR
    // Space Giraffe sets a signed -1000..1000 range. Round the offset
    // before adding the minimum so both ends reach full deflection.
    return low+LONG((double(high)-low)*(.5+.5*v)+.5);
#else
    return LONG(double(low)+(double(high)-low)*(.5+.5*v)+.5);
#endif
}
void write(DIJOYSTATE& j,bool merge){
    LONG* axes[]={&j.lX,&j.lY,&j.lRx,&j.lRy};
    if(!merge){
        j={};j.lZ=j.lRz=j.rglSlider[0]=j.rglSlider[1]=scale(0);
        for(auto& p:j.rgdwPOV)p=0xffffffffu;
    }
    for(int i=0;i<4;i++)if(!merge || live.axis[i]!=0)*axes[i]=scale(live.axis[i]);
    for(int i=0;i<10;i++)if(live.button[i])j.rgbButtons[i]=0x80;
#ifdef SG_VR
    vr::steer(j);
#endif
}
void range(REFGUID prop,const DIPROPHEADER* h){
    if(uintptr_t(&prop)==4 && h && h->dwSize==sizeof(DIPROPRANGE)){
        auto* r=reinterpret_cast<const DIPROPRANGE*>(h);
        low=r->lMin;high=r->lMax;
    }
}
DIDEVICEINSTANCEA info(){
    DIDEVICEINSTANCEA a{};
    a.dwSize=sizeof(a);a.guidInstance=a.guidProduct=id;
    a.dwDevType=DI8DEVTYPE_GAMEPAD|(DI8DEVTYPEGAMEPAD_STANDARD<<8);
    strcpy(a.tszInstanceName,"Space Giraffe VR Gamepad");
    strcpy(a.tszProductName,a.tszInstanceName);
    a.wUsagePage=1;a.wUsage=5;
    return a;
}
class Controller final:public IDirectInputDevice8A {
    LONG refs=1;
    bool acquired=false;
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** p)override{
        if(!p)return E_POINTER;
        *p=nullptr;
        if(iid!=IID_IUnknown && iid!=IID_IDirectInputDevice8A)return E_NOINTERFACE;
        *p=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return InterlockedIncrement(&refs);}
    ULONG STDMETHODCALLTYPE Release()override{
        LONG n=InterlockedDecrement(&refs);if(!n)delete this;return n;
    }
    HRESULT STDMETHODCALLTYPE GetCapabilities(DIDEVCAPS* c)override{
        if(!c || c->dwSize!=sizeof(*c))return DIERR_INVALIDPARAM;
        *c={sizeof(*c),DIDC_ATTACHED,info().dwDevType,4,10,1};return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA cb,void* user,DWORD flags)override{
        const GUID* axis[]={&GUID_XAxis,&GUID_YAxis,&GUID_RxAxis,&GUID_RyAxis};
        const DWORD offsets[]={DIJOFS_X,DIJOFS_Y,DIJOFS_RX,DIJOFS_RY};
        for(unsigned i=0;i<15;i++){
            DWORD type=i<4?DIDFT_ABSAXIS:i==4?DIDFT_POV:DIDFT_PSHBUTTON;
            if(flags && !(type&flags))continue;
            DIDEVICEOBJECTINSTANCEA o{sizeof(o)};
            o.guidType=i<4?*axis[i]:i==4?GUID_POV:GUID_Button;
            o.dwOfs=i<4?offsets[i]:i==4?DIJOFS_POV(0):DIJOFS_BUTTON(i-5);
            o.dwType=type|DIDFT_MAKEINSTANCE(i<4?i:i==4?0:i-5);
            sprintf(o.tszName,"Gamepad %u",i);
            if(cb(&o,user)==DIENUM_STOP)break;
        }
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID p,DIPROPHEADER* h)override{
        if(!h || h->dwSize!=sizeof(DIPROPRANGE) || uintptr_t(&p)!=4)return DIERR_UNSUPPORTED;
        auto* r=reinterpret_cast<DIPROPRANGE*>(h);r->lMin=low;r->lMax=high;return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE SetProperty(REFGUID p,const DIPROPHEADER* h)override{range(p,h);return DI_OK;}
    HRESULT STDMETHODCALLTYPE Acquire()override{acquired=true;return DI_OK;}
    HRESULT STDMETHODCALLTYPE Unacquire()override{acquired=false;return DI_OK;}
    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD n,void* data)override{
        if(!acquired)return DIERR_NOTACQUIRED;
        if(!data || (n!=sizeof(DIJOYSTATE) && n!=sizeof(DIJOYSTATE2)))return DIERR_INVALIDPARAM;
        memset(data,0,n);write(*static_cast<DIJOYSTATE*>(data),false);
        static unsigned calls=0;
        if(!calls++)Log("VR pad polled, %lu bytes range %ld..%ld\n",n,low,high);
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD,LPDIDEVICEOBJECTDATA,DWORD* n,DWORD)override{
        if(n)*n=0;return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT f)override{
        Log("VR pad format %lu\n",f->dwDataSize);
        return f->dwDataSize==sizeof(DIJOYSTATE) || f->dwDataSize==sizeof(DIJOYSTATE2)?DI_OK:DIERR_INVALIDPARAM;
    }
    HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE)override{return DI_OK;}
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND,DWORD)override{return DI_OK;}
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(DIDEVICEINSTANCEA* p)override{
        if(!p || p->dwSize!=sizeof(*p))return DIERR_INVALIDPARAM;
        *p=info();return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Poll()override{return acquired?DI_OK:DIERR_NOTACQUIRED;}
#define UNUSED_DI(method,args) HRESULT STDMETHODCALLTYPE method args override{return DIERR_UNSUPPORTED;}
    UNUSED_DI(GetObjectInfo,(LPDIDEVICEOBJECTINSTANCEA,DWORD,DWORD))
    UNUSED_DI(RunControlPanel,(HWND,DWORD))
    UNUSED_DI(Initialize,(HINSTANCE,DWORD,REFGUID))
    UNUSED_DI(CreateEffect,(REFGUID,LPCDIEFFECT,LPDIRECTINPUTEFFECT*,LPUNKNOWN))
    UNUSED_DI(EnumEffects,(LPDIENUMEFFECTSCALLBACKA,LPVOID,DWORD))
    UNUSED_DI(GetEffectInfo,(LPDIEFFECTINFOA,REFGUID))
    UNUSED_DI(GetForceFeedbackState,(LPDWORD))
    UNUSED_DI(SendForceFeedbackCommand,(DWORD))
    UNUSED_DI(EnumCreatedEffectObjects,(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK,LPVOID,DWORD))
    UNUSED_DI(Escape,(LPDIEFFESCAPE))
    UNUSED_DI(SendDeviceData,(DWORD,LPCDIDEVICEOBJECTDATA,LPDWORD,DWORD))
    UNUSED_DI(EnumEffectsInFile,(LPCSTR,LPDIENUMEFFECTSINFILECALLBACK,LPVOID,DWORD))
    UNUSED_DI(WriteEffectToFile,(LPCSTR,DWORD,LPDIFILEEFFECT,DWORD))
    UNUSED_DI(BuildActionMap,(LPDIACTIONFORMATA,LPCSTR,DWORD))
    UNUSED_DI(SetActionMap,(LPDIACTIONFORMATA,LPCSTR,DWORD))
    UNUSED_DI(GetImageInfo,(LPDIDEVICEIMAGEINFOHEADERA))
#undef UNUSED_DI
};
using EnumFn=HRESULT(STDMETHODCALLTYPE*)(void*,DWORD,LPDIENUMDEVICESCALLBACKA,void*,DWORD);
EnumFn enumerate;
struct Visitor {
    LPDIENUMDEVICESCALLBACKA callback;void* user;bool found;
    static BOOL CALLBACK visit(LPCDIDEVICEINSTANCEA p,void* context){
        auto* v=static_cast<Visitor*>(context);
        v->found=true;return v->callback(p,v->user);
    }
};
HRESULT STDMETHODCALLTYPE list(void* di,DWORD type,LPDIENUMDEVICESCALLBACKA cb,void* user,DWORD flags){
    Log("controller enumeration type %lu flags %lx\n",type,flags);
    if(!cb || (type!=DI8DEVCLASS_GAMECTRL && type!=DI8DEVTYPE_GAMEPAD))
        return enumerate(di,type,cb,user,flags);
    Visitor v{cb,user,false};
    auto hr=enumerate(di,type,&Visitor::visit,&v,flags);
    if(SUCCEEDED(hr) && !v.found && !(flags&DIEDFL_FORCEFEEDBACK)){
        auto a=info();cb(&a,user);
    }
    return hr;
}
}
