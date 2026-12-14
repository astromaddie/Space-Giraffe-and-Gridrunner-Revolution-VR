struct Controls {
    enum {A,B,X,Y,Left,Right,Center,Menu,Stick,Aim,Count};
    XrActionSet set{};
    XrAction actions[Count]{};
#ifdef SG_VR
    XrAction pointer{};
    XrSpace pointerSpace{};
#endif
#ifdef GRIDRUNNER_REV
    DeckInput deck;
#endif
    bool neutral=false,reported=false;
    bool attach(XrInstance instance,XrSession session,bool frame){
        const char* names[]={"a","b","x","y","left_trigger","right_trigger","recenter","menu","move","aim"};
        const char* labels[]={"A","B","X","Y","Left trigger","Right trigger","Recenter","Menu","Left stick","Right stick"};
        XrActionSetCreateInfo si{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy(si.actionSetName,"game");strcpy(si.localizedActionSetName,"Game");
        if(XR_FAILED(xrCreateActionSet(instance,&si,&set)))return false;
        for(int i=0;i<Count;i++){
            XrActionCreateInfo a{XR_TYPE_ACTION_CREATE_INFO};
            strcpy(a.actionName,names[i]);strcpy(a.localizedActionName,labels[i]);
            a.actionType=i>=Stick?XR_ACTION_TYPE_VECTOR2F_INPUT:XR_ACTION_TYPE_BOOLEAN_INPUT;
            if(XR_FAILED(xrCreateAction(set,&a,&actions[i])))return false;
        }
#ifdef GRIDRUNNER_REV
        deck.create(set);
#elif defined(SG_VR)
        XrActionCreateInfo pose{XR_TYPE_ACTION_CREATE_INFO};
        strcpy(pose.actionName,"pointer");strcpy(pose.localizedActionName,"Web pointer");
        pose.actionType=XR_ACTION_TYPE_POSE_INPUT;
        if(XR_FAILED(xrCreateAction(set,&pose,&pointer)))pointer=XR_NULL_HANDLE;
#endif
        auto suggest=[&](const char* profile,const char* x,const char* y,const char* center,const char* menu){
            const char* paths[]={"right/input/a/click","right/input/b/click",x,y,
                "left/input/trigger/value","right/input/trigger/value",center,menu,
                "left/input/thumbstick","right/input/thumbstick"};
            XrInteractionProfileSuggestedBinding info{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            if(XR_FAILED(xrStringToPath(instance,profile,&info.interactionProfile)))return false;
            XrActionSuggestedBinding bindings[Count+1]{};
            for(int i=0;i<Count;i++){
                bindings[i].action=actions[i];
                auto path=std::string("/user/hand/")+paths[i];
                if(XR_FAILED(xrStringToPath(instance,path.c_str(),&bindings[i].binding)))return false;
            }
            info.countSuggestedBindings=Count;info.suggestedBindings=bindings;
#ifdef GRIDRUNNER_REV
            auto result=deck.suggest(instance,info,!strcmp(profile,"/interaction_profiles/valve/frame_controller_valve"));
#else
#ifdef SG_VR
            if(pointer && XR_SUCCEEDED(xrStringToPath(instance,"/user/hand/right/input/aim/pose",
                                                       &bindings[Count].binding))){
                bindings[Count].action=pointer;
                ++info.countSuggestedBindings;
            }
#endif
            auto result=xrSuggestInteractionProfileBindings(instance,&info);
#ifdef SG_VR
            if(XR_FAILED(result) && info.countSuggestedBindings>Count){
                info.countSuggestedBindings=Count;
                result=xrSuggestInteractionProfileBindings(instance,&info);
            }
            Log("Web pointer binding %d\n",int(XR_SUCCEEDED(result) && info.countSuggestedBindings>Count));
#endif
#endif
            Log("bindings %s result %d\n",profile,int(result));
            return XR_SUCCEEDED(result);
        };
        bool bound=false;
        if(frame)bound=suggest("/interaction_profiles/valve/frame_controller_valve",
            "right/input/x/click","right/input/y/click","left/input/view/click","right/input/menu/click");
        bound|=suggest("/interaction_profiles/valve/index_controller",
            "left/input/a/click","left/input/b/click","left/input/thumbstick/click","right/input/thumbstick/click");
        bound|=suggest("/interaction_profiles/oculus/touch_controller",
            "left/input/x/click","left/input/y/click","left/input/thumbstick/click","right/input/thumbstick/click");
        XrSessionActionSetsAttachInfo info{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        info.countActionSets=1;info.actionSets=&set;
        if(!bound || XR_FAILED(xrAttachSessionActionSets(session,&info)))return false;
#ifdef GRIDRUNNER_REV
        deck.attach(session);
#elif defined(SG_VR)
        if(pointer){
            XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            space.action=pointer;space.poseInActionSpace.orientation.w=1;
            if(XR_FAILED(xrCreateActionSpace(session,&space,&pointerSpace)))pointerSpace=XR_NULL_HANDLE;
        }
        Log("Web pointer action space %s\n",pointerSpace?"ready":"unavailable");
#endif
        return true;
    }
    void sync(XrInstance instance,XrSession session,bool focused){
        pad::live={};pad::center=false;
        XrActiveActionSet activeSet{set,XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.activeActionSets=&activeSet;sync.countActiveActionSets=1;
        if(!focused || xrSyncActions(session,&sync)!=XR_SUCCESS){neutral=false;return;}
        if(!reported){
            XrPath hand{};
            XrInteractionProfileState profile{XR_TYPE_INTERACTION_PROFILE_STATE};
            char name[XR_MAX_PATH_LENGTH]{};uint32_t count;
            if(XR_SUCCEEDED(xrStringToPath(instance,"/user/hand/right",&hand)) &&
               XR_SUCCEEDED(xrGetCurrentInteractionProfile(session,hand,&profile)) && profile.interactionProfile &&
               XR_SUCCEEDED(xrPathToString(instance,profile.interactionProfile,sizeof name,&count,name))){
                Log("input profile %s\n",name);reported=true;
            }
        }
        pad::State next{};
        bool held=false;
        XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
        for(int i=0;i<Stick;i++){
            get.action=actions[i];
            XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
            if(XR_SUCCEEDED(xrGetActionStateBoolean(session,&get,&state)) && state.isActive && state.currentState){
                held=true;
                if(i==Center)pad::center=neutral && state.changedSinceLastSync;
                else next.button[i]=true;
            }
        }
        for(int i=Stick;i<=Aim;i++){
            get.action=actions[i];
            XrActionStateVector2f axis{XR_TYPE_ACTION_STATE_VECTOR2F};
            if(XR_FAILED(xrGetActionStateVector2f(session,&get,&axis)) || !axis.isActive)continue;
            float x=axis.currentState.x,y=axis.currentState.y;
            float len=std::hypot(x,y);
            if(len<=.18f)continue;
            float k=(len>1?1:(len-.18f)/.82f)/len;
            next.axis[2*(i-Stick)]=x*k;next.axis[2*(i-Stick)+1]=-y*k;
            held=true;
        }
#ifdef GRIDRUNNER_REV
        held|=deck.arrows(session,next);
#endif
        neutral|=!held;
        if(neutral)pad::live=next;
    }
};
