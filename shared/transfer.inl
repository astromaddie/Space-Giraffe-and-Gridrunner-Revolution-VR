// One GPU copy per eye. No host-visible pixels or queue-wide idle waits.
struct Transfer {
    InteropDevice* dx=nullptr;
    VkQueue queue{};
    XrGraphicsBindingVulkanKHR binding{XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR};
    VkCommandPool pool{};
    struct Slot { VkCommandBuffer cmd{}; VkFence fence{}; bool busy=false; };
    Slot slots[3];
    unsigned next=0;
    VkImage src{};
    VkImageLayout layout{};
#define VK_FUNCS(F) F(CreateCommandPool) F(DestroyCommandPool) F(AllocateCommandBuffers) \
    F(BeginCommandBuffer) F(EndCommandBuffer) F(ResetCommandBuffer) F(CmdPipelineBarrier) \
    F(CmdCopyImage) F(QueueSubmit) F(CreateFence) F(DestroyFence) F(ResetFences) F(WaitForFences)
#define DECLARE(name) PFN_vk##name name{};
    VK_FUNCS(DECLARE)
#undef DECLARE
    bool ok(VkResult result){
        if(result==VK_SUCCESS)return true;
        Log("Vulkan error %d at %u\n",int(result),frames);return false;
    }
    bool init(){
        if(FAILED(game->QueryInterface(IID_PPV_ARGS(&dx)))){
            Log("DXVK D3D9 interop unavailable\n");return false;
        }
        dx->GetVulkanHandles(&binding.instance,&binding.physicalDevice,&binding.device);
        dx->GetSubmissionQueue(&queue,&binding.queueIndex,&binding.queueFamilyIndex);
        // DXVK loads winevulkan directly under Proton. Resolve from the
        // same module that owns its dispatchable handles.
        auto module=GetModuleHandleW(L"winevulkan.dll");
        if(!module)module=GetModuleHandleW(L"vulkan-1.dll");
        auto get=reinterpret_cast<PFN_vkGetDeviceProcAddr>(GetProcAddress(module,"vkGetDeviceProcAddr"));
        if(!get){Log("No Vulkan dispatch from %p\n",module);return false;}
        auto dev=binding.device;
#define RESOLVE(name) name=reinterpret_cast<PFN_vk##name>(get(dev,"vk" #name));if(!name){Log("Missing vk" #name "\n");return false;}
        VK_FUNCS(RESOLVE)
#undef RESOLVE
#undef VK_FUNCS
        VkCommandPoolCreateInfo info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        info.queueFamilyIndex=binding.queueFamilyIndex;info.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        if(!ok(CreateCommandPool(dev,&info,nullptr,&pool)))return false;
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ai.commandPool=pool;ai.commandBufferCount=1;
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        for(auto& slot:slots){
            if(!ok(AllocateCommandBuffers(dev,&ai,&slot.cmd)) || !ok(CreateFence(dev,&fi,nullptr,&slot.fence)))return false;
        }
        Log("DXVK queue family %u index %u\n",binding.queueFamilyIndex,binding.queueIndex);
        return true;
    }
    bool drain(Slot& slot){
        if(slot.busy && !ok(WaitForFences(binding.device,1,&slot.fence,VK_TRUE,UINT64_MAX)))return false;
        slot.busy=false;return true;
    }
    void shutdown(){
        for(auto& s:slots){
            drain(s);
            if(s.fence)DestroyFence(binding.device,s.fence,nullptr);
        }
        if(pool)DestroyCommandPool(binding.device,pool,nullptr);
        release(dx);*this=Transfer{};
    }
    bool copy(const VkImage dst[2],const VkImageLayout final[2]){
        dx->FlushRenderingCommands();
        if(!src){
            InteropTexture* interop=nullptr;
            if(!checked(stereo->QueryInterface(IID_PPV_ARGS(&interop))))return false;
            VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
            bool success=checked(interop->GetVulkanImageInfo(&src,&layout,&ci));
            release(interop);
            Log("DXVK texture %ux%u format %d layout %d\n",ci.extent.width,ci.extent.height,ci.format,layout);
            if(!success || !src || !(ci.usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT) ||
                ci.format!=(format==D3DFMT_A8R8G8B8?VK_FORMAT_B8G8R8A8_UNORM:VK_FORMAT_R8G8B8A8_UNORM))return false;
        }
        auto& slot=slots[next++%3];
        if(!drain(slot) || !ok(ResetFences(binding.device,1,&slot.fence)))return false;
        VkCommandBuffer cmd=slot.cmd;
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if(!ok(ResetCommandBuffer(cmd,0)) || !ok(BeginCommandBuffer(cmd,&begin)))return false;
        VkImageMemoryBarrier barriers[3]{};
        for(unsigned i=0;i<3;i++){
            auto& b=barriers[i];
            b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            b.image=i?dst[i-1]:src;
            b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            b.oldLayout=i?VK_IMAGE_LAYOUT_UNDEFINED:layout;
            b.newLayout=i?VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            b.srcAccessMask=i?0:VK_ACCESS_MEMORY_WRITE_BIT;
            b.dstAccessMask=i?VK_ACCESS_TRANSFER_WRITE_BIT:VK_ACCESS_TRANSFER_READ_BIT;
            b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        }
        CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,
                           0,nullptr,0,nullptr,3,barriers);
        for(unsigned i=0;i<2;i++){
            VkImageCopy region{};
            region.srcOffset.x=int32_t(i*size);
            region.srcSubresource=region.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            region.extent={size,size,1};
            CmdCopyImage(cmd,src,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,dst[i],
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
        }
        for(unsigned i=0;i<3;i++){
            auto& b=barriers[i];
            b.oldLayout=b.newLayout;
            b.newLayout=i?final[i-1]:layout;
            b.srcAccessMask=b.dstAccessMask;
            b.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT;
        }
        CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,
                           0,nullptr,0,nullptr,3,barriers);
        if(!ok(EndCommandBuffer(cmd)))return false;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;
        dx->LockSubmissionQueue();
        auto status=QueueSubmit(queue,1,&submit,slot.fence);
        dx->ReleaseSubmissionQueue();
        slot.busy=ok(status);
        return slot.busy;
    }
};
Transfer gpu;
