grjoy::Marker marker;
grjoy::Hit ship;
grjoy::Pilot pilot;
grjoy::Hat hat;
grjoy::Ray ray;

grjoy::Ray handRay(){
    auto& c=xr.controls;
    if(!active || !c.neutral || pad::center || !c.deck.pointerSpace)return {};
    XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
    get.action=c.deck.pointer;
    XrActionStatePose pose{XR_TYPE_ACTION_STATE_POSE};
    XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
    constexpr auto valid=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                         XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    if(XR_FAILED(xrGetActionStatePose(xr.session,&get,&pose)) || !pose.isActive ||
       XR_FAILED(xrLocateSpace(c.deck.pointerSpace,xr.local,xr.frame.predictedDisplayTime,&loc)) ||
       (loc.locationFlags&valid)!=valid)return {};
    const auto& p=loc.pose.position;
    const auto& q=loc.pose.orientation;
    sgmath::Rotation r{{q.x,q.y,q.z},q.w};
    return {xr.inverse.rotate(Vec{p.x,p.y,p.z}-xr.anchor),xr.inverse.rotate(r.rotate({0,0,-1})),true};
}

void updatePilot(){
    ray=handRay();
#ifdef VR_CHECK
    // Only substitute a controller. Head and eye poses always come from OpenXR.
    if(frames%120==0)Log("Tracked hand %u %d\n",frames,int(ray.tracked));
    if(active && frames>=1190 && frames<2090){
        Vec hand{.22f,-.24f,-.43f};
        grjoy::Hit aim{frames<1570?-.55f:.42f,frames<1570?.4f:-.25f,true};
        ray={hand,aim.world()-hand,true};
    }
#endif
    auto& a=pad::live.axis;
    pilot.update(ship,ray.hit(),a[0]!=0 || a[1]!=0);
    marker={};ship={};
}

// Called after both physical and virtual pad polling. A real stick always
// wins, including on a tick in which hand steering was already requested.
void steer(DIJOYSTATE& j){
    auto& a=pad::live.axis;
    // Mirror stick and D-pad directions into the menu hat. Leave any
    // physical POV alone and never turn simulated hand motion into a press.
    auto direction=hat.update(a[0],a[1]);
    if((j.rgdwPOV[0]&0xffffu)==0xffffu)j.rgdwPOV[0]=direction;
    if(a[0]!=0 || a[1]!=0)return;
    float x=float(j.lX-pad::scale(0)),y=float(j.lY-pad::scale(0));
    if(std::hypot(x,y)>.09f*(pad::high-pad::low)){pilot.overrideStick();return;}
    if(pilot.follow){j.lX=pad::scale(pilot.x);j.lY=pad::scale(pilot.y);}
}

bool drawBeam(Device* d,unsigned eye){
    if(!ship.valid || !ray.tracked)return true;
    grjoy::BeamVertex v[180];
    unsigned n=grjoy::beam(v,eyes[eye],size,ray.hand,ship.world(),frames/60.,.55f);
    if(!n)return true;
    for(unsigned i=0;i<n;i++)v[i].x+=eye*size;
    RECT clip{LONG(eye*size),0,LONG((eye+1)*size),LONG(size)};
    d->SetScissorRect(&clip);
    d->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    g_set_texture(d,0,nullptr);
    d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    bool ok=checked(g_draw_up(d,D3DPT_TRIANGLELIST,n/3,v,sizeof(*v)));
    d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    return ok;
}
