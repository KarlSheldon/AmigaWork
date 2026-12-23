# AmigaVK 0.1 API support

This file is the authoritative support list. AmigaVK is source-level Vulkan-style infrastructure for a small native renderer, not a conformant Vulkan 1.0 implementation.

## Core entry points implemented

### Instance and physical device

- `vkCreateInstance`, `vkDestroyInstance`
- `vkEnumerateInstanceExtensionProperties`
- `vkEnumeratePhysicalDevices` — exactly one CPU device
- `vkGetPhysicalDeviceProperties`
- `vkGetPhysicalDeviceFeatures` — all optional features are false
- `vkGetPhysicalDeviceMemoryProperties` — one host-visible, host-coherent memory type
- `vkGetPhysicalDeviceQueueFamilyProperties` — one family, one graphics/transfer queue
- `vkEnumerateDeviceExtensionProperties` — no device extensions

Only instance extension `VK_AMIGAVK_amiga_surface` is accepted. Validation layers and custom allocation callbacks are rejected. The application API version must be Vulkan 1.0 or zero.

### Device and queue

- `vkCreateDevice`, `vkDestroyDevice`, `vkGetDeviceQueue`
- `vkDeviceWaitIdle`, `vkQueueWaitIdle`
- `vkQueueSubmit` — primary command buffers, no semaphores and a null fence

Execution is synchronous: submission completes CPU rendering before returning. Wait-idle calls therefore have no outstanding asynchronous work to drain.

### Vertex buffers and memory

- `vkCreateBuffer`, `vkDestroyBuffer`, `vkGetBufferMemoryRequirements`
- `vkAllocateMemory`, `vkFreeMemory`, `vkBindBufferMemory`
- `vkMapMemory`, `vkUnmapMemory`

Buffers must be exclusive-sharing vertex buffers. Other usage bits may be present but add no functionality. One memory type is exposed. Maximum individual allocation is 64 MiB, still subject to actual free memory. Memory offsets and vertex binding offsets must be four-byte aligned.

### Commands and pipeline

- `vkCreateCommandPool`, `vkDestroyCommandPool`
- `vkAllocateCommandBuffers`, `vkFreeCommandBuffers`
- `vkBeginCommandBuffer`, `vkEndCommandBuffer`, `vkResetCommandBuffer`
- `vkCmdBindPipeline`
- `vkCmdBindVertexBuffers` — binding zero, one tightly packed buffer
- `vkCmdSetViewport` — viewport zero, positive width/height, depth range 0..1
- `vkCmdSetScissor` — scissor zero
- `vkCmdDraw` — one instance, triangle-list vertex count divisible by three
- `vkDestroyPipeline`

The pipeline is created by the AmigaVK extension described below. It implements:

- Filled triangles only.
- Vertex positions in Vulkan-style NDC x/y; positive viewport height maps NDC y down the display.
- Per-vertex colour interpolation.
- Scissor and viewport rectangle clipping.
- No culling, front culling, or back culling with CCW/CW front-face selection.
- Straight colour replacement; alpha is stored but not blended.

Each vertex is exactly six 32-bit floats, 24 bytes total:

```c
struct AmigaVKVertex {
    float x, y;
    float red, green, blue, alpha;
};
```

Colour values are clamped to 0..1 during clear/output. There is no depth, perspective divide, clipping against a near plane, texture sampling, or fragment shader.

## `VK_AMIGAVK_amiga_surface` extension

Declared in `include/amigavk.h`:

- `vkCreateAmigaSurfaceAMIGAVK`, `vkDestroyAmigaSurfaceAMIGAVK`
- `vkGetAmigaSurfaceSizeAMIGAVK`
- `vkCreateAmigaPipelineAMIGAVK` — creates the built-in position/colour pipeline
- `vkCmdBindAmigaSurfaceAMIGAVK` — records the render target
- `vkCmdClearAmigaSurfaceAMIGAVK` — records a full-target clear
- `vkQueuePresentAmigaAMIGAVK` — presents the current internal framebuffer
- `vkAmigaSurfaceShouldCloseAMIGAVK` — drains Intuition input and reports ESC/close
- `vkReadAmigaSurfaceAMIGAVK` — copies numeric `0xAARRGGBB` pixels for diagnostics
- `vkGetAmigaLastErrorAMIGAVK` — process-global diagnostic text

A command buffer containing a draw must bind a surface, pipeline, vertex buffer, viewport, and scissor before that draw. A surface belongs to the instance and device/queue that created it. Objects must be destroyed by the application in dependency order.

## Deliberately unsupported

There is no implementation of standard `VkImage`, `VkImageView`, `VkRenderPass`, `VkFramebuffer`, standard `VkSwapchainKHR`, descriptor sets, standard graphics/compute pipeline creation, shader modules, SPIR-V execution, textures, samplers, depth/stencil buffers, blending, multisampling, geometry/tessellation/compute shaders, secondary command buffers, events, queries, fences, semaphores, pipeline caches, sparse memory, multiple queues, or multi-threaded access.

AmigaVK does not export the Vulkan loader/ICD negotiation interface and must be linked directly. Passing standard Vulkan applications to it is not expected to work. `vkGetInstanceProcAddr` and `vkGetDeviceProcAddr` are not supplied.

## Backends

- `VK_AMIGA_BACKEND_AGA_AMIGAVK`: 320×256 or 320×200, RGB 3:3:2 indexed output through `WriteChunkyPixels()`.
- `VK_AMIGA_BACKEND_RTG_AMIGAVK`: exact requested CyberGraphX mode, at least 320×200, 16-bit fallback from 32-bit, ARGB upload through `WritePixelArray()`.
- `VK_AMIGA_BACKEND_HEADLESS_AMIGAVK`: host regression-test build only; no Amiga display is opened.
- `VK_AMIGA_BACKEND_AUTO_AMIGAVK`: RTG when CyberGraphX is present, otherwise AGA.

The API uses Khronos Vulkan-Headers 1.3.275 for base C types and declarations. That does not imply support for Vulkan 1.3 features.
