void capture(Device* d){
    Surface* tmp=nullptr;
    if(!checked(d->CreateOffscreenPlainSurface(2*size,size,format,D3DPOOL_SYSTEMMEM,&tmp,nullptr)))return;
    D3DLOCKED_RECT lock{};
    if(checked(d->GetRenderTargetData(color,tmp)) && checked(tmp->LockRect(&lock,nullptr,D3DLOCK_READONLY))){
        FILE* f=_wfopen((ExeDir()+L"pair-"+std::to_wstring(frames)+L".ppm").c_str(),L"wb");
        if(f){
            std::vector<BYTE> rgb(size*6);
            fprintf(f,"P6\n%u %u\n255\n",size*2,size);
            int red=format==D3DFMT_A8R8G8B8?2:0;
            for(unsigned y=0;y<size;y++){
                auto src=static_cast<const BYTE*>(lock.pBits)+lock.Pitch*y;
                for(unsigned x=0;x<size*2;x++){
                    rgb[3*x]=src[4*x+red];rgb[3*x+1]=src[4*x+1];rgb[3*x+2]=src[4*x+2-red];
                }
                fwrite(rgb.data(),1,rgb.size(),f);
            }
            fclose(f);
        }
        tmp->UnlockRect();
    }
    release(tmp);
}
