#ifndef AMIGAVK_H
#define AMIGAVK_H

/* AmigaVK 0.1 -- deliberately small and non-conformant.  Include after vulkan.h. */
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif
#define AMIGAVK_VERSION_MAJOR 0
#define AMIGAVK_VERSION_MINOR 1
#define AMIGAVK_VERSION_PATCH 0
#define VK_AMIGAVK_AMIGA_SURFACE_EXTENSION_NAME "VK_AMIGAVK_amiga_surface"
#define VK_AMIGAVK_SPEC_VERSION 1
VK_DEFINE_NON_DISPATCHABLE_HANDLE(VkSurfaceAMIGAVK)
typedef enum VkAmigaBackendAMIGAVK {
    VK_AMIGA_BACKEND_AUTO_AMIGAVK = 0,
    VK_AMIGA_BACKEND_AGA_AMIGAVK = 1,
    VK_AMIGA_BACKEND_RTG_AMIGAVK = 2,
    VK_AMIGA_BACKEND_HEADLESS_AMIGAVK = 3
} VkAmigaBackendAMIGAVK;
#define VK_STRUCTURE_TYPE_AMIGA_SURFACE_CREATE_INFO_AMIGAVK ((VkStructureType)1000476000)
#define VK_STRUCTURE_TYPE_AMIGA_PIPELINE_CREATE_INFO_AMIGAVK ((VkStructureType)1000476001)
typedef struct VkAmigaSurfaceCreateInfoAMIGAVK {
    VkStructureType sType;
    const void *pNext;
    VkAmigaBackendAMIGAVK backend;
    uint32_t width;
    uint32_t height;
    const char *pTitle;
} VkAmigaSurfaceCreateInfoAMIGAVK;
typedef struct VkAmigaPipelineCreateInfoAMIGAVK {
    VkStructureType sType;
    const void *pNext;
    VkPrimitiveTopology topology;
    VkCullModeFlags cullMode;
    VkFrontFace frontFace;
} VkAmigaPipelineCreateInfoAMIGAVK;
VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaSurfaceAMIGAVK(VkInstance, const VkAmigaSurfaceCreateInfoAMIGAVK *, const VkAllocationCallbacks *, VkSurfaceAMIGAVK *);
VKAPI_ATTR void VKAPI_CALL vkDestroyAmigaSurfaceAMIGAVK(VkInstance, VkSurfaceAMIGAVK, const VkAllocationCallbacks *);
VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaPipelineAMIGAVK(VkDevice, const VkAmigaPipelineCreateInfoAMIGAVK *, const VkAllocationCallbacks *, VkPipeline *);
VKAPI_ATTR void VKAPI_CALL vkCmdBindAmigaSurfaceAMIGAVK(VkCommandBuffer, VkSurfaceAMIGAVK);
VKAPI_ATTR void VKAPI_CALL vkCmdClearAmigaSurfaceAMIGAVK(VkCommandBuffer, const VkClearColorValue *);
VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentAmIGAVK(VkQueue, VkSurfaceAMIGAVK);
VKAPI_ATTR VkBool32 VKAPI_CALL vkAmigaSurfaceShouldCloseAMIGAVK(VkSurfaceAMIGAVK);
VKAPI_ATTR VkResult VKAPI_CALL vkGetAmigaSurfaceSizeAMIGAVK(VkSurfaceAMIGAVK, uint32_t *, uint32_t *);
VKAPI_ATTR VkResult VKAPI_CALL vkReadAmigaSurfaceAMIGAVK(VkSurfaceAMIGAVK, uint32_t *, size_t);
VKAPI_ATTR const char *VKAPI_CALL vkGetAmigaLastErrorAMIGAVK(void);
#ifdef __cplusplus
}
#endif
#endif
