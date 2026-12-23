#include "internal.h"

#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "cgx_minimal.h"

#include <stdlib.h>
#include <string.h>

struct IntuitionBase *IntuitionBase = NULL;
struct GfxBase *GfxBase = NULL;
struct Library *CyberGfxBase = NULL;

typedef struct AVKAmigaPlatform {
    struct Screen *screen;
    struct Window *window;
    uint8_t *indexed;
    uint32_t *palette;
    int closeRequested;
} AVKAmigaPlatform;

/* CyberGraphX m68k library calls.  Register assignments and LVOs follow the
 * phase5 CyberGraphX 41.18 SDK and its autodocs. */
static ULONG avkBestCModeIDTagList(struct TagItem *tags)
{
    register ULONG result __asm("d0");
    register void *a6 __asm("a6") = CyberGfxBase;
    register struct TagItem *a0 __asm("a0") = tags;
    __asm volatile ("jsr a6@(-0x3c)"
        : "=r" (result)
        : "r" (a6), "r" (a0)
        : "d1", "a1", "cc", "memory");
    return result;
}

static ULONG avkGetCyberIDAttr(ULONG attribute, ULONG mode)
{
    register ULONG result __asm("d0");
    register void *a6 __asm("a6") = CyberGfxBase;
    register ULONG d0 __asm("d0") = attribute;
    register ULONG d1 __asm("d1") = mode;
    __asm volatile ("jsr a6@(-0x66)"
        : "=r" (result)
        : "r" (a6), "r" (d0), "r" (d1)
        : "a0", "a1", "cc", "memory");
    return result;
}

static ULONG avkWritePixelArray(APTR source, UWORD sourceX, UWORD sourceY,
                                UWORD sourceModulo, struct RastPort *rp,
                                UWORD destX, UWORD destY, UWORD width,
                                UWORD height, UBYTE format)
{
    register ULONG result __asm("d0");
    register void *a6 __asm("a6") = CyberGfxBase;
    register APTR a0 __asm("a0") = source;
    register UWORD d0 __asm("d0") = sourceX;
    register UWORD d1 __asm("d1") = sourceY;
    register UWORD d2 __asm("d2") = sourceModulo;
    register struct RastPort *a1 __asm("a1") = rp;
    register UWORD d3 __asm("d3") = destX;
    register UWORD d4 __asm("d4") = destY;
    register UWORD d5 __asm("d5") = width;
    register UWORD d6 __asm("d6") = height;
    register UBYTE d7 __asm("d7") = format;
    __asm volatile ("jsr a6@(-0x7e)"
        : "=r" (result)
        : "r" (a6), "r" (a0), "r" (d0), "r" (d1), "r" (d2),
          "r" (a1), "r" (d3), "r" (d4), "r" (d5), "r" (d6), "r" (d7)
        : "d1", "a0", "a1", "d2", "d3", "d4", "d5", "d6", "d7",
          "cc", "memory");
    return result;
}

static void avkCloseLibraries(void)
{
    if (CyberGfxBase) {
        CloseLibrary(CyberGfxBase);
        CyberGfxBase = NULL;
    }
    if (IntuitionBase) {
        CloseLibrary((struct Library *)IntuitionBase);
        IntuitionBase = NULL;
    }
    if (GfxBase) {
        CloseLibrary((struct Library *)GfxBase);
        GfxBase = NULL;
    }
}

static int avkOpenLibraries(int needRTG)
{
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 40);
    IntuitionBase = (struct IntuitionBase *)OpenLibrary(
        (CONST_STRPTR)"intuition.library", 39);
    if (!GfxBase || !IntuitionBase) {
        avkSetError("AmigaOS 3.1 graphics.library v40 and intuition.library v39 are required");
        avkCloseLibraries();
        return 0;
    }
    if (needRTG) {
        CyberGfxBase = OpenLibrary((CONST_STRPTR)CYBERGFXNAME, 40);
        if (!CyberGfxBase) {
            avkSetError("RTG requires cybergraphics.library v40 or newer");
            avkCloseLibraries();
            return 0;
        }
    }
    return 1;
}

static int avkOpenWindowAndScreen(AVKSurface *surface, ULONG modeID,
                                  ULONG depth, const char *title)
{
    AVKAmigaPlatform *platform = (AVKAmigaPlatform *)surface->platform;
    if (!title) {
        title = "AmigaVK";
    }
    platform->screen = OpenScreenTags(NULL,
        SA_Width, surface->width,
        SA_Height, surface->height,
        SA_Depth, depth,
        SA_DisplayID, modeID,
        SA_Title, (ULONG)title,
        SA_Quiet, TRUE,
        SA_ShowTitle, FALSE,
        TAG_DONE);
    if (!platform->screen) {
        avkSetError("OpenScreenTags failed for %lux%lu depth %lu",
                    (unsigned long)surface->width,
                    (unsigned long)surface->height,
                    (unsigned long)depth);
        return 0;
    }
    platform->window = OpenWindowTags(NULL,
        WA_Left, 0,
        WA_Top, 0,
        WA_Width, surface->width,
        WA_Height, surface->height,
        WA_CustomScreen, (ULONG)platform->screen,
        WA_Borderless, TRUE,
        WA_Backdrop, TRUE,
        WA_Activate, TRUE,
        WA_RMBTrap, TRUE,
        WA_NoCareRefresh, TRUE,
        WA_IDCMP, IDCMP_RAWKEY | IDCMP_VANILLAKEY | IDCMP_CLOSEWINDOW,
        TAG_DONE);
    if (!platform->window) {
        avkSetError("OpenWindowTags failed");
        return 0;
    }
    return 1;
}

static VkResult avkOpenAGA(AVKSurface *surface,
                           const VkAmigaSurfaceCreateInfoAMIGAVK *info)
{
    AVKAmigaPlatform *platform;
    uint32_t i;
    if (surface->width == 0) surface->width = 320;
    if (surface->height == 0) surface->height = 256;
    if (surface->width != 320 ||
        (surface->height != 256 && surface->height != 200)) {
        avkSetError("AGA supports exactly 320x256 (PAL) or 320x200");
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (!avkOpenLibraries(0)) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    platform = (AVKAmigaPlatform *)calloc(1, sizeof(*platform));
    surface->platform = platform;
    if (!platform) {
        avkCloseLibraries();
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    platform->indexed = (uint8_t *)malloc(surface->width * surface->height);
    platform->palette = (uint32_t *)malloc((256U * 3U + 2U) * sizeof(uint32_t));
    if (!platform->indexed || !platform->palette) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (!avkOpenWindowAndScreen(surface, LORES_KEY, 8, info->pTitle)) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    /* Fixed RGB 3:3:2 palette: bits 7..5 red, 4..2 green, 1..0 blue. */
    platform->palette[0] = 256UL << 16;
    for (i = 0; i < 256; ++i) {
        uint32_t red = (i >> 5) & 7;
        uint32_t green = (i >> 2) & 7;
        uint32_t blue = i & 3;
        platform->palette[1 + i * 3] =
            ((red * 255U + 3U) / 7U) << 24;
        platform->palette[2 + i * 3] =
            ((green * 255U + 3U) / 7U) << 24;
        platform->palette[3 + i * 3] =
            ((blue * 255U + 1U) / 3U) << 24;
    }
    platform->palette[1 + 256 * 3] = 0;
    LoadRGB32(&platform->screen->ViewPort, (ULONG *)platform->palette);
    return VK_SUCCESS;
}

static VkResult avkOpenRTG(AVKSurface *surface,
                           const VkAmigaSurfaceCreateInfoAMIGAVK *info)
{
    AVKAmigaPlatform *platform;
    struct TagItem tags[4];
    ULONG mode;
    ULONG depth;
    ULONG actualWidth;
    ULONG actualHeight;
    if (surface->width == 0) surface->width = 640;
    if (surface->height == 0) surface->height = 480;
    if (surface->width < 320 || surface->height < 200 ||
        surface->width > 4096 || surface->height > 4096 ||
        surface->width > 16383 || surface->height > 65535) {
        avkSetError("RTG dimensions must be at least 320x200 and pitch at most 65535");
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (!avkOpenLibraries(1)) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    tags[0].ti_Tag = CYBRBIDTG_NominalWidth;
    tags[0].ti_Data = surface->width;
    tags[1].ti_Tag = CYBRBIDTG_NominalHeight;
    tags[1].ti_Data = surface->height;
    tags[2].ti_Tag = CYBRBIDTG_Depth;
    tags[2].ti_Data = 32;
    tags[3].ti_Tag = TAG_DONE;
    tags[3].ti_Data = 0;
    mode = avkBestCModeIDTagList(tags);
    if (mode == (ULONG)INVALID_ID) {
        tags[2].ti_Data = 16;
        mode = avkBestCModeIDTagList(tags);
    }
    if (mode == (ULONG)INVALID_ID) {
        avkSetError("CyberGraphX found no 32-bit or 16-bit mode for the requested size");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
    actualWidth = avkGetCyberIDAttr(CYBRIDATTR_WIDTH, mode);
    actualHeight = avkGetCyberIDAttr(CYBRIDATTR_HEIGHT, mode);
    depth = avkGetCyberIDAttr(CYBRIDATTR_DEPTH, mode);
    if (actualWidth != surface->width || actualHeight != surface->height ||
        (actualWidth * 4UL) > 65535UL || depth < 16) {
        avkSetError("CyberGraphX did not provide the exact requested true-colour mode");
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    platform = (AVKAmigaPlatform *)calloc(1, sizeof(*platform));
    surface->platform = platform;
    if (!platform) {
        avkCloseLibraries();
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (!avkOpenWindowAndScreen(surface, mode, depth, info->pTitle)) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    return VK_SUCCESS;
}

static VkResult avkAmigaPresent(AVKSurface *surface)
{
    AVKAmigaPlatform *platform = (AVKAmigaPlatform *)surface->platform;
    uint32_t count;
    uint32_t i;
    if (!platform || !platform->window) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    if (surface->backend == VK_AMIGA_BACKEND_RTG_AMIGAVK) {
        /* m68k is big-endian, so 0xAARRGGBB is byte order A,R,G,B. */
        (void)avkWritePixelArray(surface->pixels, 0, 0,
                                (UWORD)surface->pitch,
                                platform->window->RPort, 0, 0,
                                (UWORD)surface->width, (UWORD)surface->height,
                                RECTFMT_ARGB);
    } else {
        count = surface->width * surface->height;
        for (i = 0; i < count; ++i) {
            uint32_t pixel = surface->pixels[i];
            platform->indexed[i] = (uint8_t)((pixel & 0x00e00000UL) >> 16) |
                                   (uint8_t)((pixel & 0x0000e000UL) >> 11) |
                                   (uint8_t)((pixel & 0x000000c0UL) >> 6);
        }
        WriteChunkyPixels(platform->window->RPort, 0, 0,
                          surface->width - 1, surface->height - 1,
                          (UBYTE *)platform->indexed, (LONG)surface->width);
    }
    WaitTOF();
    return VK_SUCCESS;
}

static VkBool32 avkAmigaShouldClose(AVKSurface *surface)
{
    AVKAmigaPlatform *platform = (AVKAmigaPlatform *)surface->platform;
    struct IntuiMessage *message;
    if (!platform || !platform->window) {
        return VK_TRUE;
    }
    while ((message = (struct IntuiMessage *)GetMsg(platform->window->UserPort))) {
        ULONG messageClass = message->Class;
        UWORD code = message->Code;
        ReplyMsg((struct Message *)message);
        if (messageClass == IDCMP_CLOSEWINDOW ||
            (messageClass == IDCMP_RAWKEY && code == 0x45) ||
            (messageClass == IDCMP_VANILLAKEY && code == 27)) {
            platform->closeRequested = 1;
        }
    }
    return platform->closeRequested ? VK_TRUE : VK_FALSE;
}

static void avkAmigaDestroy(AVKSurface *surface)
{
    AVKAmigaPlatform *platform = (AVKAmigaPlatform *)surface->platform;
    if (platform) {
        if (platform->window) {
            CloseWindow(platform->window);
        }
        if (platform->screen) {
            CloseScreen(platform->screen);
        }
        free(platform->indexed);
        free(platform->palette);
        free(platform);
        surface->platform = NULL;
    }
    avkCloseLibraries();
}

VkResult avkPlatformCreateSurface(AVKSurface *surface,
                                  const VkAmigaSurfaceCreateInfoAMIGAVK *info)
{
    VkResult result;
    if (info->pNext) {
        avkSetError("surface pNext chains are not supported");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
    if (surface->backend == VK_AMIGA_BACKEND_AUTO_AMIGAVK) {
        /* AUTO prefers RTG when the library exists, then falls back to AGA. */
        CyberGfxBase = OpenLibrary((CONST_STRPTR)CYBERGFXNAME, 40);
        if (CyberGfxBase) {
            CloseLibrary(CyberGfxBase);
            CyberGfxBase = NULL;
            surface->backend = VK_AMIGA_BACKEND_RTG_AMIGAVK;
        } else {
            surface->backend = VK_AMIGA_BACKEND_AGA_AMIGAVK;
        }
    }
    if (surface->backend == VK_AMIGA_BACKEND_RTG_AMIGAVK) {
        result = avkOpenRTG(surface, info);
    } else if (surface->backend == VK_AMIGA_BACKEND_AGA_AMIGAVK) {
        result = avkOpenAGA(surface, info);
    } else {
        avkSetError("the Amiga build supports AUTO, AGA and RTG surfaces");
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (result != VK_SUCCESS) {
        if (surface->platform) {
            avkAmigaDestroy(surface);
        } else {
            avkCloseLibraries();
        }
        return result;
    }
    surface->present = avkAmigaPresent;
    surface->destroyPlatform = avkAmigaDestroy;
    surface->shouldClose = avkAmigaShouldClose;
    return VK_SUCCESS;
}
