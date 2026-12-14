// The pinned game streams each point draw through its 32768-slot ring.
// Observe the game's own mapped point data, before Unlock ends its lifetime.
// Never lock a buffer for reading or keep a mapped pointer past Unlock.
namespace vr {
struct Upload {
    using Buffer=IDirect3DVertexBuffer9;
    using Lock=HRESULT(STDMETHODCALLTYPE*)(Buffer*,UINT,UINT,void**,DWORD);
    using Unlock=HRESULT(STDMETHODCALLTYPE*)(Buffer*);
    inline static Lock lock{};
    inline static Unlock unlock{};
    inline static Buffer* ring=nullptr;
    inline static Buffer* quads=nullptr;
    inline static const BYTE* quadMap=nullptr;
    inline static float quad[6*11];
    inline static UINT quadOffset=0;
    inline static bool quadReady=false;
    inline static const BYTE* mapped=nullptr;
    inline static UINT offset=0;
    inline static grjoy::Point point{};
    inline static bool ready=false;
    static constexpr UINT group=grfx::burst*grfx::stride;
    inline static grfx::Sample samples[32768/grfx::burst+1];
    inline static UINT bytesMapped=0,groups=0;
    inline static grfx::Orbit hole{};
    inline static grfx::Sample shifted[32768/grfx::burst+1];
    // The initial discard maps the entire ring. The game gives each
    // subsequent spray its own exact range. Don't copy the whole ring
    // or infer the number of particles from a discard.
    inline static grfx::Spark sparks[32768];
    static const grfx::Spark* cloud(Buffer* b,UINT pos,UINT n){
        if(!ready || b!=ring || pos!=offset || n<10 ||
           n>=32768 || n*grfx::stride!=bytesMapped)return nullptr;
        return sparks;
    }
    static grfx::Orbit orbit(Buffer* b,UINT pos,UINT n){
        if(!ready || b!=ring || pos!=offset || n*grfx::stride>bytesMapped)return {};
        return hole;
    }
    static float phase(Buffer* b,UINT pos,UINT start,UINT n,bool shower){
        if(!ready || b!=ring || pos!=offset || (start+n)*grfx::stride>bytesMapped)return -1;
        unsigned k=start/grfx::burst;
        if(k>=groups)return -1;
        if(start%grfx::burst==100 && hole.valid && shower && n==grfx::burst)
            return shifted[k].phase(n,true);
        if(start%grfx::burst)return -1;
        return samples[k].phase(n,shower);
    }

    static HRESULT STDMETHODCALLTYPE begin(Buffer* b,UINT pos,UINT bytes,void** ptr,DWORD flags){
        auto hr=lock(b,pos,bytes,ptr,flags);
        if(b==quads){
            quadReady=false;
            quadOffset=pos;
            quadMap=SUCCEEDED(hr) && !(flags&D3DLOCK_READONLY) && pos<=32768*44-sizeof quad &&
                (!bytes || bytes>=sizeof quad)?static_cast<const BYTE*>(*ptr):nullptr;
        }
        if(b==ring){
            ready=false;
            bytesMapped=bytes?bytes:32768*grfx::stride-pos;
            mapped=SUCCEEDED(hr) && !(flags&D3DLOCK_READONLY) && pos<=32768*grfx::stride &&
                bytesMapped<=32768*grfx::stride-pos && (bytesMapped==24 || bytesMapped>=10*grfx::stride)?
                static_cast<const BYTE*>(*ptr):nullptr;
            offset=pos;
        }
        return hr;
    }
    static HRESULT STDMETHODCALLTYPE end(Buffer* b){
        if(b==quads && quadMap){
            memcpy(quad,quadMap,sizeof quad);
            quadMap=nullptr;
            auto hr=unlock(b);
            quadReady=SUCCEEDED(hr);
            return hr;
        }
        if(b!=ring || !mapped)return unlock(b);
        if(bytesMapped>=10*grfx::stride && bytesMapped<sizeof sparks)
            memcpy(sparks,mapped,bytesMapped);
        groups=0;
        for(UINT at=0;at+sizeof(grfx::Sample)<=bytesMapped;at+=group)
            memcpy(samples[groups++].data,mapped+at,sizeof(grfx::Sample));
        // The hole and the pickup wave both have four cardinal points.
        // Only the draw tells us which one it is. Keep the original
        // samples and also capture showers following the 100-point core.
        hole=grfx::Orbit::read(mapped,bytesMapped);
        if(hole.valid){
            for(UINT at=100*grfx::stride;at+group<=bytesMapped;at+=group)
                memcpy(shifted[at/group].data,mapped+at,sizeof(grfx::Sample));
        }
        memcpy(&point.colour,mapped+20,4);
        memcpy(&point.x,mapped,12);
        mapped=nullptr;
        auto hr=unlock(b);
        ready=SUCCEEDED(hr);
        return hr;
    }
    static void watch(Buffer* b){
        PatchVtbl(b,11,reinterpret_cast<void*>(&begin),reinterpret_cast<void**>(&lock));
        PatchVtbl(b,12,reinterpret_cast<void*>(&end),reinterpret_cast<void**>(&unlock));
        ring=b;ready=false;mapped=nullptr;
    }
    static grjoy::Point take(Buffer* b,UINT pos){
        bool match=ready && ring==b && offset==pos;
        ready=false;
        return match?point:grjoy::Point{};
    }
};
}
