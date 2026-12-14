#pragma once
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#define XR_USE_GRAPHICS_API_VULKAN
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

// Public COM interface prefixes from DXVK src/d3d9/d3d9_interfaces.h.
// Only the methods used here are declared. DXVK owns the queue and images.
struct __declspec(uuid("d56344f5-8d35-46fd-806d-94c351b472c1")) InteropTexture : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetVulkanImageInfo(VkImage*,VkImageLayout*,VkImageCreateInfo*)=0;
};
struct __declspec(uuid("2eaa4b89-0107-4bdb-87f7-0f541c493ce0")) InteropDevice : IUnknown {
    virtual void STDMETHODCALLTYPE GetVulkanHandles(VkInstance*,VkPhysicalDevice*,VkDevice*)=0;
    virtual void STDMETHODCALLTYPE GetSubmissionQueue(VkQueue*,uint32_t*,uint32_t*)=0;
    virtual void STDMETHODCALLTYPE TransitionTextureLayout(InteropTexture*,const VkImageSubresourceRange*,
                                                          VkImageLayout,VkImageLayout)=0;
    virtual void STDMETHODCALLTYPE FlushRenderingCommands()=0;
    virtual void STDMETHODCALLTYPE LockSubmissionQueue()=0;
    virtual void STDMETHODCALLTYPE ReleaseSubmissionQueue()=0;
};
