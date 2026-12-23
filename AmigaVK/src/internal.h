#ifndef AMIGAVK_INTERNAL_H
#define AMIGAVK_INTERNAL_H

#include "amigavk.h"
#include <stddef.h>
#include <stdint.h>

#define AVK_MAGIC_INSTANCE   0x41494e53UL
#define AVK_MAGIC_PHYSICAL   0x41504859UL
#define AVK_MAGIC_DEVICE     0x41444556UL
#define AVK_MAGIC_QUEUE      0x41515545UL
#define AVK_MAGIC_POOL       0x41504f4fUL
#define AVK_MAGIC_COMMAND    0x41434d44UL
#define AVK_MAGIC_BUFFER     0x41425546UL
#define AVK_MAGIC_MEMORY     0x414d454dUL
#define AVK_MAGIC_PIPELINE   0x41504950UL
#define AVK_MAGIC_SURFACE    0x41535552UL
#define AVK_MAX_COMMANDS     4096U

#if VK_USE_64_BIT_PTR_DEFINES
#define AVK_HANDLE(p) ((void *)(p))
#define AVK_OBJECT(h, type) ((type *)(h))
#else
#define AVK_HANDLE(p) ((uint64_t)(uintptr_t)(p))
#define AVK_OBJECT(h, type) ((type *)(uintptr_t)(h))
#endif

typedef struct AVKInstance AVKInstance;
typedef struct AVKPhysicalDevice AVKPhysicalDevice;
typedef struct AVKDevice AVKDevice;
typedef struct AVKQueue AVKQueue;
typedef struct AVKCommandPool AVKCommandPool;
typedef struct AVKCommandBuffer AVKCommandBuffer;
typedef struct AVKBuffer AVKBuffer;
typedef struct AVKMemory AVKMemory;
typedef struct AVKPipeline AVKPipeline;
typedef struct AVKSurface AVKSurface;

struct AVKPhysicalDevice {
    uint32_t magic;
    AVKInstance *instance;
};

struct AVKInstance {
    uint32_t magic;
    AVKPhysicalDevice physical;
};

struct AVKQueue {
    uint32_t magic;
    AVKDevice *device;
};

struct AVKDevice {
    uint32_t magic;
    AVKInstance *instance;
    AVKQueue queue;
};

struct AVKCommandPool {
    uint32_t magic;
    AVKDevice *device;
};

struct AVKBuffer {
    uint32_t magic;
    AVKDevice *device;
    uint32_t size;
    AVKMemory *memory;
    uint32_t memoryOffset;
};

struct AVKMemory {
    uint32_t magic;
    AVKDevice *device;
    uint32_t size;
    uint8_t *data;
};

struct AVKPipeline {
    uint32_t magic;
    AVKDevice *device;
    VkPrimitiveTopology topology;
    VkCullModeFlags cullMode;
    VkFrontFace frontFace;
};

typedef enum AVKCommandType {
    AVK_CMD_SURFACE,
    AVK_CMD_CLEAR,
    AVK_CMD_PIPELINE,
    AVK_CMD_VERTEX_BUFFER,
    AVK_CMD_VIEWPORT,
    AVK_CMD_SCISSOR,
    AVK_CMD_DRAW
} AVKCommandType;

typedef struct AVKCommand {
    AVKCommandType type;
    union {
        AVKSurface *surface;
        VkClearColorValue clear;
        AVKPipeline *pipeline;
        struct { AVKBuffer *buffer; VkDeviceSize offset; } vertex;
        VkViewport viewport;
        VkRect2D scissor;
        struct { uint32_t vertices; uint32_t instances; uint32_t firstVertex; uint32_t firstInstance; } draw;
    } u;
} AVKCommand;

struct AVKCommandBuffer {
    uint32_t magic;
    AVKCommandPool *pool;
    AVKCommand *commands;
    uint32_t commandCount;
    uint32_t commandCapacity;
    int recording;
    int executable;
    VkResult recordingError;
};

struct AVKSurface {
    uint32_t magic;
    AVKInstance *instance;
    VkAmigaBackendAMIGAVK backend;
    uint32_t width;
    uint32_t height;
    uint32_t pitch; /* bytes per row */
    uint32_t *pixels; /* numeric 0xAARRGGBB */
    void *platform;
    VkResult (*present)(AVKSurface *surface);
    void (*destroyPlatform)(AVKSurface *surface);
    VkBool32 (*shouldClose)(AVKSurface *surface);
};

void avkSetError(const char *format, ...);
VkResult avkPlatformCreateSurface(AVKSurface *surface,
                                  const VkAmigaSurfaceCreateInfoAMIGAVK *info);
uint8_t avkClampByte(float value);
VkResult avkRasterizeTriangle(AVKSurface *surface,
                              const AVKPipeline *pipeline,
                              const float vertices[18],
                              const VkViewport *viewport,
                              const VkRect2D *scissor);

#endif
