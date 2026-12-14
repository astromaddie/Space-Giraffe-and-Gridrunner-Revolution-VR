// Extra actions for Gridrunner. Preserve both sticks if the runtime has
// no tracked pointer or does not expose the Frame's D-pad.
struct DeckInput {
    XrAction pointer{},dpad[4]{};
    XrSpace pointerSpace{};
    void create(XrActionSet set){
        const char* names[]={"dpad_up","dpad_down","dpad_left","dpad_right","pointer"};
        const char* labels[]={"D-pad up","D-pad down","D-pad left","D-pad right","Ship pointer"};
        for(int i=0;i<5;i++){
            XrActionCreateInfo a{XR_TYPE_ACTION_CREATE_INFO};
            strcpy(a.actionName,names[i]);strcpy(a.localizedActionName,labels[i]);
            a.actionType=i==4?XR_ACTION_TYPE_POSE_INPUT:XR_ACTION_TYPE_BOOLEAN_INPUT;
            auto& action=i==4?pointer:dpad[i];
            if(XR_FAILED(xrCreateAction(set,&a,&action)))action=XR_NULL_HANDLE;
        }
    }
    XrResult suggest(XrInstance instance,XrInteractionProfileSuggestedBinding& info,bool frame){
        XrActionSuggestedBinding bindings[16]{};
        auto base=info.countSuggestedBindings;
        if(base+5>16)return xrSuggestInteractionProfileBindings(instance,&info);
        std::copy_n(info.suggestedBindings,base,bindings);
        auto extra=info;
        extra.suggestedBindings=bindings;
        auto add=[&](XrAction action,const char* path){
            auto& b=bindings[extra.countSuggestedBindings];
            b.action=action;
            if(action && XR_SUCCEEDED(xrStringToPath(instance,path,&b.binding)))++extra.countSuggestedBindings;
        };
        add(pointer,"/user/hand/right/input/aim/pose");
        auto withRay=extra.countSuggestedBindings;
        if(frame){
            add(dpad[0],"/user/hand/left/input/dpad_up/click");
            add(dpad[1],"/user/hand/left/input/dpad_down/click");
            add(dpad[2],"/user/hand/left/input/dpad_left/click");
            add(dpad[3],"/user/hand/left/input/dpad_right/click");
        }
        auto result=xrSuggestInteractionProfileBindings(instance,&extra);
        if(XR_FAILED(result) && extra.countSuggestedBindings>withRay){
            extra.countSuggestedBindings=withRay;
            result=xrSuggestInteractionProfileBindings(instance,&extra);
        }
        if(XR_FAILED(result) && extra.countSuggestedBindings>base){
            extra.countSuggestedBindings=base;
            result=xrSuggestInteractionProfileBindings(instance,&extra);
        }
        if(frame)Log("Frame bindings pointer %d D-pad %u\n",int(extra.countSuggestedBindings>base && withRay>base),
                     extra.countSuggestedBindings>withRay?extra.countSuggestedBindings-withRay:0u);
        return result;
    }
    void attach(XrSession session){
        if(pointer){
            XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            space.action=pointer;space.poseInActionSpace.orientation.w=1;
            if(XR_FAILED(xrCreateActionSpace(session,&space,&pointerSpace)))pointerSpace=XR_NULL_HANDLE;
        }
        Log("Ship pointer action space %s\n",pointerSpace?"ready":"unavailable");
    }
    bool arrows(XrSession session,pad::State& input){
        bool down[4]{};
        for(int i=0;i<4;i++){
            if(!dpad[i])continue;
            XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
            get.action=dpad[i];
            XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN};
            down[i]=XR_SUCCEEDED(xrGetActionStateBoolean(session,&get,&b)) && b.isActive && b.currentState;
        }
        return grjoy::arrows(input.axis,down);
    }
};
