// The renderer reaches Vulkan through this table, not through the system library's names. That makes the driver exchangeable:
// vkr_init fills the table from whichever Vulkan library it is given (see VkrConfig::vulkan), the system's own by default.
// Made by hand from the functions vkr.cpp calls; a new call needs a line here.
#pragma once
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#define VKFN_CORE(X) X(vkAcquireNextImageKHR) X(vkAllocateCommandBuffers) X(vkAllocateDescriptorSets) X(vkAllocateMemory) X(vkBeginCommandBuffer) X(vkBindBufferMemory) X(vkBindImageMemory) X(vkCmdBeginQuery) X(vkCmdBeginRenderPass) X(vkCmdBindDescriptorSets) X(vkCmdBindIndexBuffer) X(vkCmdBindPipeline) X(vkCmdBindVertexBuffers) X(vkCmdBlitImage) X(vkCmdClearAttachments) X(vkCmdClearColorImage) X(vkCmdClearDepthStencilImage) X(vkCmdCopyBufferToImage) X(vkCmdCopyImage) X(vkCmdCopyImageToBuffer) X(vkCmdDraw) X(vkCmdDrawIndexed) X(vkCmdEndQuery) X(vkCmdEndRenderPass) X(vkCmdPipelineBarrier) X(vkCmdPushConstants) X(vkCmdResetQueryPool) X(vkCmdSetBlendConstants) X(vkCmdSetScissor) X(vkCmdSetStencilReference) X(vkCmdSetViewport) X(vkCmdWriteTimestamp) X(vkCreateBuffer) X(vkCreateCommandPool) X(vkCreateDescriptorPool) X(vkCreateDescriptorSetLayout) X(vkCreateDevice) X(vkCreateFence) X(vkCreateFramebuffer) X(vkCreateGraphicsPipelines) X(vkCreateImage) X(vkCreateImageView) X(vkCreateInstance) X(vkCreatePipelineCache) X(vkCreatePipelineLayout) X(vkCreateQueryPool) X(vkCreateRenderPass) X(vkCreateSampler) X(vkCreateSemaphore) X(vkCreateShaderModule) X(vkCreateSwapchainKHR) X(vkDestroyFramebuffer) X(vkDestroyImage) X(vkDestroyImageView) X(vkDestroySemaphore) X(vkDestroyShaderModule) X(vkDestroySurfaceKHR) X(vkDestroySwapchainKHR) X(vkEndCommandBuffer) X(vkEnumerateDeviceExtensionProperties) X(vkEnumeratePhysicalDevices) X(vkFreeCommandBuffers) X(vkFreeDescriptorSets) X(vkFreeMemory) X(vkGetBufferMemoryRequirements) X(vkGetDeviceProcAddr) X(vkGetDeviceQueue) X(vkGetImageMemoryRequirements) X(vkGetInstanceProcAddr) X(vkGetPhysicalDeviceFeatures) X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceProperties2) X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR) X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPipelineCacheData) X(vkGetQueryPoolResults) X(vkGetRenderAreaGranularity) X(vkGetSwapchainImagesKHR) X(vkMapMemory) X(vkQueuePresentKHR) X(vkQueueSubmit) X(vkQueueWaitIdle) X(vkResetCommandPool) X(vkResetFences) X(vkUpdateDescriptorSets) X(vkWaitForFences)
#ifdef __ANDROID__
#define VKFN(X) VKFN_CORE(X) X(vkCreateAndroidSurfaceKHR)
#else
#define VKFN(X) VKFN_CORE(X)
#endif
#define VKFN_DECL(n) inline PFN_##n p_##n;
VKFN(VKFN_DECL)
#undef VKFN_DECL
/** get(name): the address of a Vulkan function in the library, or null. Returns the name of a function that is missing, or null if all are there. */
template<class G> inline const char* vkfnLoad(G get) { const char* bad = 0;
#define VKFN_LOAD(n) if (!(p_##n = (PFN_##n)get(#n))) bad = #n;
  VKFN(VKFN_LOAD)
#undef VKFN_LOAD
  return bad; }
#define vkAcquireNextImageKHR p_vkAcquireNextImageKHR
#define vkAllocateCommandBuffers p_vkAllocateCommandBuffers
#define vkAllocateDescriptorSets p_vkAllocateDescriptorSets
#define vkAllocateMemory p_vkAllocateMemory
#define vkBeginCommandBuffer p_vkBeginCommandBuffer
#define vkBindBufferMemory p_vkBindBufferMemory
#define vkBindImageMemory p_vkBindImageMemory
#define vkCmdBeginQuery p_vkCmdBeginQuery
#define vkCmdBeginRenderPass p_vkCmdBeginRenderPass
#define vkCmdBindDescriptorSets p_vkCmdBindDescriptorSets
#define vkCmdBindIndexBuffer p_vkCmdBindIndexBuffer
#define vkCmdBindPipeline p_vkCmdBindPipeline
#define vkCmdBindVertexBuffers p_vkCmdBindVertexBuffers
#define vkCmdBlitImage p_vkCmdBlitImage
#define vkCmdClearAttachments p_vkCmdClearAttachments
#define vkCmdClearColorImage p_vkCmdClearColorImage
#define vkCmdClearDepthStencilImage p_vkCmdClearDepthStencilImage
#define vkCmdCopyBufferToImage p_vkCmdCopyBufferToImage
#define vkCmdCopyImage p_vkCmdCopyImage
#define vkCmdCopyImageToBuffer p_vkCmdCopyImageToBuffer
#define vkCmdDraw p_vkCmdDraw
#define vkCmdDrawIndexed p_vkCmdDrawIndexed
#define vkCmdEndQuery p_vkCmdEndQuery
#define vkCmdEndRenderPass p_vkCmdEndRenderPass
#define vkCmdPipelineBarrier p_vkCmdPipelineBarrier
#define vkCmdPushConstants p_vkCmdPushConstants
#define vkCmdResetQueryPool p_vkCmdResetQueryPool
#define vkCmdSetBlendConstants p_vkCmdSetBlendConstants
#define vkCmdSetScissor p_vkCmdSetScissor
#define vkCmdSetStencilReference p_vkCmdSetStencilReference
#define vkCmdSetViewport p_vkCmdSetViewport
#define vkCmdWriteTimestamp p_vkCmdWriteTimestamp
#define vkCreateAndroidSurfaceKHR p_vkCreateAndroidSurfaceKHR
#define vkCreateBuffer p_vkCreateBuffer
#define vkCreateCommandPool p_vkCreateCommandPool
#define vkCreateDescriptorPool p_vkCreateDescriptorPool
#define vkCreateDescriptorSetLayout p_vkCreateDescriptorSetLayout
#define vkCreateDevice p_vkCreateDevice
#define vkCreateFence p_vkCreateFence
#define vkCreateFramebuffer p_vkCreateFramebuffer
#define vkCreateGraphicsPipelines p_vkCreateGraphicsPipelines
#define vkCreateImage p_vkCreateImage
#define vkCreateImageView p_vkCreateImageView
#define vkCreateInstance p_vkCreateInstance
#define vkCreatePipelineCache p_vkCreatePipelineCache
#define vkCreatePipelineLayout p_vkCreatePipelineLayout
#define vkCreateQueryPool p_vkCreateQueryPool
#define vkCreateRenderPass p_vkCreateRenderPass
#define vkCreateSampler p_vkCreateSampler
#define vkCreateSemaphore p_vkCreateSemaphore
#define vkCreateShaderModule p_vkCreateShaderModule
#define vkCreateSwapchainKHR p_vkCreateSwapchainKHR
#define vkDestroyFramebuffer p_vkDestroyFramebuffer
#define vkDestroyImage p_vkDestroyImage
#define vkDestroyImageView p_vkDestroyImageView
#define vkDestroySemaphore p_vkDestroySemaphore
#define vkDestroyShaderModule p_vkDestroyShaderModule
#define vkDestroySurfaceKHR p_vkDestroySurfaceKHR
#define vkDestroySwapchainKHR p_vkDestroySwapchainKHR
#define vkEndCommandBuffer p_vkEndCommandBuffer
#define vkEnumerateDeviceExtensionProperties p_vkEnumerateDeviceExtensionProperties
#define vkEnumeratePhysicalDevices p_vkEnumeratePhysicalDevices
#define vkFreeCommandBuffers p_vkFreeCommandBuffers
#define vkFreeDescriptorSets p_vkFreeDescriptorSets
#define vkFreeMemory p_vkFreeMemory
#define vkGetBufferMemoryRequirements p_vkGetBufferMemoryRequirements
#define vkGetDeviceProcAddr p_vkGetDeviceProcAddr
#define vkGetDeviceQueue p_vkGetDeviceQueue
#define vkGetImageMemoryRequirements p_vkGetImageMemoryRequirements
#define vkGetInstanceProcAddr p_vkGetInstanceProcAddr
#define vkGetPhysicalDeviceFeatures p_vkGetPhysicalDeviceFeatures
#define vkGetPhysicalDeviceFeatures2 p_vkGetPhysicalDeviceFeatures2
#define vkGetPhysicalDeviceMemoryProperties p_vkGetPhysicalDeviceMemoryProperties
#define vkGetPhysicalDeviceProperties p_vkGetPhysicalDeviceProperties
#define vkGetPhysicalDeviceProperties2 p_vkGetPhysicalDeviceProperties2
#define vkGetPhysicalDeviceQueueFamilyProperties p_vkGetPhysicalDeviceQueueFamilyProperties
#define vkGetPhysicalDeviceSurfaceCapabilitiesKHR p_vkGetPhysicalDeviceSurfaceCapabilitiesKHR
#define vkGetPhysicalDeviceSurfaceFormatsKHR p_vkGetPhysicalDeviceSurfaceFormatsKHR
#define vkGetPhysicalDeviceSurfaceSupportKHR p_vkGetPhysicalDeviceSurfaceSupportKHR
#define vkGetPipelineCacheData p_vkGetPipelineCacheData
#define vkGetQueryPoolResults p_vkGetQueryPoolResults
#define vkGetRenderAreaGranularity p_vkGetRenderAreaGranularity
#define vkGetSwapchainImagesKHR p_vkGetSwapchainImagesKHR
#define vkMapMemory p_vkMapMemory
#define vkQueuePresentKHR p_vkQueuePresentKHR
#define vkQueueSubmit p_vkQueueSubmit
#define vkQueueWaitIdle p_vkQueueWaitIdle
#define vkResetCommandPool p_vkResetCommandPool
#define vkResetFences p_vkResetFences
#define vkUpdateDescriptorSets p_vkUpdateDescriptorSets
#define vkWaitForFences p_vkWaitForFences
