// Some screen-space ribbons keep the prior model's c0..c3 but write
// positions straight through. Their shader must actually read the camera.
// Inspect the D3D9 instruction stream once per shader, never per vertex.
bool readsCamera(IDirect3DVertexShader9* shader){
    UINT length=0;
    if(FAILED(shader->GetFunction(nullptr,&length)) || length<8 || length%4)return false;
    std::vector<DWORD> words(length/4);
    if(FAILED(shader->GetFunction(words.data(),&length)) || D3DSHADER_VERSION_MAJOR(words[0])<2)return false;
    unsigned rows=0;
    for(size_t pos=1;pos<words.size();){
        const DWORD word=words[pos++];
        auto op=word&D3DSI_OPCODE_MASK;
        if(op==D3DSIO_END)break;
        if(op==D3DSIO_COMMENT){pos+=(word&D3DSI_COMMENTSIZE_MASK)>>D3DSI_COMMENTSIZE_SHIFT;continue;}
        unsigned n=(word&D3DSI_INSTLENGTH_MASK)>>D3DSI_INSTLENGTH_SHIFT;
        if(n>words.size()-pos)return false;
        // D3DX under Wine can lower a dot product to separate multiply
        // and add instructions. Track source operands in either form.
        if(op==D3DSIO_M4x4 || op==D3DSIO_DP4 || op==D3DSIO_DP3 || op==D3DSIO_MOV ||
           op==D3DSIO_MUL || op==D3DSIO_MAD || op==D3DSIO_ADD || op==D3DSIO_SUB){
            for(unsigned i=1;i<n;i++){
                DWORD src=words[pos+i];
                DWORD type=((src&D3DSP_REGTYPE_MASK)>>D3DSP_REGTYPE_SHIFT)
                          |((src&D3DSP_REGTYPE_MASK2)>>D3DSP_REGTYPE_SHIFT2);
                DWORD index=src&D3DSP_REGNUM_MASK;
                if(type!=D3DSPR_CONST || index>=4)continue;
                if(op==D3DSIO_M4x4 && i==2 && index==0)return true;
                rows|=1u<<index;
            }
        }
        pos+=n;
    }
    return rows==15;
}
struct ShaderInfo { IDirect3DVertexShader9* shader; bool camera; };
std::vector<ShaderInfo> shaders;
void clearShaders(){
    for(auto& item:shaders)release(item.shader);
    shaders.clear();
}
bool perspective(Device* d){
    IDirect3DVertexShader9* shader=nullptr;
    if(FAILED(d->GetVertexShader(&shader)) || !shader)return false;
    for(auto item:shaders)if(item.shader==shader){release(shader);return item.camera;}
    if(shaders.size()>=64)clearShaders();
    bool camera=readsCamera(shader);
    shaders.push_back({shader,camera});
    return camera;
}
