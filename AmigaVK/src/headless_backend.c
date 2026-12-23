#include "internal.h"

/* Host/headless backend used by the regression test and by renderer ports. */
static VkResult avkHeadlessPresent(AVKSurface *surface)
{
    (void)surface;
    return VK_SUCCESS;
}

VkResult avkPlatformCreateSurface(AVKSurface *surface,
                                  const VkAmigaSurfaceCreateInfoAMIGAVK *info)
{
    if (info->pNext) {
        avkSetError("surface pNext chains are not supported");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
    if (surface->backend == VK_AMIGA_BACKEND_AUTO_AMIGAVK) {
        surface->backend = VK_AMIGA_BACKEND_HEADLESS_AMIGAVK;
    }
    if (surface->backend != VK_AMIGA_BACKEND_HEADLESS_AMIGAVK) {
        avkSetError("this build contains only the headless backend");
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (surface->width == 0) surface->width = 64;
    if (surface->height == 0) surface->height = 64;
    surface->present = avkHeadlessPresent;
    return VK_SUCCESS;
}
