// Windows DXVK test. Exercise the live queue and copy both halves into
// independent DXVK textures, then compare their bytes with the source.
Texture *testTexture[2]{};
Surface *testEye[2]{};
VkImage images[2]{};
VkImageLayout layouts[2]{};
bool initialize(){
    if(!gpu.init())return false;
    for(int i=0;i<2;i++){
        InteropTexture* interop=nullptr;
        if(!checked(game->CreateTexture(size,size,1,D3DUSAGE_RENDERTARGET,format,D3DPOOL_DEFAULT,&testTexture[i],nullptr))
           || !checked(testTexture[i]->GetSurfaceLevel(0,&testEye[i]))
           || !checked(testTexture[i]->QueryInterface(IID_PPV_ARGS(&interop))))return false;
        bool success=checked(interop->GetVulkanImageInfo(&images[i],&layouts[i],nullptr));
        release(interop);if(!success)return false;
    }
    return true;
}
bool start(){
    for(int i=0;i<2;i++)eyes[i]={{i?.032f:-.032f,0,0},{1,0,0},{0,1,0},{0,0,-1},-1,1,-1,1};
    return true;
}
void submit(){
    if(!gpu.copy(images,layouts)){errors++;return;}
    if(frames!=360 && frames!=1680)return;
    Surface* scratch[3]{};
    D3DLOCKED_RECT locks[3]{};
    bool ok=true;
    for(int i=0;i<3;i++){
        if(!checked(game->CreateOffscreenPlainSurface(i?size:size*2,size,format,D3DPOOL_SYSTEMMEM,&scratch[i],nullptr))
          || !checked(game->GetRenderTargetData(i?testEye[i-1]:color,scratch[i]))
          || !checked(scratch[i]->LockRect(&locks[i],nullptr,D3DLOCK_READONLY))){ok=false;break;}
    }
    if(ok)for(unsigned i=0;i<2;i++)for(unsigned y=0;y<size;y++){
        auto row=[&](unsigned n){return static_cast<const BYTE*>(locks[n].pBits)+locks[n].Pitch*y;};
        if(std::memcmp(row(0)+i*size*4,row(i+1),size*4)){ok=false;break;}
    }
    for(unsigned i=0;i<3;i++){
        if(locks[i].pBits)scratch[i]->UnlockRect();
        release(scratch[i]);
    }
    Log("DXVK both eyes %u byte comparison %s\n",frames,ok?"PASS":"FAIL");
    if(!ok)errors++;
}
void stop(){
    gpu.shutdown();
    for(int i=0;i<2;i++){release(testEye[i]);release(testTexture[i]);}
}
