#ifndef AMIGAVK_H
#define AMIGAVK_H

/*
 * AmigaVK 0.1 -- a deliberately small, non-conformant Vulkan-style driver.
 * Include this after <vulkan/vulkan.h>.  No Vulkan loader is required.
 */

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

/* Values are in the vendor-extension range and are private to AmigaVK. */
#define VK_STRUCTURE_TYPE_AMIGA_SURFACE_CREATE_INFO_AMIGAVK \
    ((VkStructureType)1000476000)
#define VK_STRUCTURE_TYPE_AMIGA_PIPELINE_CREATE_INFO_AMIGAVK \
    ((VkStructureType)1000476001)

typedef struct VkAmigaSurfaceCreateInfoAMIGAVK {
    VkStructureType sType;
    const void *pNext;
    VkAmigaBackendAMIGAVK backend;
    uint32_t width;       /* Zero selects 320x256 AGA or 640x480 RTG. */
    uint32_t height;
    const char *pTitle;   /* May be NULL. */
} VkAmigaSurfaceCreateInfoAMIGAVK;

/*
 * Built-in pipeline: position (float x,y) + colour (float r,g,b,a),
 * tightly packed, 24 bytes per vertex.  No SPIR-V shader is executed.
 */
typedef struct VkAmigaPipelineCreateInfoAMIGAVK {
    VkStructureType sType;
    const void *pNext;
    VkPrimitiveTopology topology; /* Only VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST. */
    VkCullModeFlags cullMode;     /* NONE, FRONT, or BACK. */
    VkFrontFace frontFace;        /* CCW or CLOCKWISE. */
} VkAmigaPipelineCreateInfoAMIGAVK;

VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaSurfaceAMIGAVK(
    VkInstance instance,
    const VkAmigaSurfaceCreateInfoAMIGAVK *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkSurfaceAMIGAVK *pSurface);

VKAPI_ATTR void VKAPI_CALL vkDestroyAmigaSurfaceAMIGAVK(
    VkInstance instance,
    VkSurfaceAMIGAVK surface,
    const VkAllocationCallbacks *pAllocator);

VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaPipelineAMIGAVK(
    VkDevice device,
    const VkAmigaPipelineCreateInfoAMIGAVK *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkPipeline *pPipeline);

VKAPI_ATTR void VKAPI_CALL vkCmdBindAmigaSurfaceAMIGAVK(
    VkCommandBuffer commandBuffer,
    VkSurfaceAMIGAVK surface);

VKAPI_ATTR void VKAPI_CALL vkCmdClearAmigaSurfaceAMIGAVK(
    VkCommandBuffer commandBuffer,
    const VkClearColorValue *pColour);

VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentAmigaAMIGAVK(
    VkQueue queue,
    VkSurfaceAMIGAVK surface);

VKAPI_ATTR VkBool32 VKAPI_CALL vkAmigaSurfaceShouldCloseAMIGAVK(
    VkSurfaceAMIGAVK surface);

VKAPI_ATTR VkResult VKAPI_CALL vkGetAmigaSurfaceSizeAMIGAVK(
    VkSurfaceAMIGAVK surface,
    uint32_t *pWidth,
    uint32_t *pHeight);

/* Copies 0xAARRGGBB pixels, irrespective of host CPU byte order. */
VKAPI_ATTR VkResult VKAPI_CALL vkReadAmigaSurfaceAMIGAVK(
    VkSurfaceAMIGAVK surface,
    uint32_t *pPixels,
    size_t pixelCount);

/* Diagnostic text for the most recent failed AmigaVK/platform operation. */
VKAPI_ATTR const char *VKAPI_CALL vkGetAmigaLastErrorAMIGAVK(void);

#ifdef __cplusplus
}
#endif

#endif /* AMIGAVK_H */
