#include "actions.inl"

struct Session {
    XrInstance instance{};
    XrSession session{};
    XrSpace local{};
    XrReferenceSpaceType base=XR_REFERENCE_SPACE_TYPE_STAGE;
    XrSwapchain chain[2]{};
    std::vector<XrSwapchainImageVulkanKHR> images[2];
    Controls controls;
    XrFrameState frame{XR_TYPE_FRAME_STATE};
    XrCompositionLayerProjectionView views[2]{};
    XrSessionState state{};
    bool running=false,begun=false,center=true,failed=false;
    sgmath::Vec anchor{};
    sgmath::Rotation inverse{};
    XrTime recenterAt=0;
    double extra=0;
    unsigned displays=0,misses=0;
    XrTime previous=0;
    LARGE_INTEGER then{},freq{};
    void sample(){
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if(then.QuadPart){
            double dt=double(now.QuadPart-then.QuadPart)/freq.QuadPart;
            Log("XR interval %.2f ticks/s, %u skipped periods\n",120./dt,misses);
        }else QueryPerformanceFrequency(&freq);
        then=now;misses=0;
    }
    bool check(XrResult result,const char* what){
        if(XR_SUCCEEDED(result))return true;
        Log("OpenXR %s failed %d\n",what,int(result));failed=true;return false;
    }
    template<class F> bool load(const char* name,F& fn){
        return check(xrGetInstanceProcAddr(instance,name,reinterpret_cast<PFN_xrVoidFunction*>(&fn)),name) && fn;
    }
    bool init(){
        uint32_t count=0;
        if(!check(xrEnumerateInstanceExtensionProperties(nullptr,0,&count,nullptr),"extension count"))return false;
        std::vector<XrExtensionProperties> props(count,{XR_TYPE_EXTENSION_PROPERTIES});
        if(!check(xrEnumerateInstanceExtensionProperties(nullptr,count,&count,props.data()),"extensions"))return false;
        const char* extensions[]={XR_KHR_VULKAN_ENABLE_EXTENSION_NAME,"XR_VALVE_frame_controller_interaction"};
        bool framePad=false;
        for(auto& p:props)if(!strcmp(p.extensionName,extensions[1]))framePad=true;
        XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
        strcpy(ci.applicationInfo.applicationName,"Space Giraffe VR");
        ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);
        ci.enabledExtensionNames=extensions;ci.enabledExtensionCount=framePad?2:1;
        if(!check(xrCreateInstance(&ci,&instance),"instance"))return false;
        XrInstanceProperties runtime{XR_TYPE_INSTANCE_PROPERTIES};
        xrGetInstanceProperties(instance,&runtime);
        Log("OpenXR runtime %s\n",runtime.runtimeName);
        XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};
        si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        XrSystemId system{};
        if(!check(xrGetSystem(instance,&si,&system),"headset"))return false;
        PFN_xrGetVulkanGraphicsRequirementsKHR requirements{};
        PFN_xrGetVulkanGraphicsDeviceKHR adapter{};
        XrGraphicsRequirementsVulkanKHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN_KHR};
        VkPhysicalDevice physical{};
        if(!load("xrGetVulkanGraphicsRequirementsKHR",requirements) ||
           !load("xrGetVulkanGraphicsDeviceKHR",adapter) ||
           !check(requirements(instance,system,&req),"requirements") ||
           !check(adapter(instance,system,gpu.binding.instance,&physical),"adapter"))return false;
        if(physical!=gpu.binding.physicalDevice){Log("OpenXR and DXVK GPUs differ\n");return false;}
        XrViewConfigurationView cfg[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};
        if(!check(xrEnumerateViewConfigurationViews(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,
                 &count,cfg),"view sizes") || count!=2)return false;
        for(auto& e:cfg){
            if(size>e.maxImageRectWidth)size=e.maxImageRectWidth;
            if(size>e.maxImageRectHeight)size=e.maxImageRectHeight;
        }
        XrSessionCreateInfo create{XR_TYPE_SESSION_CREATE_INFO};
        create.next=&gpu.binding;create.systemId=system;
        if(!check(xrCreateSession(instance,&create,&session),"session"))return false;
        if(!controls.attach(instance,session,framePad)){Log("OpenXR controller setup failed\n");return false;}
        XrReferenceSpaceCreateInfo space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        space.referenceSpaceType=base;
        space.poseInReferenceSpace.orientation.w=1;
        if(XR_FAILED(xrCreateReferenceSpace(session,&space,&local))){
            space.referenceSpaceType=base=XR_REFERENCE_SPACE_TYPE_LOCAL;
            if(!check(xrCreateReferenceSpace(session,&space,&local),"local space"))return false;
        }
        Log("tracking space %d\n",int(base));
        if(!check(xrEnumerateSwapchainFormats(session,0,&count,nullptr),"format count"))return false;
        std::vector<int64_t> formats(count);
        if(!check(xrEnumerateSwapchainFormats(session,count,&count,formats.data()),"formats"))return false;
        XrSwapchainCreateInfo sci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
        sci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
        sci.width=sci.height=size;sci.arraySize=sci.faceCount=sci.mipCount=sci.sampleCount=1;
        // Raw transfers preserve the game's already gamma-encoded RGB.
        for(auto f:formats){
            if(f==VK_FORMAT_B8G8R8A8_SRGB){sci.format=f;break;}
            if(f==VK_FORMAT_R8G8B8A8_SRGB)sci.format=f;
        }
        if(!sci.format){Log("OpenXR needs an 8-bit sRGB format\n");return false;}
        format=sci.format==VK_FORMAT_B8G8R8A8_SRGB?D3DFMT_A8R8G8B8:D3DFMT_A8B8G8R8;
        Log("OpenXR swapchains %ux%u format %d\n",size,size,int(sci.format));
        for(int i=0;i<2;i++){
            if(!check(xrCreateSwapchain(session,&sci,&chain[i]),"swapchain") ||
               !check(xrEnumerateSwapchainImages(chain[i],0,&count,nullptr),"image count"))return false;
            images[i].resize(count,{XR_TYPE_SWAPCHAIN_IMAGE_VULKAN_KHR});
            if(!check(xrEnumerateSwapchainImages(chain[i],count,&count,
                reinterpret_cast<XrSwapchainImageBaseHeader*>(images[i].data())),"images"))return false;
            views[i].type=XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            views[i].subImage.swapchain=chain[i];
            views[i].subImage.imageRect.extent={int32_t(size),int32_t(size)};
        }
        return true;
    }
    bool events(){
        for(;;){
            XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};
            auto result=xrPollEvent(instance,&e);
            if(result==XR_EVENT_UNAVAILABLE)return running;
            if(!check(result,"poll"))return false;
            if(e.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING){failed=true;return false;}
            if(e.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING){
                auto& change=reinterpret_cast<XrEventDataReferenceSpaceChangePending&>(e);
                if(change.referenceSpaceType==base)recenterAt=change.changeTime;
            }
            if(e.type==XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED)controls.reported=false;
            if(e.type!=XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)continue;
            state=reinterpret_cast<XrEventDataSessionStateChanged&>(e).state;
            Log("OpenXR state %d\n",int(state));
            if(state==XR_SESSION_STATE_READY && !running){
                XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};
                b.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                if(!check(xrBeginSession(session,&b),"begin session"))return false;
                running=true;center=true;
            }else if(state==XR_SESSION_STATE_STOPPING && running){
                running=false;
                if(!check(xrEndSession(session),"end session"))return false;
            }else if(state==XR_SESSION_STATE_EXITING || state==XR_SESSION_STATE_LOSS_PENDING){
                PostMessageA(g_window,WM_CLOSE,0,0);
                failed=true;return false;
            }
        }
    }
    bool wait(){
        XrFrameWaitInfo w{XR_TYPE_FRAME_WAIT_INFO};
        XrFrameBeginInfo b{XR_TYPE_FRAME_BEGIN_INFO};
        if(!check(xrWaitFrame(session,&w,&frame),"wait frame") || !check(xrBeginFrame(session,&b),"begin frame"))return false;
        if(previous && frame.predictedDisplayPeriod>0){
            auto steps=(frame.predictedDisplayTime-previous+frame.predictedDisplayPeriod/2)/frame.predictedDisplayPeriod;
            if(steps>1)misses+=unsigned(steps-1);
        }
        previous=frame.predictedDisplayTime;
        begun=true;return true;
    }
    bool end(bool visible){
        if(!begun)return false;
        XrCompositionLayerProjection projection{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        projection.space=local;projection.viewCount=2;projection.views=views;
        auto layer=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection);
        XrFrameEndInfo info{XR_TYPE_FRAME_END_INFO};
        info.displayTime=frame.predictedDisplayTime;info.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        if(visible && frame.shouldRender){info.layerCount=1;info.layers=&layer;}
        begun=false;
        gpu.dx->LockSubmissionQueue();
        auto status=xrEndFrame(session,&info);
        gpu.dx->ReleaseSubmissionQueue();
        if(info.layerCount)displays++;
        return check(status,"end frame");
    }
    bool locate(){
        using namespace sgmath;
        XrViewLocateInfo info{XR_TYPE_VIEW_LOCATE_INFO};
        info.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        info.displayTime=frame.predictedDisplayTime;info.space=local;
        XrViewState vs{XR_TYPE_VIEW_STATE};uint32_t n=0;
        XrView view[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};
        constexpr auto valid=XR_VIEW_STATE_POSITION_VALID_BIT|XR_VIEW_STATE_ORIENTATION_VALID_BIT;
        if(!check(xrLocateViews(session,&info,&vs,2,&n,view),"views") || n!=2 ||
           (vs.viewStateFlags&valid)!=valid)return false;
        auto pos=[](const XrPosef& p){return Vec{p.position.x,p.position.y,p.position.z};};
        auto rot=[](const XrPosef& p){auto q=p.orientation;return Rotation{{q.x,q.y,q.z},q.w};};
        if(center || pad::center || (recenterAt && frame.predictedDisplayTime>=recenterAt)){
            Vec f=rot(view[0].pose).rotate({0,0,-1})+rot(view[1].pose).rotate({0,0,-1});
            if(std::hypot(f.x,f.z)<.01f)return false;
            float angle=.5f*std::atan2(f.x,-f.z);
            inverse={{0,std::sin(angle),0},std::cos(angle)};
#if defined(GRIDRUNNER_REV) || defined(SG_VR)
            pad::center=true; // Discard the old hand target on any tracking-origin change.
#endif
            anchor=(pos(view[0].pose)+pos(view[1].pose))*.5f;
            center=false;recenterAt=0;
            Log("OpenXR center %.3f %.3f %.3f\n",anchor.x,anchor.y,anchor.z);
        }
        for(int i=0;i<2;i++){
            auto& v=view[i];auto q=rot(v.pose);
            auto axis=[&](Vec u){return inverse.rotate(q.rotate(u));};
            eyes[i]={inverse.rotate(pos(v.pose)-anchor),axis({1,0,0}),axis({0,1,0}),axis({0,0,-1}),
                std::tan(v.fov.angleLeft),std::tan(v.fov.angleRight),
                std::tan(v.fov.angleDown),std::tan(v.fov.angleUp)};
            if(!displays)Log("eye %d fov %.3f %.3f %.3f %.3f\n",i,v.fov.angleLeft,v.fov.angleRight,v.fov.angleUp,v.fov.angleDown);
            views[i].pose=v.pose;views[i].fov=v.fov;
        }
        return true;
    }
    bool deliver(){
        VkImage dst[2]{};
        VkImageLayout final[2]={VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
        XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
        wi.timeout=XR_INFINITE_DURATION;
        XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        unsigned ready=0;
        for(;ready<2;ready++){
            uint32_t index=0;
            if(!check(xrAcquireSwapchainImage(chain[ready],&ai,&index),"acquire") ||
               !check(xrWaitSwapchainImage(chain[ready],&wi),"wait image"))break;
            dst[ready]=images[ready][index].image;
        }
        bool ok=ready==2 && gpu.copy(dst,final);
        for(unsigned i=0;i<ready;i++)ok=check(xrReleaseSwapchainImage(chain[i],&ri),"release") && ok;
        return ok;
    }
};
Session xr;

bool initialize(){return gpu.init() && xr.init();}
void stop(){
    pad::live={};
    if(xr.begun)xr.end(false);
    for(auto& s:gpu.slots)gpu.drain(s);
    for(auto c:xr.chain)if(c)xrDestroySwapchain(c);
#ifdef GRIDRUNNER_REV
    if(xr.controls.deck.pointerSpace)xrDestroySpace(xr.controls.deck.pointerSpace);
#elif defined(SG_VR)
    if(xr.controls.pointerSpace)xrDestroySpace(xr.controls.pointerSpace);
#endif
    if(xr.local)xrDestroySpace(xr.local);
    if(xr.session)xrDestroySession(xr.session);
    if(xr.controls.set)xrDestroyActionSet(xr.controls.set);
    if(xr.instance)xrDestroyInstance(xr.instance);
    xr=Session{};
    gpu.shutdown();
}
bool start(){
    pad::live={};
    if(xr.failed || !xr.events() || !xr.wait())return false;
    xr.controls.sync(xr.instance,xr.session,xr.state==XR_SESSION_STATE_FOCUSED);
    if(!xr.frame.shouldRender || !xr.locate()){xr.end(false);return false;}
    return true;
}
void submit(){
    bool sent=xr.deliver();
    if(!xr.end(sent) || !sent){xr.failed=true;return;}
    if(frames%120==0)xr.sample();
    if(frames%120==0)Log("XR tick %u submitted %u period %.3f ms\n",frames,xr.displays,
                         double(xr.frame.predictedDisplayPeriod)/1e6);
    // The game advances at 60 Hz. Re-submit the last released pair with its
    // original poses for intervening scans. Never tick simulation or VLM twice.
    auto period=xr.frame.predictedDisplayPeriod;
    if(period<=0)return;
    double ratio=1e9/(60.*double(period));
    if(ratio<1 || ratio>3)return;
    xr.extra+=ratio-1;
    while(xr.extra>=.9999 && xr.events()){
        xr.extra-=1;
        if(!xr.wait() || !xr.end(true))break;
    }
}
