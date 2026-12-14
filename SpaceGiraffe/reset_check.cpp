#include <initializer_list>
#include <windows.h>
#include <d3d9.h>
#include <cstdio>

// Run alongside a diagnostic DLL and sg_helper.txt with borderless = 0.
// An independent device tests the reset hook without disrupting a live game.
int main(){
    HWND window=CreateWindowW(L"STATIC",L"Reset check",WS_OVERLAPPEDWINDOW,
        0,0,640,480,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
    if(!window)return 1;
    auto* d3d=Direct3DCreate9(D3D_SDK_VERSION);
    if(!d3d)return 2;
    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed=TRUE;
    pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth=640;
    pp.BackBufferHeight=480;
    pp.hDeviceWindow=window;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9* device=nullptr;
    if(FAILED(d3d->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&device)))return 3;
    for(UINT w:{800u,640u}){
        pp.BackBufferWidth=w;
        pp.BackBufferHeight=w*3/4;
        if(FAILED(device->Reset(&pp)))return 4;
        D3DVIEWPORT9 viewport{};
        if(FAILED(device->GetViewport(&viewport)) || viewport.Width!=w)return 5;
        if(FAILED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0)) ||
           FAILED(device->Present(nullptr,nullptr,nullptr,nullptr)))return 6;
        std::printf("Reset and present %u x %u\n",viewport.Width,viewport.Height);
    }
    device->Release();
    d3d->Release();
    DestroyWindow(window);
}
