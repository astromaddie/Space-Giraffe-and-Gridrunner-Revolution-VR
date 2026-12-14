// Each instance draws one quad per eye, directly into the stereo target.
// Gridrunner supplies its own projection and per-draw size in c0..c4.
float4 rows[4] : register(c0);
float4 scale : register(c4);
float4 viewport : register(c5); // pixel scale, effect phase or exhaust origin
row_major float4x4 leftView : register(c6);
row_major float4x4 rightView : register(c10);
float4 board : register(c14); // half dimensions, distance in metres, point count (-1 pixel art, -2 hole, -3 sun, -4 shockwave, -5 trails)
sampler2D image : register(s0);
struct Vertex {
    float4 position : POSITION;
    float4 colour : COLOR0;
    float2 uv : TEXCOORD0;
    float2 bounds : TEXCOORD1;
};
Vertex vsMain(float3 corner : TEXCOORD1, float4 ray : TEXCOORD2, float3 pointPos : POSITION0, float4 colour : COLOR0) {
    Vertex v;
    float4 p=float4(pointPos,1);
    float4 q=float4(dot(p,rows[0]),dot(p,rows[1]),dot(p,rows[2]),dot(p,rows[3]));
    float pixels=(board.w==-1 ? ray.x : scale.x)/(q.z>0 ? 3+q.z : 1);
    float2 centre=q.xy/max(.001,q.w);
    float2 extent=corner.xy*clamp(pixels,1,4092)*viewport.xy*board.xy;
    float2 xy=centre*board.xy;
    float lift=0;
    float n=board.w, phase=viewport.z;
    // Work in metres before projection. Collidable points, including the
    // short plasma streaks under the arrowheads, never leave the grid.
    float opacity=1;
    if(n==-2 || n==-3){
        // The live centre is in game coordinates. Project a relative
        // vector with the game's aspect and Y direction before tilting it.
        float2 delta=pointPos.xy-viewport.zw;
        float2 planar=float2(dot(delta,rows[0].xy),dot(delta,rows[1].xy))*board.xy/q.w;
        float2 origin=xy-planar;
        bool hole=n==-2;
        // Individual slots rise from 0 to 207 as they fall in, then
        // recycle at the outside. Fade the seam on both sides.
        // The moving sun runs the other way. Its points are born
        // bright at the core and fade as they spiral outwards.
        float age=hole?saturate(colour.a*(255./207.)):1.-saturate(colour.a*(255./47.));
        float s,c;
        sincos(age*(hole?5.4:5.9),s,c);
        float2 orbit=float2(c*planar.x-s*planar.y,s*planar.x+c*planar.y);
        // Several tilted orbits pass behind the centre and out in front.
        // A second family accelerates out of the core towards the viewer.
        float lane=ray.w;
        float tilt=.81*orbit.y+.46*lane*orbit.x;
        float eject=hole && lane>.32 ? 1. : 0.;
        float t=age*age;
        float radial=hole?1.32:1.15;
        float2 ring=float2(orbit.x,.61*orbit.y-.27*lane*orbit.x)*radial;
        float2 outward=orbit*rsqrt(max(dot(orbit,orbit),.0001))*(.036+.275*age);
        lift=lerp(tilt*radial+.035*age,.035+.57*t,eject);
        if(!hole){
            // Follow the source rotation through the board. Keep the
            // roots at the moving core and lift the outer arms both ways.
            float arm=orbit.y*rsqrt(max(.0009,dot(orbit,orbit)));
            lift=(.39*arm+.19*lane)*age*(2.-age);
        }
        xy=origin*(1.-lift/board.z)+lerp(ring,outward,eject);
        extent*=hole?1.85:1.75;
        opacity=hole?(1.-smoothstep(.78,1.,age))*1.45:1.65;
    }else if(n==-4){
        // Bend the expanding wave through the board in two crests,
        // retaining its circular silhouette and the game's speed.
        float2 d=pointPos.xy-viewport.zw;
        float r2=dot(d,d);
        float t=saturate(sqrt(r2)/400.);
        float crest=2.*d.x*d.y/max(r2,1.);
        lift=(.18+.44*crest)*t*(2.-t);
        xy*=1.-lift/board.z;
        extent*=1.-lift/board.z;
    }else if(n==-5){
        // A trail begins at full brightness on the plane of contact.
        lift=-.42*(1.-colour.a);
        xy*=1.-lift/board.z;
        extent*=1.-lift/board.z;
    }else if(n==-1){
        lift=ray.y;
        opacity=ray.z;
        float zoom=1.-ray.w*lift/board.z;
        xy*=zoom;
        extent*=zoom;
    }else if(n==1 && viewport.w>0){
        // Only the dotted V extends behind the hull. Keep the original
        // silhouette from the design eye, including the expanding flare.
        lift=-viewport.w;
        xy*=1.-lift/board.z;
        extent*=1.-lift/board.z;
    }else if(n==400 && scale.x==1000 && phase>=0){
        // Each hit blooms at its own source. Keep the game's colour, spin
        // and drift under a shell with a faster leading edge and slow core.
        float t=phase*(2.-phase);
        float radius=.335*t;
        // The red impact clouds need a rear hemisphere as well.
        // Keep the leading edge at about 66 cm from the grid.
        float forward=.12*t;
        xy=xy*(1.-forward/board.z)+radius*ray.xy;
        lift=forward+.55*t*ray.z;
        extent*=1.+.62*t;
    }else if(n==300 && scale.x==1000 && phase>=0){
        // The 300-pixel explosions shed debris on both sides of the
        // playfield. Keep each spark on its own falling trajectory.
        float t=phase*(2.-phase);
        lift=t*(.12+.56*ray.z);
        xy=xy*(1.-.8*lift/board.z)+.20*t*ray.xy;
        extent*=1.+.44*t;
    }else if(n==400 && scale.x==1500 && phase>=0){
        // Let each falling spray fan out along its own trajectory.
        float t=phase*(2.-phase);
        lift=t*(.26+.47*ray.z);
        xy=xy*(1.-.48*lift/board.z)+.13*t*ray.xy;
        extent*=1.+.32*t;
    }else if(n==100 && scale.x==3000 && phase>=0){
        // The circular wave lifts clear of the point of contact.
        lift=.49*phase;
        xy*=1.-.55*lift/board.z;
    }else if(n==600 && scale.x==1500 && phase>=0){
        // White particles sweep out through the ring, folding back into
        // the hull as the collection effect converges on it.
        float arc=smoothstep(0.,.48,phase);
        float spread=arc*(.92+.08*smoothstep(.48,3.,phase));
        lift=spread*(.33+.46*ray.z);
        xy=xy*(1.-.55*lift/board.z)+.14*spread*ray.xy;
        extent*=1.+.26*spread;
    }else if(n==10 && scale.x>=2000 && scale.x<=2187.5){
        // The two wings share a root at the engine. Spread them across
        // the direction of travel and carry both tips behind the board.
        float t=(scale.x-2000.)/187.5;
        float2 tail=(centre-viewport.zw)*board.xy;
        float2 across=float2(-tail.y,tail.x)*rsqrt(max(dot(tail,tail),.0016));
        float wing=ray.w;
        lift=-t*(.71+.37*abs(wing));
        xy=(xy+.115*t*wing*across)*(1.-lift/board.z);
        extent*=1.-lift/board.z;
    }else if(n>10 && scale.x==2000){
        // Long enemy wakes fade from alpha 127 down to zero. The bright
        // tip stays on the hit target even as the tail sinks behind it.
        float age=saturate(1.-colour.a*(255./127.));
        lift=-.61*age;
        xy*=1.-lift/board.z;
        extent*=1.-lift/board.z;
    }
    float4 world=float4(xy+extent,lift-board.z,1);
    float4 clipL=mul(world,leftView),clipR=mul(world,rightView);
    float4 pos=corner.z<0?clipL:clipR;
    // Clip the two halves independently, even on a head turn across the deck.
    v.bounds=pos.xw;
    pos.x=.5*(pos.x+corner.z*pos.w);
    v.position=pos;
    // Keep the game boundary for live shots and their plasma. Effects
    // have their own lifetime and are only clipped at the eye frustum.
    bool shot=(n==2 || n==3) && scale.x==2700;
    shot=shot || (n==-1 && ray.x==11000 && abs(colour.a*255.-192.)<.5);
    if(shot)opacity*=1.-smoothstep(1.04,1.32,max(abs(centre.x),abs(centre.y)));
    v.colour=colour;
    v.colour.rgb*=opacity;
    v.uv=corner.xy*float2(.5,-.5)+.5;
    return v;
}
float4 psMain(float4 colour : COLOR0, float2 uv : TEXCOORD0, float2 bounds : TEXCOORD1) : COLOR0 {
    clip(bounds.y-abs(bounds.x));
    float4 sample=tex2D(image,uv)*colour;
    return float4(sample.rgb*colour.a,sample.a);
}
