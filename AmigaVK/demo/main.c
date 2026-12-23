#include <amigavk.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__AMIGA__) || defined(__amigaos__)
const char stack_size[] = "$STACK:262144";
#endif

typedef struct Demo {
    VkInstance instance;
    VkPhysicalDevice physical;
    VkDevice device;
    VkQueue queue;
    VkSurfaceAMIGAVK surface;
    VkBuffer vertexBuffer;
    VkDeviceMemory memory;
    VkCommandPool pool;
    VkCommandBuffer commandBuffer;
    VkPipeline pipeline;
    uint32_t surfaceWidth;
    uint32_t surfaceHeight;
} Demo;

static void fail(Demo *demo, const char *operation, VkResult result)
{
    const char *detail = vkGetAmigaLastErrorAMIGAVK();
    fprintf(stderr, "AmigaVK: %s failed (%d)", operation, (int)result);
    if (detail && detail[0]) {
        fprintf(stderr, ": %s", detail);
    }
    fputc('\n', stderr);
    (void)demo;
}

static int check(VkResult result, const char *operation)
{
    if (result != VK_SUCCESS) {
        fail(NULL, operation, result);
        return 0;
    }
    return 1;
}

static VkResult createBuffer(Demo *demo)
{
    VkBufferCreateInfo bufferInfo;
    VkMemoryRequirements requirements;
    VkMemoryAllocateInfo memoryInfo;
    VkResult result;
    memset(&bufferInfo, 0, sizeof(bufferInfo));
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = 3U * 6U * sizeof(float);
    bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    result = vkCreateBuffer(demo->device, &bufferInfo, NULL,
                            &demo->vertexBuffer);
    if (result != VK_SUCCESS) return result;
    vkGetBufferMemoryRequirements(demo->device, demo->vertexBuffer,
                                  &requirements);
    memset(&memoryInfo, 0, sizeof(memoryInfo));
    memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    memoryInfo.allocationSize = requirements.size;
    memoryInfo.memoryTypeIndex = 0;
    result = vkAllocateMemory(demo->device, &memoryInfo, NULL, &demo->memory);
    if (result != VK_SUCCESS) return result;
    return vkBindBufferMemory(demo->device, demo->vertexBuffer,
                              demo->memory, 0);
}

static VkResult updateVertices(Demo *demo, float phase)
{
    static const float colours[9] = {
        1.0f, 0.15f, 0.1f,
        0.1f, 1.0f, 0.25f,
        0.15f, 0.3f, 1.0f
    };
    float vertices[18];
    void *mapped;
    VkResult result;
    int i;
    for (i = 0; i < 3; ++i) {
        float angle = phase + (float)i * 2.09439510239f - 1.57079632679f;
        float *vertex = vertices + i * 6;
        vertex[0] = 0.78f * cosf(angle);
        vertex[1] = 0.78f * sinf(angle);
        vertex[2] = colours[i * 3];
        vertex[3] = colours[i * 3 + 1];
        vertex[4] = colours[i * 3 + 2];
        vertex[5] = 1.0f;
    }
    result = vkMapMemory(demo->device, demo->memory, 0, VK_WHOLE_SIZE, 0,
                         &mapped);
    if (result == VK_SUCCESS) {
        memcpy(mapped, vertices, sizeof(vertices));
        vkUnmapMemory(demo->device, demo->memory);
    }
    return result;
}

static VkResult recordFrame(Demo *demo, float phase)
{
    VkCommandBufferBeginInfo beginInfo;
    VkClearColorValue clear;
    VkViewport viewport;
    VkRect2D scissor;
    VkDeviceSize offset = 0;
    VkSubmitInfo submit;
    VkResult result = updateVertices(demo, phase);
    if (result != VK_SUCCESS) return result;

    result = vkResetCommandBuffer(demo->commandBuffer, 0);
    if (result != VK_SUCCESS) return result;
    memset(&beginInfo, 0, sizeof(beginInfo));
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    result = vkBeginCommandBuffer(demo->commandBuffer, &beginInfo);
    if (result != VK_SUCCESS) return result;

    clear.float32[0] = 0.015f;
    clear.float32[1] = 0.025f;
    clear.float32[2] = 0.06f;
    clear.float32[3] = 1.0f;
    vkCmdBindAmigaSurfaceAMIGAVK(demo->commandBuffer, demo->surface);
    vkCmdClearAmigaSurfaceAMIGAVK(demo->commandBuffer, &clear);
    vkCmdBindPipeline(demo->commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      demo->pipeline);
    vkCmdBindVertexBuffers(demo->commandBuffer, 0, 1,
                           &demo->vertexBuffer, &offset);
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = (float)demo->surfaceWidth;
    viewport.height = (float)demo->surfaceHeight;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(demo->commandBuffer, 0, 1, &viewport);
    scissor.offset.x = 0;
    scissor.offset.y = 0;
    scissor.extent.width = demo->surfaceWidth;
    scissor.extent.height = demo->surfaceHeight;
    vkCmdSetScissor(demo->commandBuffer, 0, 1, &scissor);
    vkCmdDraw(demo->commandBuffer, 3, 1, 0, 0);
    result = vkEndCommandBuffer(demo->commandBuffer);
    if (result != VK_SUCCESS) return result;

    memset(&submit, 0, sizeof(submit));
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &demo->commandBuffer;
    result = vkQueueSubmit(demo->queue, 1, &submit, VK_NULL_HANDLE);
    if (result != VK_SUCCESS) return result;
    result = vkQueueWaitIdle(demo->queue);
    if (result != VK_SUCCESS) return result;
    return vkQueuePresentAmigaAMIGAVK(demo->queue, demo->surface);
}

static int writePPM(Demo *demo, const char *path)
{
    uint32_t *pixels;
    size_t count = (size_t)demo->surfaceWidth * demo->surfaceHeight;
    FILE *file;
    size_t i;
    pixels = (uint32_t *)malloc(count * sizeof(uint32_t));
    if (!pixels) return 0;
    if (vkReadAmigaSurfaceAMIGAVK(demo->surface, pixels, count) != VK_SUCCESS) {
        free(pixels);
        return 0;
    }
    file = fopen(path, "wb");
    if (!file) {
        free(pixels);
        return 0;
    }
    fprintf(file, "P6\n%u %u\n255\n", (unsigned)demo->surfaceWidth,
            (unsigned)demo->surfaceHeight);
    for (i = 0; i < count; ++i) {
        fputc((int)((pixels[i] >> 16) & 255), file);
        fputc((int)((pixels[i] >> 8) & 255), file);
        fputc((int)(pixels[i] & 255), file);
    }
    fclose(file);
    free(pixels);
    return 1;
}

static void cleanup(Demo *demo)
{
    if (demo->device) {
        vkDeviceWaitIdle(demo->device);
        if (demo->pipeline) vkDestroyPipeline(demo->device, demo->pipeline, NULL);
        if (demo->pool) {
            if (demo->commandBuffer) {
                vkFreeCommandBuffers(demo->device, demo->pool, 1,
                                     &demo->commandBuffer);
            }
            vkDestroyCommandPool(demo->device, demo->pool, NULL);
        }
        if (demo->vertexBuffer)
            vkDestroyBuffer(demo->device, demo->vertexBuffer, NULL);
        if (demo->memory) vkFreeMemory(demo->device, demo->memory, NULL);
        vkDestroyDevice(demo->device, NULL);
    }
    if (demo->surface)
        vkDestroyAmigaSurfaceAMIGAVK(demo->instance, demo->surface, NULL);
    if (demo->instance) vkDestroyInstance(demo->instance, NULL);
}

int main(int argc, char **argv)
{
    Demo demo;
    VkApplicationInfo appInfo;
    VkInstanceCreateInfo instanceInfo;
    VkDeviceQueueCreateInfo queueInfo;
    VkDeviceCreateInfo deviceInfo;
    VkAmigaSurfaceCreateInfoAMIGAVK surfaceInfo;
    VkAmigaPipelineCreateInfoAMIGAVK pipelineInfo;
    VkCommandPoolCreateInfo poolInfo;
    VkCommandBufferAllocateInfo commandInfo;
    VkPhysicalDeviceProperties properties;
    const char *extensions[] = { VK_AMIGAVK_AMIGA_SURFACE_EXTENSION_NAME };
    const char *dumpPath = NULL;
    float priority = 1.0f;
    long frames = 180;
    long frame;
    uint32_t count;
    int arg;
    int ok = 0;

    memset(&demo, 0, sizeof(demo));
    memset(&surfaceInfo, 0, sizeof(surfaceInfo));
    surfaceInfo.backend = VK_AMIGA_BACKEND_AUTO_AMIGAVK;
    for (arg = 1; arg < argc; ++arg) {
        if (strcmp(argv[arg], "--aga") == 0) {
            surfaceInfo.backend = VK_AMIGA_BACKEND_AGA_AMIGAVK;
        } else if (strcmp(argv[arg], "--rtg") == 0) {
            surfaceInfo.backend = VK_AMIGA_BACKEND_RTG_AMIGAVK;
        } else if (strcmp(argv[arg], "--frames") == 0 && arg + 1 < argc) {
            frames = strtol(argv[++arg], NULL, 10);
        } else if (strcmp(argv[arg], "--width") == 0 && arg + 1 < argc) {
            surfaceInfo.width = (uint32_t)strtoul(argv[++arg], NULL, 10);
        } else if (strcmp(argv[arg], "--height") == 0 && arg + 1 < argc) {
            surfaceInfo.height = (uint32_t)strtoul(argv[++arg], NULL, 10);
        } else if (strcmp(argv[arg], "--dump") == 0 && arg + 1 < argc) {
            dumpPath = argv[++arg];
        } else {
            printf("AmigaVKDemo 0.1 -- software triangle renderer\n"
                   "Usage: AmigaVKDemo [--aga|--rtg] [--frames N] [--dump FILE]\n"
                   "                   [--width W] [--height H]\n"
                   "AUTO prefers RTG and falls back to AGA. N=0 runs until ESC.\n"
                   "AGA sizes: 320x256 or 320x200. RTG default: 640x480.\n");
            return strcmp(argv[arg], "--help") == 0 ? 0 : 2;
        }
    }
    if (frames < 0) {
        fprintf(stderr, "--frames must be zero or positive\n");
        return 2;
    }

    memset(&appInfo, 0, sizeof(appInfo));
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "AmigaVKDemo";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "AmigaVK";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.apiVersion = VK_API_VERSION_1_0;
    memset(&instanceInfo, 0, sizeof(instanceInfo));
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = 1;
    instanceInfo.ppEnabledExtensionNames = extensions;
    if (!check(vkCreateInstance(&instanceInfo, NULL, &demo.instance),
               "vkCreateInstance")) goto done;

    surfaceInfo.sType = VK_STRUCTURE_TYPE_AMIGA_SURFACE_CREATE_INFO_AMIGAVK;
    surfaceInfo.pTitle = "AmigaVK 68060 -- ESC to quit";
    if (!check(vkCreateAmigaSurfaceAMIGAVK(demo.instance, &surfaceInfo, NULL,
                                           &demo.surface),
               "vkCreateAmigaSurfaceAMIGAVK")) goto done;

    if (!check(vkEnumeratePhysicalDevices(demo.instance, &count, NULL),
               "vkEnumeratePhysicalDevices(count)")) goto done;
    if (!check(vkEnumeratePhysicalDevices(demo.instance, &count, &demo.physical),
               "vkEnumeratePhysicalDevices")) goto done;
    vkGetPhysicalDeviceProperties(demo.physical, &properties);
    printf("%s (Vulkan API %u.%u subset)\n", properties.deviceName,
           VK_API_VERSION_MAJOR(properties.apiVersion),
           VK_API_VERSION_MINOR(properties.apiVersion));

    memset(&queueInfo, 0, sizeof(queueInfo));
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = 0;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;
    memset(&deviceInfo, 0, sizeof(deviceInfo));
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    if (!check(vkCreateDevice(demo.physical, &deviceInfo, NULL, &demo.device),
               "vkCreateDevice")) goto done;
    vkGetDeviceQueue(demo.device, 0, 0, &demo.queue);
    if (!check(createBuffer(&demo), "vertex buffer creation")) goto done;

    memset(&poolInfo, 0, sizeof(poolInfo));
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = 0;
    if (!check(vkCreateCommandPool(demo.device, &poolInfo, NULL, &demo.pool),
               "vkCreateCommandPool")) goto done;
    memset(&commandInfo, 0, sizeof(commandInfo));
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandInfo.commandPool = demo.pool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;
    if (!check(vkAllocateCommandBuffers(demo.device, &commandInfo,
                                        &demo.commandBuffer),
               "vkAllocateCommandBuffers")) goto done;

    memset(&pipelineInfo, 0, sizeof(pipelineInfo));
    pipelineInfo.sType = VK_STRUCTURE_TYPE_AMIGA_PIPELINE_CREATE_INFO_AMIGAVK;
    pipelineInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    pipelineInfo.cullMode = VK_CULL_MODE_NONE;
    pipelineInfo.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    if (!check(vkCreateAmigaPipelineAMIGAVK(demo.device, &pipelineInfo, NULL,
                                            &demo.pipeline),
               "vkCreateAmigaPipelineAMIGAVK")) goto done;

    if (!check(vkGetAmigaSurfaceSizeAMIGAVK(demo.surface, &demo.surfaceWidth,
                                            &demo.surfaceHeight),
               "vkGetAmigaSurfaceSizeAMIGAVK")) goto done;

    printf("Rendering %ld frame(s); press ESC to quit.\n", frames);
    for (frame = 0; frames == 0 || frame < frames; ++frame) {
        if (vkAmigaSurfaceShouldCloseAMIGAVK(demo.surface)) break;
        if (!check(recordFrame(&demo, (float)frame * 0.025f), "frame")) goto done;
    }
    if (dumpPath && !writePPM(&demo, dumpPath)) {
        fprintf(stderr, "Could not write %s\n", dumpPath);
        goto done;
    }
    ok = 1;

done:
    cleanup(&demo);
    return ok ? 0 : 1;
}
