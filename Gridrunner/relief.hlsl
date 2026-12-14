// The PC mixer collapses each scene to a colour texture. Estimate relief
// from persistent structure and new light once per game tick. The two eyes
// sample the same filtered surface, with independent view projections.
sampler2D source : register(s0);
sampler2D oldField : register(s1);

float4 fieldPS(float2 uv : TEXCOORD0) : COLOR0 {
    float3 mean=0;
    float energy=0;
    [unroll] for(int y=-2;y<=2;y++){
        [unroll] for(int x=-2;x<=2;x++){
            float3 c=tex2D(source,uv+float2(x,y)/float2(156,96)).rgb;
            mean+=c*.04;
            energy+=dot(c,c)*.04;
        }
    }
    float4 old=tex2D(oldField,uv);
    float detail=sqrt(max(0,energy-dot(mean,mean)));
    float motion=length(mean-old.rgb);
    // Sharp filaments emerge from the slow, broad wash. Soft saturation
    // keeps a flash from pulling the entire surround in to the viewer.
    float relief=detail*2.5+motion*.85+length(mean)*.36;
    relief=relief/(relief+.45);
    return lerp(old,float4(mean,relief),float4(.13,.13,.13,.21));
}

struct SurfacePoint {
    float4 clip : POSITION;
    float4 tint : COLOR0;
    float2 uv : TEXCOORD0;
};
row_major float4x4 view : register(c0);
float4 strength : register(c4);
SurfacePoint shellVS(float3 position : POSITION0, float4 tint : COLOR0, float2 uv : TEXCOORD0){
    SurfacePoint o;
    float2 tap=float2(1./112.,1./64.);
    float a=tex2Dlod(source,float4(uv,0,0)).a;
    float b=tex2Dlod(source,float4(uv+tap,0,0)).a;
    float c=tex2Dlod(source,float4(uv-tap,0,0)).a;
    float d=tex2Dlod(source,float4(uv+float2(tap.x,-tap.y),0,0)).a;
    float e=tex2Dlod(source,float4(uv+float2(-tap.x,tap.y),0,0)).a;
    float focus=.5*a+.125*(b+c+d+e);
    // Homogeneous position keeps the centred picture unchanged and only
    // scales the translation part of the tracked view by inverse distance.
    o.clip=mul(float4(position,1.+7.*strength.x*focus),view);
    o.tint=tint;
    o.uv=uv;
    return o;
}
float4 shellPS(float4 tint : COLOR0, float2 uv : TEXCOORD0) : COLOR0 {
    return float4(tex2D(source,uv).rgb*tint.rgb,1);
}
