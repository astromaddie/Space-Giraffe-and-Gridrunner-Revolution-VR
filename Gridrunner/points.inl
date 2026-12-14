#include "points_vs.h"
#include "points_ps.h"

// The game's live vertex buffer supplies both eyes in one indexed draw.
// The extra stream assigns stable depth variation by slot within a burst.
struct PointSprites {
    static constexpr unsigned slots=4096;
    IDirect3DVertexBuffer9 *corners=nullptr,*directions=nullptr;
    IDirect3DIndexBuffer9* indices=nullptr;
    IDirect3DVertexDeclaration9* layout=nullptr;
    IDirect3DVertexShader9* vertex=nullptr;
    IDirect3DPixelShader9* pixel=nullptr;
    unsigned draws=0;
    grfx::Fan fan;
    // Single points all use the game's additive spot texture. Collect the
    // original uploads until we can identify complete pixel-art sprites.
    // Preserve the old direct path for another texture or projection.
    static constexpr UINT capacity=8192;
    grfx::Dot dots[capacity];
    UINT used=0;
    float dotRows[16]{};
    IDirect3DBaseTexture9* spot=nullptr;
    IDirect3DVertexBuffer9* singles=nullptr;
    void discard(){
        used=0;release(spot);
    }
    bool prepare(Device* d,float* params){
        if(FAILED(d->GetVertexShaderConstantF(0,params,5)) ||
           (used && memcmp(params,dotRows,sizeof dotRows)!=0))return false;
        IDirect3DBaseTexture9* tex=nullptr;
        if(FAILED(d->GetTexture(0,&tex)) || !tex)return false;
        if(!used){
            spot=tex;
            memcpy(dotRows,params,sizeof dotRows);
        }else{
            bool same=tex==spot;
            release(tex);
            if(!same)return false;
        }
        return true;
    }
    bool append(Device* d,grjoy::Point p,float sweep){
        float params[20];
        if(used==capacity || p.z!=200 || !prepare(d,params))return false;
        dots[used++]={p.x,p.y,p.z,{},p.colour,params[16],-sweep,1,1};
        return true;
    }
    // Called inside composite's saved state, before the panorama.
    bool flush(Device* d){
        if(!used)return true;
        if(!singles && !checked(d->CreateVertexBuffer(sizeof dots,D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC,
                                                      0,D3DPOOL_DEFAULT,&singles,nullptr)))return false;
        used=grfx::shape(dots,used,capacity);
        void* ptr=nullptr;
        if(!checked(singles->Lock(0,used*sizeof(grfx::Dot),&ptr,D3DLOCK_DISCARD)))return false;
        memcpy(ptr,dots,used*sizeof(grfx::Dot));
        if(!checked(singles->Unlock()))return false;
        D3DVIEWPORT9 full{0,0,2*size,size,0,1};
        bool ok=checked(d->SetViewport(&full));
        if(!draws)ok=checked(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0)) && ok;
        const float inv[]={1.f/800,1.f/600,0,0};
        const float board[]={grjoy::halfWidth,grjoy::halfHeight,grjoy::depth,-1};
        d->SetVertexShaderConstantF(0,dotRows,4);
        d->SetVertexShaderConstantF(5,inv,1);
        for(int i=0;i<2;i++){
            auto view=projection(eyes[i]);
            d->SetVertexShaderConstantF(6+i*4,&view.m[0][0],4);
        }
        d->SetVertexShaderConstantF(14,board,1);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
        d->SetRenderState(D3DRS_POINTSPRITEENABLE,FALSE);
        g_set_texture(d,0,spot);
        d->SetVertexDeclaration(layout);d->SetVertexShader(vertex);d->SetPixelShader(pixel);
        d->SetIndices(indices);
        ok=ok && checked(d->SetStreamSource(0,corners,0,12)) &&
           checked(d->SetStreamSource(1,singles,0,sizeof(grfx::Dot))) &&
           checked(d->SetStreamSource(2,singles,24,sizeof(grfx::Dot))) &&
           checked(d->SetStreamSourceFreq(0,D3DSTREAMSOURCE_INDEXEDDATA|used)) &&
           checked(d->SetStreamSourceFreq(1,D3DSTREAMSOURCE_INSTANCEDATA|1)) &&
           checked(d->SetStreamSourceFreq(2,D3DSTREAMSOURCE_INSTANCEDATA|1)) &&
           checked(g_draw_idx(d,D3DPT_TRIANGLELIST,0,0,8,0,4));
        for(unsigned j=0;j<3;j++){
            d->SetStreamSourceFreq(j,1);
            d->SetStreamSource(j,nullptr,0,0);
        }
        d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);
        d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
#ifdef VR_CHECK
        if(frames%120==0)Log("Pixel sprites %u points %u\n",frames,used);
#endif
        if(ok)++draws;
        return ok;
    }
    // The expanding flash and the paired fly-in sprites are additive
    // triangles. Project them before the original 4:3 surface can clip
    // them, preserving the game's shader, texture and blend.
    bool effect(Device* d,UINT first){
        if(!active || !onScreen || d!=game || !Upload::quadReady)return false;
        const auto& q=Upload::quad;
        float width=q[0]-q[22];
        auto notice=grfx::notice(q);
        bool sprite=q[1]==q[23] && q[2]==q[24] && q[7]==0;
        bool flash=sprite && width>48 && q[2]==200 && q[8]>.98f && q[8]<.99f;
        bool flight=sprite && std::abs(width-40)<.01f && q[8]==1 && q[2]>=0;
        if(!flash && !flight && !notice.matched)return false;
        IDirect3DVertexBuffer9* vb=nullptr;
        UINT offset=0,stride=0;
        if(FAILED(d->GetStreamSource(0,&vb,&offset,&stride)))return false;
        bool match=vb && vb==Upload::quads && stride==44 && offset+first*stride==Upload::quadOffset;
        release(vb);
        if(!match)return false;
        IDirect3DBaseTexture9* tex=nullptr;
        if(FAILED(d->GetTexture(0,&tex)) || !tex)return false;
        D3DSURFACE_DESC desc{};
        if(tex->GetType()==D3DRTYPE_TEXTURE)static_cast<Texture*>(tex)->GetLevelDesc(0,&desc);
        release(tex);
        if(desc.Width!=desc.Height)return false;
        if(notice.matched ? desc.Width!=1024 : desc.Width!=64 && !(flight && desc.Width==128))return false;
        D3DVIEWPORT9 saved{};
        RECT rect{};
        DWORD scissor=0,src=0,dst=0,blend=0,factor=0;
        float rows[16];
        if(FAILED(d->GetViewport(&saved)) || FAILED(d->GetScissorRect(&rect)) ||
           FAILED(d->GetRenderState(D3DRS_SCISSORTESTENABLE,&scissor)) ||
           FAILED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend)) || !blend ||
           FAILED(d->GetRenderState(D3DRS_SRCBLEND,&src)) || src!=D3DBLEND_ONE ||
           FAILED(d->GetRenderState(D3DRS_DESTBLEND,&dst)) || dst!=D3DBLEND_ONE ||
           (notice.pickup && FAILED(d->GetRenderState(D3DRS_BLENDFACTOR,&factor))) ||
           FAILED(d->GetVertexShaderConstantF(0,rows,4)))return false;
        Surface* z=nullptr;
        d->GetDepthStencilSurface(&z);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        bool ok=checked(d->SetDepthStencilSurface(nullptr)) && checked(g_set_rt(d,0,color));
        if(ok && !draws)ok=checked(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0));
        float lift=notice.matched?notice.lift:flight?grfx::flightLift(q[2]):grfx::haloLift(width);
        float zoom=1-(notice.matched?(notice.pickup?.94f:.83f):flight?1.f:.55f)*lift/grjoy::depth;
        if(notice.pickup){
            // Scale only incoming light. The game's own fade is already
            // in the shader output, and the additive destination stays ONE.
            ok=ok && checked(d->SetRenderState(D3DRS_BLENDFACTOR,0xffbcbcbc)) &&
                checked(d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_BLENDFACTOR));
        }
        for(unsigned i=0;ok && i<2;i++){
            auto proj=projection(eyes[i]);
            float stereoRows[16];
            for(int j=0;j<4;j++)for(int k=0;k<4;k++){
                stereoRows[4*j+k]=rows[k]*grjoy::halfWidth*zoom*proj.m[0][j]
                    +rows[4+k]*grjoy::halfHeight*zoom*proj.m[1][j]
                    +rows[12+k]*((lift-grjoy::depth)*proj.m[2][j]+proj.m[3][j]);
            }
            D3DVIEWPORT9 vp{i*size,0,size,size,0,1};
            ok=checked(d->SetViewport(&vp)) && checked(d->SetVertexShaderConstantF(0,stereoRows,4))
                && checked(g_draw(d,D3DPT_TRIANGLELIST,first,2));
        }
        if(notice.pickup){
            checked(d->SetRenderState(D3DRS_SRCBLEND,src));
            checked(d->SetRenderState(D3DRS_BLENDFACTOR,factor));
        }
        checked(d->SetVertexShaderConstantF(0,rows,4));
        checked(g_set_rt(d,0,back));checked(d->SetDepthStencilSurface(z));release(z);
        d->SetViewport(&saved);d->SetScissorRect(&rect);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,scissor);
#ifdef VR_CHECK
        if(flash && (frames==1615 || frames==1628))Log("Halo %u size %.1f lift %.3f\n",frames,width,lift);
#endif
        if(ok)++draws;
        return ok;
    }
    void clear(){
        discard();release(singles);
        release(directions);release(corners);release(indices);release(layout);release(vertex);release(pixel);draws=0;
    }
    bool create(Device* d){
        const D3DVERTEXELEMENT9 desc[]={
            {0,0,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_TEXCOORD,1},
            {1,0,D3DDECLTYPE_FLOAT3,0,D3DDECLUSAGE_POSITION,0},
            {1,20,D3DDECLTYPE_D3DCOLOR,0,D3DDECLUSAGE_COLOR,0},
            {2,0,D3DDECLTYPE_FLOAT4,0,D3DDECLUSAGE_TEXCOORD,2},
            D3DDECL_END()
        };
        const float points[]={-1,1,-1, 1,1,-1, -1,-1,-1, 1,-1,-1,
                              -1,1, 1, 1,1, 1, -1,-1, 1, 1,-1, 1};
        const WORD order[]={0,1,2,2,1,3,4,5,6,6,5,7};
        if(!checked(d->CreateVertexBuffer(sizeof points,D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&corners,nullptr)) ||
           !checked(d->CreateVertexBuffer(slots*sizeof(grfx::Direction),D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&directions,nullptr)) ||
           !checked(d->CreateIndexBuffer(sizeof order,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_DEFAULT,&indices,nullptr)) ||
           !checked(d->CreateVertexDeclaration(desc,&layout)) ||
           !checked(d->CreateVertexShader(reinterpret_cast<const DWORD*>(points_vs),&vertex)) ||
           !checked(d->CreatePixelShader(reinterpret_cast<const DWORD*>(points_ps),&pixel)))return false;
        void* ptr=nullptr;
        if(!checked(directions->Lock(0,0,&ptr,0)))return false;
        for(unsigned i=0;i<slots;i++)static_cast<grfx::Direction*>(ptr)[i]=grfx::direction(i);
        directions->Unlock();
        if(!checked(corners->Lock(0,sizeof points,&ptr,0)))return false;
        memcpy(ptr,points,sizeof points);corners->Unlock();
        if(!checked(indices->Lock(0,sizeof order,&ptr,0)))return false;
        memcpy(ptr,order,sizeof order);indices->Unlock();
        return true;
    }
    bool draw(Device* d,UINT first,UINT count){
        if(!count || !onScreen || !active || game!=d)return false;
        DWORD enabled=0;
        if(FAILED(d->GetRenderState(D3DRS_POINTSPRITEENABLE,&enabled)) || !enabled)return false;
        IDirect3DVertexBuffer9 *data=nullptr,*other=nullptr;
        UINT offset=0,stride=0,off1=0,stride1=0;
        if(FAILED(d->GetStreamSource(0,&data,&offset,&stride)) || !data)return false;
        if(stride!=24){release(data);return false;}
        // The two orange glows before the first exhaust batch coincide
        // at the hull centre across ship changes. Use the game's projection.
        if((!draws && !used) || count!=1)fan={};
        float sweep=0;
        grjoy::Point dot{};
        if(count==1){
            auto p=Upload::take(data,offset+first*stride);
            dot=p;marker.add(p);
            sweep=fan.point(p.x,p.y,p.colour);
        }else{
            if(count==10 && marker.pair){
                float transform[16];
                if(SUCCEEDED(d->GetVertexShaderConstantF(0,transform,4)))ship=marker.exhaust(transform);
            }
            marker={};
        }
        if(!vertex && !create(d)){clear();release(data);return false;}
        if(count==1 && append(d,dot,sweep)){release(data);return true;}
        float scale[4]{};
        bool hasScale=count>=10 && SUCCEEDED(d->GetVertexShaderConstantF(4,scale,1));
        const auto* cloud=hasScale?Upload::cloud(data,offset+first*stride,count):nullptr;
        unsigned step=scale[0]==1000?grfx::sparkStep(cloud,count):0;
        if(cloud && count<=capacity-used){
            bool fine=step==grfx::spray;
            if(fine || (scale[0]==2000 && grfx::aftershock(dots+used,cloud,count))){
                float params[20];
                if(prepare(d,params)){
                    if(fine){
                        for(unsigned j=0;j<count;j+=grfx::spray)
                            grfx::scatter(dots+used+j,cloud+j,grfx::spray,1000);
                    }
                    used+=count;
                    release(data);
                    return true;
                }
            }
        }
        IDirect3DVertexBuffer9* third=nullptr;
        Surface* z=nullptr;
        RECT rect{};
        DWORD scissor=0,cull=0;
        UINT f0=1,f1=1,f2=1,off2=0,stride2=0;
        IDirect3DIndexBuffer9* index=nullptr;
        IDirect3DVertexDeclaration9* decl=nullptr;
        IDirect3DVertexShader9* vs=nullptr;
        IDirect3DPixelShader9* ps=nullptr;
        D3DVIEWPORT9 vp{};
        float saved[40]{};
        d->GetDepthStencilSurface(&z);
        d->GetScissorRect(&rect);
        d->GetRenderState(D3DRS_CULLMODE,&cull);
        d->GetRenderState(D3DRS_SCISSORTESTENABLE,&scissor);
        d->GetStreamSource(2,&third,&off2,&stride2);
        d->GetStreamSourceFreq(2,&f2);
        d->GetViewport(&vp);
        d->GetStreamSource(1,&other,&off1,&stride1);
        d->GetStreamSourceFreq(0,&f0);d->GetStreamSourceFreq(1,&f1);
        d->GetVertexShader(&vs);d->GetPixelShader(&ps);
        d->GetVertexDeclaration(&decl);d->GetIndices(&index);
        d->GetVertexShaderConstantF(5,saved,10);
        // Point diameters are in the game's original 800 x 600 units.
        const float factor=vp.Height/600.f;
        float inv[]={factor/vp.Width,factor/vp.Height,-1,sweep};
        grfx::Orbit centre{};
        if(hasScale && count%grfx::burst==100 && scale[0]==1500)
            centre=Upload::orbit(data,offset+first*stride,count);
        if(hasScale && count>=29 && count<=100 && scale[0]==2500)
            centre=grfx::sun(dots,used);
        const bool rings=cloud && scale[0]==3000 && count>10;
        const UINT orbit=centre.valid?std::min(count,100u):0;
        const bool showers=cloud && scale[0]==1500 && count>=50 && !orbit && grfx::showerStart(cloud);
        if(showers)step=grfx::burst;
        if(!step && hasScale && (count-orbit)%grfx::burst==0 &&
           (scale[0]==1000 || scale[0]==1500))step=grfx::burst;
        const bool grouped=step==grfx::burst || step==grfx::debris;
        if(!grouped)step=slots;
        if(count==10 && ship.valid){inv[2]=ship.x;inv[3]=ship.y;}
        D3DVIEWPORT9 full{0,0,2*size,size,0,1};
        d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        bool ok=checked(d->SetDepthStencilSurface(nullptr)) && checked(g_set_rt(d,0,color))
                && checked(d->SetViewport(&full));
        if(ok && !draws)ok=checked(d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0));
        for(int i=0;i<2;i++){
            auto view=projection(eyes[i]);
            d->SetVertexShaderConstantF(6+i*4,&view.m[0][0],4);
        }
        d->SetRenderState(D3DRS_POINTSPRITEENABLE,FALSE);
        d->SetVertexDeclaration(layout);d->SetVertexShader(vertex);d->SetPixelShader(pixel);
        float board[]={grjoy::halfWidth,grjoy::halfHeight,grjoy::depth,0};
        d->SetIndices(indices);
        d->SetStreamSource(0,corners,0,12);
        d->SetStreamSource(2,directions,0,sizeof(grfx::Direction));
        ok=ok && checked(d->SetStreamSourceFreq(1,D3DSTREAMSOURCE_INSTANCEDATA|1)) &&
                 checked(d->SetStreamSourceFreq(2,D3DSTREAMSOURCE_INSTANCEDATA|1));
        for(UINT start=0;ok && start<count;){
            UINT n=std::min(step,count-start);
            if(rings){
                const auto* p=cloud+start;
                auto wave=grfx::wave(p,n);
                if(wave.valid){
                    n=200;
                    board[3]=-4;
                    inv[2]=wave.x;inv[3]=wave.y;
                }else if(grfx::ring(p,n)){
                    n=100;
                    board[3]=100;
                    inv[2]=grfx::phaseOf(p,n);
                }else board[3]=grfx::trails(p,n)?-5.f:0.f;
            }else if(!start && orbit){
                n=orbit;
                board[3]=scale[0]==1500?-2.f:-3.f;
                inv[2]=centre.x;inv[3]=centre.y;
            }else{
                board[3]=float(grouped?step:(count==10 && !ship.valid?0:count));
                if(showers || step==grfx::debris){
                    if(showers)n=std::min(slots,grfx::showerSize(cloud+start,count-start));
                    inv[2]=grfx::phaseOf(cloud+start,n,showers);
                }else if(grouped || count==100 || count==600)
                    inv[2]=Upload::phase(data,offset+first*stride,start,n,grouped && scale[0]==1500);
            }
            if(rings || !start || start==orbit)d->SetVertexShaderConstantF(14,board,1);
#ifdef VR_CHECK
            if((frames==1615 || frames==1650 || frames==2055) && (grouped || count==100 || count==600))
                Log("Impact %u batch %u start %u phase %.4f\n",frames,count,start,inv[2]);
#endif
            d->SetVertexShaderConstantF(5,inv,1);
            ok=checked(d->SetStreamSource(1,data,offset+(first+start)*stride,stride)) &&
               checked(d->SetStreamSourceFreq(0,D3DSTREAMSOURCE_INDEXEDDATA|n)) &&
               checked(g_draw_idx(d,D3DPT_TRIANGLELIST,0,0,8,0,4));
            start+=n;
        }
        d->SetStreamSourceFreq(2,f2);
        d->SetStreamSource(2,third,off2,stride2);release(third);
        checked(g_set_rt(d,0,back));checked(d->SetDepthStencilSurface(z));release(z);
        d->SetViewport(&vp);d->SetScissorRect(&rect);
        d->SetRenderState(D3DRS_CULLMODE,cull);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,scissor);
        d->SetStreamSourceFreq(0,f0);d->SetStreamSourceFreq(1,f1);
        d->SetStreamSource(0,data,offset,stride);d->SetStreamSource(1,other,off1,stride1);
        d->SetIndices(index);d->SetVertexDeclaration(decl);
        d->SetVertexShader(vs);d->SetPixelShader(ps);
        d->SetVertexShaderConstantF(5,saved,10);
        d->SetRenderState(D3DRS_POINTSPRITEENABLE,enabled);
        release(index);release(data);release(other);release(decl);release(vs);release(ps);
        if(ok)++draws;
        return ok;
    }
} sprites;
