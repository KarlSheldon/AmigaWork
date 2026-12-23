#include <amigavk.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    goto fail; } } while (0)
#define REQUIRE_VK(expr) do { VkResult r_ = (expr); if (r_ != VK_SUCCESS) { \
    fprintf(stderr, "FAIL %s:%d: %s = %d (%s)\n", __FILE__, __LINE__, \
            #expr, (int)r_, vkGetAmigaLastErrorAMIGAVK()); goto fail; \
    } } while (0)

static const float vertices[18] = {
    -0.75f, -0.75f, 1.0f, 0.0f, 0.0f, 1.0f,
     0.75f, -0.75f, 0.0f, 1.0f, 0.0f, 1.0f,
     0.00f,  0.75f, 0.0f, 0.0f, 1.0f, 1.0f
};

int main(void)
{
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkSurfaceAMIGAVK surface = VK_NULL_HANDLE;
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkInstanceCreateInfo instanceInfo;
    VkAmigaSurfaceCreateInfoAMIGAVK surfaceInfo;
    VkDeviceQueueCreateInfo queueInfo;
    VkDeviceCreateInfo deviceInfo;
    VkBufferCreateInfo bufferInfo;
    VkMemoryRequirements requirements;
    VkMemoryAllocateInfo memoryInfo;
    VkCommandPoolCreateInfo poolInfo;
    VkCommandBufferAllocateInfo commandInfo;
    VkAmigaPipelineCreateInfoAMIGAVK pipelineInfo;
    VkCommandBufferBeginInfo beginInfo;
    VkSubmitInfo submit;
    VkViewport viewport;
    VkRect2D scissor;
    VkClearColorValue clear;
    VkDeviceSize offset = 0;
    VkPhysicalDeviceProperties properties;
    uint32_t *pixels = NULL;
    uint32_t count = 1;
    uint32_t width = 0, height = 0;
    uint32_t inside = 0;
    uint32_t i;
    float priority = 1.0f;
    void *mapped;
    int result = 1;

    memset(&instanceInfo, 0, sizeof(instanceInfo));
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    REQUIRE_VK(vkCreateInstance(&instanceInfo, NULL, &instance));
    memset(&surfaceInfo, 0, sizeof(surfaceInfo));
    surfaceInfo.sType = VK_STRUCTURE_TYPE_AMIGA_SURFACE_CREATE_INFO_AMIGAVK;
    surfaceInfo.backend = VK_AMIGA_BACKEND_HEADLESS_AMIGAVK;
    surfaceInfo.width = 64;
    surfaceInfo.height = 64;
    REQUIRE_VK(vkCreateAmigaSurfaceAMIGAVK(instance, &surfaceInfo, NULL, &surface));
    REQUIRE_VK(vkGetAmigaSurfaceSizeAMIGAVK(surface, &width, &height));
    REQUIRE(width == 64 && height == 64);
    REQUIRE_VK(vkEnumeratePhysicalDevices(instance, &count, NULL));
    REQUIRE(count == 1);
    REQUIRE_VK(vkEnumeratePhysicalDevices(instance, &count, &physical));
    vkGetPhysicalDeviceProperties(physical, &properties);
    REQUIRE(properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU);

    memset(&queueInfo, 0, sizeof(queueInfo));
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;
    memset(&deviceInfo, 0, sizeof(deviceInfo));
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    REQUIRE_VK(vkCreateDevice(physical, &deviceInfo, NULL, &device));
    vkGetDeviceQueue(device, 0, 0, &queue);
    REQUIRE(queue != VK_NULL_HANDLE);

    memset(&bufferInfo, 0, sizeof(bufferInfo));
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = sizeof(vertices);
    bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    REQUIRE_VK(vkCreateBuffer(device, &bufferInfo, NULL, &buffer));
    vkGetBufferMemoryRequirements(device, buffer, &requirements);
    REQUIRE(requirements.size == sizeof(vertices) && requirements.alignment == 4);
    memset(&memoryInfo, 0, sizeof(memoryInfo));
    memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    memoryInfo.allocationSize = requirements.size;
    REQUIRE_VK(vkAllocateMemory(device, &memoryInfo, NULL, &memory));
    REQUIRE_VK(vkBindBufferMemory(device, buffer, memory, 0));
    REQUIRE_VK(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    memcpy(mapped, vertices, sizeof(vertices));
    vkUnmapMemory(device, memory);

    memset(&poolInfo, 0, sizeof(poolInfo));
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    REQUIRE_VK(vkCreateCommandPool(device, &poolInfo, NULL, &pool));
    memset(&commandInfo, 0, sizeof(commandInfo));
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commandInfo.commandPool = pool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;
    REQUIRE_VK(vkAllocateCommandBuffers(device, &commandInfo, &command));
    memset(&pipelineInfo, 0, sizeof(pipelineInfo));
    pipelineInfo.sType = VK_STRUCTURE_TYPE_AMIGA_PIPELINE_CREATE_INFO_AMIGAVK;
    pipelineInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    pipelineInfo.cullMode = VK_CULL_MODE_NONE;
    pipelineInfo.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    REQUIRE_VK(vkCreateAmigaPipelineAMIGAVK(device, &pipelineInfo, NULL, &pipeline));

    memset(&beginInfo, 0, sizeof(beginInfo));
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    REQUIRE_VK(vkBeginCommandBuffer(command, &beginInfo));
    memset(&clear, 0, sizeof(clear));
    clear.float32[3] = 1.0f;
    vkCmdBindAmigaSurfaceAMIGAVK(command, surface);
    vkCmdClearAmigaSurfaceAMIGAVK(command, &clear);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindVertexBuffers(command, 0, 1, &buffer, &offset);
    memset(&viewport, 0, sizeof(viewport));
    viewport.width = 64.0f;
    viewport.height = 64.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(command, 0, 1, &viewport);
    scissor.offset.x = 0;
    scissor.offset.y = 0;
    scissor.extent.width = 64;
    scissor.extent.height = 64;
    vkCmdSetScissor(command, 0, 1, &scissor);
    vkCmdDraw(command, 3, 1, 0, 0);
    REQUIRE_VK(vkEndCommandBuffer(command));
    memset(&submit, 0, sizeof(submit));
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command;
    REQUIRE_VK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
    REQUIRE_VK(vkQueuePresentAmigaAMIGAVK(queue, surface));

    pixels = (uint32_t *)malloc(64 * 64 * sizeof(uint32_t));
    REQUIRE(pixels != NULL);
    REQUIRE_VK(vkReadAmigaSurfaceAMIGAVK(surface, pixels, 64 * 64));
    for (i = 0; i < 64 * 64; ++i) {
        if (pixels[i] != 0xff000000U) ++inside;
    }
    REQUIRE(inside > 1000 && inside < 64 * 64);
    REQUIRE(pixels[0] == 0xff000000U);
    REQUIRE(pixels[32 * 64 + 32] != 0xff000000U);
    REQUIRE((pixels[32 * 64 + 32] >> 24) == 0xff);

    /* Re-record with a 10x10 scissor.  Pixels outside it must stay cleared. */
    REQUIRE_VK(vkResetCommandBuffer(command, 0));
    REQUIRE_VK(vkBeginCommandBuffer(command, &beginInfo));
    vkCmdBindAmigaSurfaceAMIGAVK(command, surface);
    vkCmdClearAmigaSurfaceAMIGAVK(command, &clear);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindVertexBuffers(command, 0, 1, &buffer, &offset);
    vkCmdSetViewport(command, 0, 1, &viewport);
    scissor.extent.width = 10;
    scissor.extent.height = 10;
    vkCmdSetScissor(command, 0, 1, &scissor);
    vkCmdDraw(command, 3, 1, 0, 0);
    REQUIRE_VK(vkEndCommandBuffer(command));
    REQUIRE_VK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
    REQUIRE_VK(vkReadAmigaSurfaceAMIGAVK(surface, pixels, 64 * 64));
    REQUIRE(pixels[20 * 64 + 20] == 0xff000000U);

    /* Unsupported instancing must fail rather than silently draw incorrectly. */
    REQUIRE_VK(vkResetCommandBuffer(command, 0));
    REQUIRE_VK(vkBeginCommandBuffer(command, &beginInfo));
    vkCmdBindAmigaSurfaceAMIGAVK(command, surface);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindVertexBuffers(command, 0, 1, &buffer, &offset);
    vkCmdSetViewport(command, 0, 1, &viewport);
    scissor.extent.width = 64;
    scissor.extent.height = 64;
    vkCmdSetScissor(command, 0, 1, &scissor);
    vkCmdDraw(command, 3, 2, 0, 0);
    REQUIRE_VK(vkEndCommandBuffer(command));
    REQUIRE(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE) ==
            VK_ERROR_FEATURE_NOT_PRESENT);

    printf("PASS: %u interpolated pixels; clear, scissor and error paths verified\n",
           (unsigned)inside);
    result = 0;

fail:
    free(pixels);
    if (device) {
        if (pipeline) vkDestroyPipeline(device, pipeline, NULL);
        if (pool) {
            if (command) vkFreeCommandBuffers(device, pool, 1, &command);
            vkDestroyCommandPool(device, pool, NULL);
        }
        if (buffer) vkDestroyBuffer(device, buffer, NULL);
        if (memory) vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
    }
    if (surface) vkDestroyAmigaSurfaceAMIGAVK(instance, surface, NULL);
    if (instance) vkDestroyInstance(instance, NULL);
    return result;
}
