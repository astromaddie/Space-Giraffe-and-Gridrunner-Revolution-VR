// One tile per game tick. Preserve bright, thin lines when sampling the
// visualizer and subtract the local wash so it doesn't fill the whole room.
sampler2D source : register(s0);
sampler2D prior : register(s1);
float4 historyPS(float2 uv : TEXCOORD0) : COLOR0 {
    float3 peak=0,mean=0;
    [unroll] for(int y=-2;y<=2;y++){
        [unroll] for(int x=-2;x<=2;x++){
            float3 c=tex2D(source,uv+float2(x,y)/float2(120,90)).rgb;
            peak=max(peak,c);
            mean+=.04*c;
        }
    }
    // The alpha of the newest tile holds inverse distance. Leave the
    // stream colours and the game's own feedback completely independent.
    float3 detail=peak-mean;
    float signal=dot(.38*mean+.82*detail,float3(.33,.46,.21));
    float target=signal/(signal+.16);
    float2 p=uv*float2(1,1./60.);
    float2 dx=float2(1./24.,0),dy=float2(0,1./1080.);
    float old=tex2D(prior,p).a;
    float blur=tex2D(prior,p-dx).a+tex2D(prior,p+dx).a+
               tex2D(prior,p-dy).a+tex2D(prior,p+dy*step(uv.y,.97)).a;
    float next=lerp(lerp(old,blur*.25,.42),target,.24);
    float relief=old+clamp(next-old,-.038,.038);
    return float4(detail*1.45+mean*mean*.4,relief);
}

// Both eyes see the same travelling wave, sampled before the HUD.
// The history texture holds one 24x18 tile for each of 60 game ticks.
row_major float4x4 view : register(c0);
struct Bowl {
    float4 clip : POSITION;
    float4 tint : COLOR0;
    float2 uv : TEXCOORD0;
};
Bowl bowlVS(float3 position : POSITION0,float4 tint : COLOR0,float2 uv : TEXCOORD0){
    Bowl o;
    // Bilinear filtering must stop at the first history tile's last row.
    float2 p=clamp(uv,float2(.5/24.,.5/18.),float2(23.5/24.,17.5/18.));
    float focus=tex2Dlod(source,float4(p.x,p.y/60.,0,0)).a;
    // Move along the original ray. Keep the UV interpolation independent
    // of relief so each feature stays aligned with the web as it pulses.
    float inverseScale=.78+1.58*focus;
    o.clip=mul(view,float4(position,inverseScale));
    o.tint=tint;
    o.uv=uv;
    return o;
}
struct Stream {
    float4 clip : POSITION;
    float3 light : COLOR0;
    float2 profile : TEXCOORD0;
};
Stream streamVS(float3 position : POSITION0, float4 data : COLOR0, float2 uv : TEXCOORD0){
    Stream o;
    float4 cell=tex2Dlod(source,float4(uv,0,0));
    // Every segment starts from the same current depth field as the
    // image. Keep the colour moving down the original history. Taper
    // inverse distance with forward position so a bright thread can't
    // double back on itself where it joins the path past the viewer.
    float2 origin=float2(uv.x,frac(uv.y*60.)/60.);
    float focus=tex2Dlod(source,float4(origin,0,0)).a;
    o.clip=mul(view,float4(position,1.+(1.58*focus-.22)*data.b));
    float3 light=cell.rgb;
    float3 older=tex2Dlod(source,float4(uv+float2(0,1./60.),0,0)).rgb;
    float3 newer=tex2Dlod(source,float4(uv-float2(0,1./60.),0,0)).rgb;
    // A brief rise in the Neon image sheds a luminous crest with a softer tail.
    float3 rise=max(light-older,0)+.45*max(newer-light,0);
    float3 crest=rise*(1.35-.59*light)+.25*light;
    o.light=data.r*lerp(.46*(.64*light+.18*(older+newer)),crest,data.g);
    o.profile=float2(2*data.a-1,data.g);
    return o;
}
float4 streamPS(float3 light : COLOR0, float2 profile : TEXCOORD0) : COLOR0 {
    float x=saturate(1-abs(profile.x));
    float core=x*x;
    return float4(light*lerp(x*(2-x),.34*x+.66*core*core,profile.y),1);
}
// The web ribbons were projected on the CPU. Use their original NDC
// depth to undo the game's near=100, far=10000 projection. Carry the
// two texture transforms and diffuse colour into the original pixel shader.
float4 texRows[4] : register(c4);
struct Ribbon {
    float4 clip : POSITION;
    float4 tint : COLOR0;
    float2 a : TEXCOORD0;
    float2 b : TEXCOORD1;
    float4 c : TEXCOORD2;
    float4 d : TEXCOORD3;
};
Ribbon ribbonVS(float3 p : POSITION0, float4 tint : COLOR0, float2 uv : TEXCOORD0, float2 uv2 : TEXCOORD1){
    Ribbon o;
    float w=100./max(.01,1.-.99*p.z);
    o.clip=mul(view,float4(p.xy*w,w,1));
    float4 s=float4(uv,0,1),t=float4(uv2,0,1);
    o.a=float2(dot(texRows[0],s),dot(texRows[1],s));
    o.b=float2(dot(texRows[2],t),dot(texRows[3],t));
    o.c=o.d=float4(0,0,0,1);
    o.tint=tint;
    return o;
}
