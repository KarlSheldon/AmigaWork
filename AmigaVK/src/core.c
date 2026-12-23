#include "internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char avkLastError[256];

void avkSetError(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(avkLastError, sizeof(avkLastError), format, args);
    va_end(args);
}

VKAPI_ATTR const char *VKAPI_CALL vkGetAmigaLastErrorAMIGAVK(void)
{
    return avkLastError;
}

static int avkAllocatorUnsupported(const VkAllocationCallbacks *allocator)
{
    if (allocator) {
        avkSetError("custom VkAllocationCallbacks are not supported");
        return 1;
    }
    return 0;
}

static int avkSupportedInstanceExtension(const char *name)
{
    return name && strcmp(name, VK_AMIGAVK_AMIGA_SURFACE_EXTENSION_NAME) == 0;
}

static void *avkAlloc(size_t size)
{
    return calloc(1, size);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(
    const VkInstanceCreateInfo *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkInstance *pInstance)
{
    AVKInstance *instance;
    uint32_t api = 0;
    uint32_t i;

    avkLastError[0] = '\0';
    if (!pCreateInfo || !pInstance ||
        pCreateInfo->sType != VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pCreateInfo->enabledLayerCount != 0) {
        avkSetError("instance layers are not supported");
        return VK_ERROR_LAYER_NOT_PRESENT;
    }
    for (i = 0; i < pCreateInfo->enabledExtensionCount; ++i) {
        if (!pCreateInfo->ppEnabledExtensionNames ||
            !avkSupportedInstanceExtension(
                pCreateInfo->ppEnabledExtensionNames[i])) {
            avkSetError("only VK_AMIGAVK_amiga_surface is supported");
            return VK_ERROR_EXTENSION_NOT_PRESENT;
        }
    }
    if (pCreateInfo->pApplicationInfo) {
        api = pCreateInfo->pApplicationInfo->apiVersion;
    }
    if (api != 0 && VK_API_VERSION_MAJOR(api) == 1 &&
        VK_API_VERSION_MINOR(api) != 0) {
        avkSetError("AmigaVK exposes the Vulkan 1.0 subset only");
        return VK_ERROR_INCOMPATIBLE_DRIVER;
    }
    if (VK_API_VERSION_MAJOR(api) > 1) {
        return VK_ERROR_INCOMPATIBLE_DRIVER;
    }

    instance = (AVKInstance *)avkAlloc(sizeof(*instance));
    if (!instance) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    instance->magic = AVK_MAGIC_INSTANCE;
    instance->physical.magic = AVK_MAGIC_PHYSICAL;
    instance->physical.instance = instance;
    *pInstance = (VkInstance)instance;
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyInstance(
    VkInstance instance, const VkAllocationCallbacks *pAllocator)
{
    AVKInstance *object = (AVKInstance *)instance;
    (void)pAllocator;
    if (object && object->magic == AVK_MAGIC_INSTANCE) {
        object->magic = 0;
        free(object);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceExtensionProperties(
    const char *pLayerName, uint32_t *pPropertyCount,
    VkExtensionProperties *pProperties)
{
    VkResult result = VK_SUCCESS;
    if (pLayerName || !pPropertyCount) {
        return VK_ERROR_LAYER_NOT_PRESENT;
    }
    if (!pProperties) {
        *pPropertyCount = 1;
        return VK_SUCCESS;
    }
    if (*pPropertyCount == 0) {
        return VK_INCOMPLETE;
    }
    memset(pProperties, 0, sizeof(*pProperties));
    strncpy(pProperties[0].extensionName,
            VK_AMIGAVK_AMIGA_SURFACE_EXTENSION_NAME,
            VK_MAX_EXTENSION_NAME_SIZE - 1);
    pProperties[0].specVersion = VK_AMIGAVK_SPEC_VERSION;
    if (*pPropertyCount > 1) {
        *pPropertyCount = 1;
    } else {
        result = VK_INCOMPLETE;
    }
    return result;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumeratePhysicalDevices(
    VkInstance instance, uint32_t *pPhysicalDeviceCount,
    VkPhysicalDevice *pPhysicalDevices)
{
    AVKInstance *object = (AVKInstance *)instance;
    if (!object || object->magic != AVK_MAGIC_INSTANCE ||
        !pPhysicalDeviceCount) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (!pPhysicalDevices) {
        *pPhysicalDeviceCount = 1;
        return VK_SUCCESS;
    }
    if (*pPhysicalDeviceCount == 0) {
        return VK_INCOMPLETE;
    }
    pPhysicalDevices[0] = (VkPhysicalDevice)&object->physical;
    if (*pPhysicalDeviceCount > 1) {
        *pPhysicalDeviceCount = 1;
    }
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties(
    VkPhysicalDevice physicalDevice, VkPhysicalDeviceProperties *pProperties)
{
    AVKPhysicalDevice *physical = (AVKPhysicalDevice *)physicalDevice;
    if (!physical || physical->magic != AVK_MAGIC_PHYSICAL || !pProperties) {
        return;
    }
    memset(pProperties, 0, sizeof(*pProperties));
    pProperties->apiVersion = VK_API_VERSION_1_0;
    pProperties->driverVersion = VK_MAKE_VERSION(0, 1, 0);
    pProperties->vendorID = 0x414d474b; /* "AMGK", private vendor ID. */
    pProperties->deviceID = 0x0001;
    pProperties->deviceType = VK_PHYSICAL_DEVICE_TYPE_CPU;
    strncpy(pProperties->deviceName, "AmigaVK 68060 software rasterizer",
            VK_MAX_PHYSICAL_DEVICE_NAME_SIZE - 1);
    pProperties->pipelineCacheUUID[0] = 'A';
    pProperties->pipelineCacheUUID[1] = 'V';
    pProperties->pipelineCacheUUID[2] = 'K';
    pProperties->pipelineCacheUUID[3] = 1;
    pProperties->limits.maxImageDimension2D = 4096;
    pProperties->limits.maxViewportDimensions[0] = 4096;
    pProperties->limits.maxViewportDimensions[1] = 4096;
    pProperties->limits.viewportBoundsRange[0] = 0.0f;
    pProperties->limits.viewportBoundsRange[1] = 4096.0f;
    pProperties->limits.minMemoryMapAlignment = 4;
    pProperties->limits.minTexelBufferOffsetAlignment = 4;
    pProperties->limits.minUniformBufferOffsetAlignment = 4;
    pProperties->limits.minStorageBufferOffsetAlignment = 4;
    pProperties->limits.maxMemoryAllocationCount = 4096;
    pProperties->limits.nonCoherentAtomSize = 1;
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceFeatures(
    VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures *pFeatures)
{
    (void)physicalDevice;
    if (pFeatures) {
        memset(pFeatures, 0, sizeof(*pFeatures));
    }
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceMemoryProperties(
    VkPhysicalDevice physicalDevice,
    VkPhysicalDeviceMemoryProperties *pMemoryProperties)
{
    (void)physicalDevice;
    if (!pMemoryProperties) {
        return;
    }
    memset(pMemoryProperties, 0, sizeof(*pMemoryProperties));
    pMemoryProperties->memoryTypeCount = 1;
    pMemoryProperties->memoryTypes[0].propertyFlags =
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT |
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    pMemoryProperties->memoryTypes[0].heapIndex = 0;
    pMemoryProperties->memoryHeapCount = 1;
    pMemoryProperties->memoryHeaps[0].size = 64U * 1024U * 1024U;
    pMemoryProperties->memoryHeaps[0].flags = VK_MEMORY_HEAP_DEVICE_LOCAL_BIT;
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceQueueFamilyProperties(
    VkPhysicalDevice physicalDevice, uint32_t *pQueueFamilyPropertyCount,
    VkQueueFamilyProperties *pQueueFamilyProperties)
{
    (void)physicalDevice;
    if (!pQueueFamilyPropertyCount) {
        return;
    }
    if (!pQueueFamilyProperties) {
        *pQueueFamilyPropertyCount = 1;
        return;
    }
    if (*pQueueFamilyPropertyCount == 0) {
        return;
    }
    memset(&pQueueFamilyProperties[0], 0, sizeof(pQueueFamilyProperties[0]));
    pQueueFamilyProperties[0].queueFlags =
        VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT;
    pQueueFamilyProperties[0].queueCount = 1;
    pQueueFamilyProperties[0].timestampValidBits = 0;
    pQueueFamilyProperties[0].minImageTransferGranularity.width = 1;
    pQueueFamilyProperties[0].minImageTransferGranularity.height = 1;
    pQueueFamilyProperties[0].minImageTransferGranularity.depth = 1;
    *pQueueFamilyPropertyCount = 1;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceExtensionProperties(
    VkPhysicalDevice physicalDevice, const char *pLayerName,
    uint32_t *pPropertyCount, VkExtensionProperties *pProperties)
{
    (void)physicalDevice;
    (void)pLayerName;
    (void)pProperties;
    if (pPropertyCount) {
        *pPropertyCount = 0;
    }
    return pPropertyCount ? VK_SUCCESS : VK_ERROR_INITIALIZATION_FAILED;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateDevice(
    VkPhysicalDevice physicalDevice, const VkDeviceCreateInfo *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkDevice *pDevice)
{
    AVKPhysicalDevice *physical = (AVKPhysicalDevice *)physicalDevice;
    AVKDevice *device;
    uint32_t i;
    const VkBool32 *feature;

    if (!physical || physical->magic != AVK_MAGIC_PHYSICAL ||
        !pCreateInfo || !pDevice ||
        pCreateInfo->sType != VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pCreateInfo->enabledLayerCount || pCreateInfo->enabledExtensionCount) {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
    if (pCreateInfo->queueCreateInfoCount != 1 ||
        !pCreateInfo->pQueueCreateInfos ||
        pCreateInfo->pQueueCreateInfos[0].queueFamilyIndex != 0 ||
        pCreateInfo->pQueueCreateInfos[0].queueCount != 1) {
        avkSetError("exactly one graphics queue on family zero is required");
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pCreateInfo->pEnabledFeatures) {
        feature = (const VkBool32 *)pCreateInfo->pEnabledFeatures;
        for (i = 0; i < sizeof(VkPhysicalDeviceFeatures) / sizeof(VkBool32); ++i) {
            if (feature[i]) {
                avkSetError("optional physical-device features are not supported");
                return VK_ERROR_FEATURE_NOT_PRESENT;
            }
        }
    }
    device = (AVKDevice *)avkAlloc(sizeof(*device));
    if (!device) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    device->magic = AVK_MAGIC_DEVICE;
    device->instance = physical->instance;
    device->queue.magic = AVK_MAGIC_QUEUE;
    device->queue.device = device;
    *pDevice = (VkDevice)device;
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyDevice(
    VkDevice device, const VkAllocationCallbacks *pAllocator)
{
    AVKDevice *object = (AVKDevice *)device;
    (void)pAllocator;
    if (object && object->magic == AVK_MAGIC_DEVICE) {
        object->queue.magic = 0;
        object->magic = 0;
        free(object);
    }
}

VKAPI_ATTR void VKAPI_CALL vkGetDeviceQueue(
    VkDevice device, uint32_t queueFamilyIndex, uint32_t queueIndex,
    VkQueue *pQueue)
{
    AVKDevice *object = (AVKDevice *)device;
    if (!pQueue) {
        return;
    }
    *pQueue = VK_NULL_HANDLE;
    if (object && object->magic == AVK_MAGIC_DEVICE &&
        queueFamilyIndex == 0 && queueIndex == 0) {
        *pQueue = (VkQueue)&object->queue;
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkDeviceWaitIdle(VkDevice device)
{
    AVKDevice *object = (AVKDevice *)device;
    return object && object->magic == AVK_MAGIC_DEVICE ?
        VK_SUCCESS : VK_ERROR_DEVICE_LOST;
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueueWaitIdle(VkQueue queue)
{
    AVKQueue *object = (AVKQueue *)queue;
    return object && object->magic == AVK_MAGIC_QUEUE ?
        VK_SUCCESS : VK_ERROR_DEVICE_LOST;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateBuffer(
    VkDevice device, const VkBufferCreateInfo *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkBuffer *pBuffer)
{
    AVKDevice *owner = (AVKDevice *)device;
    AVKBuffer *buffer;
    if (!owner || owner->magic != AVK_MAGIC_DEVICE || !pCreateInfo ||
        !pBuffer || pCreateInfo->sType != VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pCreateInfo->flags != 0 ||
        pCreateInfo->sharingMode != VK_SHARING_MODE_EXCLUSIVE ||
        !(pCreateInfo->usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) ||
        pCreateInfo->size == 0 || pCreateInfo->size > 64U * 1024U * 1024U) {
        avkSetError("buffers must be exclusive, non-sparse vertex buffers of 1..64 MiB");
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    buffer = (AVKBuffer *)avkAlloc(sizeof(*buffer));
    if (!buffer) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    buffer->magic = AVK_MAGIC_BUFFER;
    buffer->device = owner;
    buffer->size = (uint32_t)pCreateInfo->size;
    *pBuffer = (VkBuffer)AVK_HANDLE(buffer);
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyBuffer(
    VkDevice device, VkBuffer buffer, const VkAllocationCallbacks *pAllocator)
{
    AVKBuffer *object;
    (void)device;
    (void)pAllocator;
    if (buffer == VK_NULL_HANDLE) {
        return;
    }
    object = AVK_OBJECT(buffer, AVKBuffer);
    if (object && object->magic == AVK_MAGIC_BUFFER) {
        object->magic = 0;
        free(object);
    }
}

VKAPI_ATTR void VKAPI_CALL vkGetBufferMemoryRequirements(
    VkDevice device, VkBuffer buffer,
    VkMemoryRequirements *pMemoryRequirements)
{
    AVKBuffer *object = AVK_OBJECT(buffer, AVKBuffer);
    (void)device;
    if (!pMemoryRequirements) {
        return;
    }
    memset(pMemoryRequirements, 0, sizeof(*pMemoryRequirements));
    if (object && object->magic == AVK_MAGIC_BUFFER) {
        pMemoryRequirements->size = object->size;
        pMemoryRequirements->alignment = 4;
        pMemoryRequirements->memoryTypeBits = 1;
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkAllocateMemory(
    VkDevice device, const VkMemoryAllocateInfo *pAllocateInfo,
    const VkAllocationCallbacks *pAllocator, VkDeviceMemory *pMemory)
{
    AVKDevice *owner = (AVKDevice *)device;
    AVKMemory *memory;
    if (!owner || owner->magic != AVK_MAGIC_DEVICE || !pAllocateInfo ||
        !pMemory || pAllocateInfo->sType != VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pAllocateInfo->memoryTypeIndex != 0 || pAllocateInfo->allocationSize == 0 ||
        pAllocateInfo->allocationSize > 64U * 1024U * 1024U) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    memory = (AVKMemory *)avkAlloc(sizeof(*memory));
    if (!memory) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    memory->data = (uint8_t *)avkAlloc((size_t)pAllocateInfo->allocationSize);
    if (!memory->data) {
        free(memory);
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    memory->magic = AVK_MAGIC_MEMORY;
    memory->device = owner;
    memory->size = (uint32_t)pAllocateInfo->allocationSize;
    *pMemory = (VkDeviceMemory)AVK_HANDLE(memory);
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkFreeMemory(
    VkDevice device, VkDeviceMemory memory,
    const VkAllocationCallbacks *pAllocator)
{
    AVKMemory *object;
    (void)device;
    (void)pAllocator;
    if (memory == VK_NULL_HANDLE) {
        return;
    }
    object = AVK_OBJECT(memory, AVKMemory);
    if (object && object->magic == AVK_MAGIC_MEMORY) {
        object->magic = 0;
        free(object->data);
        free(object);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkBindBufferMemory(
    VkDevice device, VkBuffer buffer, VkDeviceMemory memory,
    VkDeviceSize memoryOffset)
{
    AVKBuffer *bufferObject = AVK_OBJECT(buffer, AVKBuffer);
    AVKMemory *memoryObject = AVK_OBJECT(memory, AVKMemory);
    (void)device;
    if (!bufferObject || bufferObject->magic != AVK_MAGIC_BUFFER ||
        !memoryObject || memoryObject->magic != AVK_MAGIC_MEMORY ||
        bufferObject->device != memoryObject->device) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (bufferObject->memory || (memoryOffset & 3) != 0 ||
        memoryOffset > memoryObject->size ||
        bufferObject->size > memoryObject->size - (uint32_t)memoryOffset) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    bufferObject->memory = memoryObject;
    bufferObject->memoryOffset = (uint32_t)memoryOffset;
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkMapMemory(
    VkDevice device, VkDeviceMemory memory, VkDeviceSize offset,
    VkDeviceSize size, VkMemoryMapFlags flags, void **ppData)
{
    AVKMemory *object = AVK_OBJECT(memory, AVKMemory);
    (void)device;
    if (!object || object->magic != AVK_MAGIC_MEMORY || !ppData || flags != 0 ||
        offset > object->size) {
        return VK_ERROR_MEMORY_MAP_FAILED;
    }
    if (size != VK_WHOLE_SIZE &&
        size > (VkDeviceSize)object->size - offset) {
        return VK_ERROR_MEMORY_MAP_FAILED;
    }
    *ppData = object->data + (uint32_t)offset;
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkUnmapMemory(
    VkDevice device, VkDeviceMemory memory)
{
    (void)device;
    (void)memory;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaPipelineAMIGAVK(
    VkDevice device, const VkAmigaPipelineCreateInfoAMIGAVK *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkPipeline *pPipeline)
{
    AVKDevice *owner = (AVKDevice *)device;
    AVKPipeline *pipeline;
    if (!owner || owner->magic != AVK_MAGIC_DEVICE || !pCreateInfo ||
        !pPipeline || pCreateInfo->sType != (VkStructureType)
        VK_STRUCTURE_TYPE_AMIGA_PIPELINE_CREATE_INFO_AMIGAVK) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pCreateInfo->pNext ||
        pCreateInfo->topology != VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST ||
        (pCreateInfo->cullMode != VK_CULL_MODE_NONE &&
         pCreateInfo->cullMode != VK_CULL_MODE_FRONT_BIT &&
         pCreateInfo->cullMode != VK_CULL_MODE_BACK_BIT) ||
        (pCreateInfo->frontFace != VK_FRONT_FACE_COUNTER_CLOCKWISE &&
         pCreateInfo->frontFace != VK_FRONT_FACE_CLOCKWISE)) {
        avkSetError("pipeline supports filled triangle lists and simple culling only");
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    pipeline = (AVKPipeline *)avkAlloc(sizeof(*pipeline));
    if (!pipeline) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    pipeline->magic = AVK_MAGIC_PIPELINE;
    pipeline->device = owner;
    pipeline->topology = pCreateInfo->topology;
    pipeline->cullMode = pCreateInfo->cullMode;
    pipeline->frontFace = pCreateInfo->frontFace;
    *pPipeline = (VkPipeline)AVK_HANDLE(pipeline);
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyPipeline(
    VkDevice device, VkPipeline pipeline, const VkAllocationCallbacks *pAllocator)
{
    AVKPipeline *object;
    (void)device;
    (void)pAllocator;
    if (pipeline == VK_NULL_HANDLE) {
        return;
    }
    object = AVK_OBJECT(pipeline, AVKPipeline);
    if (object && object->magic == AVK_MAGIC_PIPELINE) {
        object->magic = 0;
        free(object);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateCommandPool(
    VkDevice device, const VkCommandPoolCreateInfo *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkCommandPool *pCommandPool)
{
    AVKDevice *owner = (AVKDevice *)device;
    AVKCommandPool *pool;
    if (!owner || owner->magic != AVK_MAGIC_DEVICE || !pCreateInfo ||
        !pCommandPool || pCreateInfo->sType != (VkStructureType)
        VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (pCreateInfo->queueFamilyIndex != 0 ||
        (pCreateInfo->flags & ~(VK_COMMAND_POOL_CREATE_TRANSIENT_BIT |
                               VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT))) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    pool = (AVKCommandPool *)avkAlloc(sizeof(*pool));
    if (!pool) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    pool->magic = AVK_MAGIC_POOL;
    pool->device = owner;
    *pCommandPool = (VkCommandPool)AVK_HANDLE(pool);
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyCommandPool(
    VkDevice device, VkCommandPool commandPool,
    const VkAllocationCallbacks *pAllocator)
{
    AVKCommandPool *pool;
    (void)device;
    (void)pAllocator;
    if (commandPool == VK_NULL_HANDLE) {
        return;
    }
    pool = AVK_OBJECT(commandPool, AVKCommandPool);
    if (pool && pool->magic == AVK_MAGIC_POOL) {
        pool->magic = 0;
        free(pool);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkAllocateCommandBuffers(
    VkDevice device, const VkCommandBufferAllocateInfo *pAllocateInfo,
    VkCommandBuffer *pCommandBuffers)
{
    AVKDevice *owner = (AVKDevice *)device;
    AVKCommandPool *pool;
    AVKCommandBuffer *command;
    uint32_t i;
    if (!owner || owner->magic != AVK_MAGIC_DEVICE || !pAllocateInfo ||
        !pCommandBuffers || pAllocateInfo->sType !=
        VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    pool = AVK_OBJECT(pAllocateInfo->commandPool, AVKCommandPool);
    if (!pool || pool->magic != AVK_MAGIC_POOL || pool->device != owner ||
        pAllocateInfo->level != VK_COMMAND_BUFFER_LEVEL_PRIMARY) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    for (i = 0; i < pAllocateInfo->commandBufferCount; ++i) {
        command = (AVKCommandBuffer *)avkAlloc(sizeof(*command));
        if (!command) {
            while (i > 0) {
                --i;
                command = (AVKCommandBuffer *)pCommandBuffers[i];
                command->magic = 0;
                free(command->commands);
                free(command);
                pCommandBuffers[i] = VK_NULL_HANDLE;
            }
            return VK_ERROR_OUT_OF_HOST_MEMORY;
        }
        command->magic = AVK_MAGIC_COMMAND;
        command->pool = pool;
        pCommandBuffers[i] = (VkCommandBuffer)command;
    }
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkFreeCommandBuffers(
    VkDevice device, VkCommandPool commandPool, uint32_t commandBufferCount,
    const VkCommandBuffer *pCommandBuffers)
{
    uint32_t i;
    AVKCommandBuffer *command;
    (void)device;
    (void)commandPool;
    if (!pCommandBuffers) {
        return;
    }
    for (i = 0; i < commandBufferCount; ++i) {
        command = (AVKCommandBuffer *)pCommandBuffers[i];
        if (command && command->magic == AVK_MAGIC_COMMAND) {
            command->magic = 0;
            free(command->commands);
            free(command);
        }
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkResetCommandBuffer(
    VkCommandBuffer commandBuffer, VkCommandBufferResetFlags flags)
{
    AVKCommandBuffer *command = (AVKCommandBuffer *)commandBuffer;
    (void)flags;
    if (!command || command->magic != AVK_MAGIC_COMMAND) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    command->commandCount = 0;
    command->recording = 0;
    command->executable = 0;
    command->recordingError = VK_SUCCESS;
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkBeginCommandBuffer(
    VkCommandBuffer commandBuffer, const VkCommandBufferBeginInfo *pBeginInfo)
{
    AVKCommandBuffer *command = (AVKCommandBuffer *)commandBuffer;
    if (!command || command->magic != AVK_MAGIC_COMMAND || !pBeginInfo ||
        pBeginInfo->sType != VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO ||
        pBeginInfo->pInheritanceInfo != NULL) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (command->recording ||
        (pBeginInfo->flags & ~(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT))) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    command->commandCount = 0;
    command->recording = 1;
    command->executable = 0;
    command->recordingError = VK_SUCCESS;
    return VK_SUCCESS;
}

static void avkRecord(VkCommandBuffer commandBuffer, const AVKCommand *item)
{
    AVKCommandBuffer *command = (AVKCommandBuffer *)commandBuffer;
    AVKCommand *grown;
    uint32_t capacity;
    if (!command || command->magic != AVK_MAGIC_COMMAND || !command->recording) {
        return;
    }
    if (command->recordingError != VK_SUCCESS) {
        return;
    }
    if (command->commandCount >= AVK_MAX_COMMANDS) {
        command->recordingError = VK_ERROR_OUT_OF_HOST_MEMORY;
        return;
    }
    if (command->commandCount == command->commandCapacity) {
        capacity = command->commandCapacity ? command->commandCapacity * 2 : 32;
        grown = (AVKCommand *)realloc(command->commands,
                                     capacity * sizeof(*grown));
        if (!grown) {
            command->recordingError = VK_ERROR_OUT_OF_HOST_MEMORY;
            return;
        }
        command->commands = grown;
        command->commandCapacity = capacity;
    }
    command->commands[command->commandCount++] = *item;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEndCommandBuffer(VkCommandBuffer commandBuffer)
{
    AVKCommandBuffer *command = (AVKCommandBuffer *)commandBuffer;
    VkResult result;
    if (!command || command->magic != AVK_MAGIC_COMMAND || !command->recording) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    result = command->recordingError;
    command->recording = 0;
    command->executable = result == VK_SUCCESS;
    return result;
}

VKAPI_ATTR void VKAPI_CALL vkCmdBindAmigaSurfaceAMIGAVK(
    VkCommandBuffer commandBuffer, VkSurfaceAMIGAVK surface)
{
    AVKCommand item;
    AVKSurface *object = AVK_OBJECT(surface, AVKSurface);
    memset(&item, 0, sizeof(item));
    item.type = AVK_CMD_SURFACE;
    item.u.surface = object;
    avkRecord(commandBuffer, &item);
}

VKAPI_ATTR void VKAPI_CALL vkCmdClearAmigaSurfaceAMIGAVK(
    VkCommandBuffer commandBuffer, const VkClearColorValue *pColour)
{
    AVKCommand item;
    memset(&item, 0, sizeof(item));
    item.type = AVK_CMD_CLEAR;
    if (pColour) {
        item.u.clear = *pColour;
    }
    avkRecord(commandBuffer, &item);
}

VKAPI_ATTR void VKAPI_CALL vkCmdBindPipeline(
    VkCommandBuffer commandBuffer, VkPipelineBindPoint pipelineBindPoint,
    VkPipeline pipeline)
{
    AVKCommand item;
    memset(&item, 0, sizeof(item));
    if (pipelineBindPoint != VK_PIPELINE_BIND_POINT_GRAPHICS) {
        return;
    }
    item.type = AVK_CMD_PIPELINE;
    item.u.pipeline = AVK_OBJECT(pipeline, AVKPipeline);
    avkRecord(commandBuffer, &item);
}

VKAPI_ATTR void VKAPI_CALL vkCmdBindVertexBuffers(
    VkCommandBuffer commandBuffer, uint32_t firstBinding, uint32_t bindingCount,
    const VkBuffer *pBuffers, const VkDeviceSize *pOffsets)
{
    AVKCommand item;
    if (firstBinding != 0 || bindingCount != 1 || !pBuffers || !pOffsets) {
        return;
    }
    memset(&item, 0, sizeof(item));
    item.type = AVK_CMD_VERTEX_BUFFER;
    item.u.vertex.buffer = AVK_OBJECT(pBuffers[0], AVKBuffer);
    item.u.vertex.offset = pOffsets[0];
    avkRecord(commandBuffer, &item);
}

VKAPI_ATTR void VKAPI_CALL vkCmdSetViewport(
    VkCommandBuffer commandBuffer, uint32_t firstViewport,
    uint32_t viewportCount, const VkViewport *pViewports)
{
    AVKCommand item;
    if (firstViewport != 0 || viewportCount != 1 || !pViewports) {
        return;
    }
    memset(&item, 0, sizeof(item));
    item.type = AVK_CMD_VIEWPORT;
    item.u.viewport = pViewports[0];
    avkRecord(commandBuffer, &item);
}

VKAPI_ATTR void VKAPI_CALL vkCmdSetScissor(
    VkCommandBuffer commandBuffer, uint32_t firstScissor,
    uint32_t scissorCount, const VkRect2D *pScissors)
{
    AVKCommand item;
    if (firstScissor != 0 || scissorCount != 1 || !pScissors) {
        return;
    }
    memset(&item, 0, sizeof(item));
    item.type = AVK_CMD_SCISSOR;
    item.u.scissor = pScissors[0];
    avkRecord(commandBuffer, &item);
}

VKAPI_ATTR void VKAPI_CALL vkCmdDraw(
    VkCommandBuffer commandBuffer, uint32_t vertexCount,
    uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
{
    AVKCommand item;
    memset(&item, 0, sizeof(item));
    item.type = AVK_CMD_DRAW;
    item.u.draw.vertices = vertexCount;
    item.u.draw.instances = instanceCount;
    item.u.draw.firstVertex = firstVertex;
    item.u.draw.firstInstance = firstInstance;
    avkRecord(commandBuffer, &item);
}

static VkResult avkExecuteCommandBuffer(AVKQueue *queue,
                                        AVKCommandBuffer *command)
{
    AVKSurface *surface = NULL;
    AVKPipeline *pipeline = NULL;
    AVKBuffer *buffer = NULL;
    VkDeviceSize vertexOffset = 0;
    VkViewport viewport;
    VkRect2D scissor;
    int haveViewport = 0;
    int haveScissor = 0;
    uint32_t i;

    if (!command || command->magic != AVK_MAGIC_COMMAND || !command->executable ||
        command->recording || command->pool->device != queue->device) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    memset(&viewport, 0, sizeof(viewport));
    memset(&scissor, 0, sizeof(scissor));

    for (i = 0; i < command->commandCount; ++i) {
        const AVKCommand *item = &command->commands[i];
        switch (item->type) {
        case AVK_CMD_SURFACE:
            surface = item->u.surface;
            if (!surface || surface->magic != AVK_MAGIC_SURFACE ||
                surface->instance != queue->device->instance) {
                return VK_ERROR_SURFACE_LOST_KHR;
            }
            haveViewport = 0;
            haveScissor = 0;
            break;

        case AVK_CMD_CLEAR: {
            uint32_t count;
            uint32_t pixelIndex;
            uint32_t pixel;
            if (!surface) {
                return VK_ERROR_INITIALIZATION_FAILED;
            }
            pixel = ((uint32_t)avkClampByte(item->u.clear.float32[3]) << 24) |
                    ((uint32_t)avkClampByte(item->u.clear.float32[0]) << 16) |
                    ((uint32_t)avkClampByte(item->u.clear.float32[1]) << 8) |
                    (uint32_t)avkClampByte(item->u.clear.float32[2]);
            count = surface->width * surface->height;
            for (pixelIndex = 0; pixelIndex < count; ++pixelIndex) {
                surface->pixels[pixelIndex] = pixel;
            }
            break;
        }

        case AVK_CMD_PIPELINE:
            pipeline = item->u.pipeline;
            if (!pipeline || pipeline->magic != AVK_MAGIC_PIPELINE ||
                pipeline->device != queue->device) {
                return VK_ERROR_INITIALIZATION_FAILED;
            }
            break;

        case AVK_CMD_VERTEX_BUFFER:
            buffer = item->u.vertex.buffer;
            vertexOffset = item->u.vertex.offset;
            if (!buffer || buffer->magic != AVK_MAGIC_BUFFER || !buffer->memory ||
                buffer->device != queue->device) {
                return VK_ERROR_INITIALIZATION_FAILED;
            }
            break;

        case AVK_CMD_VIEWPORT:
            viewport = item->u.viewport;
            haveViewport = 1;
            break;

        case AVK_CMD_SCISSOR:
            scissor = item->u.scissor;
            haveScissor = 1;
            break;

        case AVK_CMD_DRAW: {
            uint32_t triangle;
            uint64_t firstByte;
            uint64_t lastByte;
            const uint8_t *vertexData;
            if (!surface || !pipeline || !buffer || !haveViewport || !haveScissor) {
                avkSetError("draw requires surface, pipeline, vertex buffer, viewport and scissor");
                return VK_ERROR_INITIALIZATION_FAILED;
            }
            if (item->u.draw.instances != 1 || item->u.draw.firstInstance != 0 ||
                item->u.draw.vertices == 0 ||
                item->u.draw.vertices % 3 != 0) {
                avkSetError("only one instance and complete triangle lists are supported");
                return VK_ERROR_FEATURE_NOT_PRESENT;
            }
            if ((vertexOffset & 3) != 0) {
                return VK_ERROR_INITIALIZATION_FAILED;
            }
            firstByte = (uint64_t)buffer->memoryOffset + vertexOffset +
                        (uint64_t)item->u.draw.firstVertex * 24U;
            lastByte = firstByte + (uint64_t)item->u.draw.vertices * 24U;
            if (lastByte > (uint64_t)buffer->memoryOffset + buffer->size ||
                lastByte > buffer->memory->size) {
                avkSetError("draw reads beyond the bound vertex buffer");
                return VK_ERROR_INITIALIZATION_FAILED;
            }
            vertexData = buffer->memory->data + (uint32_t)firstByte;
            for (triangle = 0; triangle < item->u.draw.vertices / 3; ++triangle) {
                float vertices[18];
                VkResult result;
                memcpy(vertices, vertexData + triangle * 3U * 24U,
                       sizeof(vertices));
                result = avkRasterizeTriangle(surface, pipeline, vertices,
                                              &viewport, &scissor);
                if (result != VK_SUCCESS) {
                    return result;
                }
            }
            break;
        }
        }
    }
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueueSubmit(
    VkQueue queue, uint32_t submitCount, const VkSubmitInfo *pSubmits,
    VkFence fence)
{
    AVKQueue *object = (AVKQueue *)queue;
    uint32_t i;
    uint32_t j;
    VkResult result;
    if (!object || object->magic != AVK_MAGIC_QUEUE) {
        return VK_ERROR_DEVICE_LOST;
    }
    if (fence != VK_NULL_HANDLE) {
        avkSetError("fences are not supported; use vkQueueWaitIdle");
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    if (submitCount != 0 && !pSubmits) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    for (i = 0; i < submitCount; ++i) {
        if (pSubmits[i].sType != VK_STRUCTURE_TYPE_SUBMIT_INFO ||
            pSubmits[i].waitSemaphoreCount != 0 ||
            pSubmits[i].signalSemaphoreCount != 0) {
            avkSetError("semaphores and timeline synchronisation are not supported");
            return VK_ERROR_FEATURE_NOT_PRESENT;
        }
        if (pSubmits[i].commandBufferCount != 0 &&
            !pSubmits[i].pCommandBuffers) {
            return VK_ERROR_INITIALIZATION_FAILED;
        }
        for (j = 0; j < pSubmits[i].commandBufferCount; ++j) {
            result = avkExecuteCommandBuffer(
                object, (AVKCommandBuffer *)pSubmits[i].pCommandBuffers[j]);
            if (result != VK_SUCCESS) {
                return result;
            }
        }
    }
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateAmigaSurfaceAMIGAVK(
    VkInstance instance, const VkAmigaSurfaceCreateInfoAMIGAVK *pCreateInfo,
    const VkAllocationCallbacks *pAllocator, VkSurfaceAMIGAVK *pSurface)
{
    AVKInstance *owner = (AVKInstance *)instance;
    AVKSurface *surface;
    VkResult result;
    uint64_t bytes;
    if (!owner || owner->magic != AVK_MAGIC_INSTANCE || !pCreateInfo ||
        !pSurface || pCreateInfo->sType != (VkStructureType)
        VK_STRUCTURE_TYPE_AMIGA_SURFACE_CREATE_INFO_AMIGAVK) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (avkAllocatorUnsupported(pAllocator)) {
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    surface = (AVKSurface *)avkAlloc(sizeof(*surface));
    if (!surface) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    surface->magic = AVK_MAGIC_SURFACE;
    surface->instance = owner;
    surface->backend = pCreateInfo->backend;
    surface->width = pCreateInfo->width;
    surface->height = pCreateInfo->height;
    result = avkPlatformCreateSurface(surface, pCreateInfo);
    if (result != VK_SUCCESS) {
        free(surface);
        return result;
    }
    if (surface->width == 0 || surface->height == 0 ||
        surface->width > 4096 || surface->height > 4096) {
        if (surface->destroyPlatform) {
            surface->destroyPlatform(surface);
        }
        free(surface);
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    surface->pitch = surface->width * 4U;
    bytes = (uint64_t)surface->pitch * surface->height;
    surface->pixels = (uint32_t *)avkAlloc((size_t)bytes);
    if (!surface->pixels) {
        if (surface->destroyPlatform) {
            surface->destroyPlatform(surface);
        }
        free(surface);
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    *pSurface = (VkSurfaceAMIGAVK)AVK_HANDLE(surface);
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyAmigaSurfaceAMIGAVK(
    VkInstance instance, VkSurfaceAMIGAVK surface,
    const VkAllocationCallbacks *pAllocator)
{
    AVKSurface *object;
    (void)instance;
    (void)pAllocator;
    if (surface == VK_NULL_HANDLE) {
        return;
    }
    object = AVK_OBJECT(surface, AVKSurface);
    if (object && object->magic == AVK_MAGIC_SURFACE) {
        object->magic = 0;
        if (object->destroyPlatform) {
            object->destroyPlatform(object);
        }
        free(object->pixels);
        free(object);
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentAmigaAMIGAVK(
    VkQueue queue, VkSurfaceAMIGAVK surface)
{
    AVKQueue *queueObject = (AVKQueue *)queue;
    AVKSurface *surfaceObject = AVK_OBJECT(surface, AVKSurface);
    if (!queueObject || queueObject->magic != AVK_MAGIC_QUEUE ||
        !surfaceObject || surfaceObject->magic != AVK_MAGIC_SURFACE ||
        surfaceObject->instance != queueObject->device->instance ||
        !surfaceObject->present) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    return surfaceObject->present(surfaceObject);
}

VKAPI_ATTR VkBool32 VKAPI_CALL vkAmigaSurfaceShouldCloseAMIGAVK(
    VkSurfaceAMIGAVK surface)
{
    AVKSurface *object = AVK_OBJECT(surface, AVKSurface);
    if (!object || object->magic != AVK_MAGIC_SURFACE) {
        return VK_TRUE;
    }
    return object->shouldClose ? object->shouldClose(object) : VK_FALSE;
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetAmigaSurfaceSizeAMIGAVK(
    VkSurfaceAMIGAVK surface, uint32_t *pWidth, uint32_t *pHeight)
{
    AVKSurface *object = AVK_OBJECT(surface, AVKSurface);
    if (!object || object->magic != AVK_MAGIC_SURFACE || !pWidth || !pHeight) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    *pWidth = object->width;
    *pHeight = object->height;
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkReadAmigaSurfaceAMIGAVK(
    VkSurfaceAMIGAVK surface, uint32_t *pPixels, size_t pixelCount)
{
    AVKSurface *object = AVK_OBJECT(surface, AVKSurface);
    size_t required;
    if (!object || object->magic != AVK_MAGIC_SURFACE || !pPixels) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    required = (size_t)object->width * object->height;
    if (pixelCount < required) {
        return VK_INCOMPLETE;
    }
    memcpy(pPixels, object->pixels, required * sizeof(uint32_t));
    return VK_SUCCESS;
}
