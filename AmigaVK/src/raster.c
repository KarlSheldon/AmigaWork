#include "internal.h"

#include <math.h>

uint8_t avkClampByte(float value)
{
    if (!(value > 0.0f)) {
        return 0;
    }
    if (value >= 1.0f) {
        return 255;
    }
    return (uint8_t)(value * 255.0f + 0.5f);
}

static float avkEdge(float ax, float ay, float bx, float by,
                     float px, float py)
{
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

static float avkMin3(float a, float b, float c)
{
    float value = a < b ? a : b;
    return value < c ? value : c;
}

static float avkMax3(float a, float b, float c)
{
    float value = a > b ? a : b;
    return value > c ? value : c;
}

VkResult avkRasterizeTriangle(AVKSurface *surface,
                              const AVKPipeline *pipeline,
                              const float v[18],
                              const VkViewport *viewport,
                              const VkRect2D *scissor)
{
    float x0, y0, x1, y1, x2, y2;
    float area;
    float minimumX, minimumY, maximumX, maximumY;
    int32_t left, top, right, bottom;
    int32_t scissorLeft, scissorTop, scissorRight, scissorBottom;
    int32_t x, y;
    int front;

    if (!surface || !surface->pixels || !pipeline || !v || !viewport ||
        !scissor || viewport->width <= 0.0f || viewport->height <= 0.0f ||
        viewport->minDepth != 0.0f || viewport->maxDepth != 1.0f) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    x0 = viewport->x + (v[0] + 1.0f) * 0.5f * viewport->width;
    y0 = viewport->y + (v[1] + 1.0f) * 0.5f * viewport->height;
    x1 = viewport->x + (v[6] + 1.0f) * 0.5f * viewport->width;
    y1 = viewport->y + (v[7] + 1.0f) * 0.5f * viewport->height;
    x2 = viewport->x + (v[12] + 1.0f) * 0.5f * viewport->width;
    y2 = viewport->y + (v[13] + 1.0f) * 0.5f * viewport->height;
    area = avkEdge(x0, y0, x1, y1, x2, y2);
    if (area == 0.0f || area != area) {
        return VK_SUCCESS;
    }

    /* A positive viewport height maps Vulkan NDC Y down the screen. */
    front = pipeline->frontFace == VK_FRONT_FACE_COUNTER_CLOCKWISE ?
        (area < 0.0f) : (area > 0.0f);
    if ((pipeline->cullMode == VK_CULL_MODE_BACK_BIT && !front) ||
        (pipeline->cullMode == VK_CULL_MODE_FRONT_BIT && front)) {
        return VK_SUCCESS;
    }

    scissorLeft = scissor->offset.x;
    scissorTop = scissor->offset.y;
    scissorRight = scissorLeft + (int32_t)scissor->extent.width;
    scissorBottom = scissorTop + (int32_t)scissor->extent.height;
    if (scissorLeft < 0) scissorLeft = 0;
    if (scissorTop < 0) scissorTop = 0;
    if (scissorRight > (int32_t)surface->width)
        scissorRight = (int32_t)surface->width;
    if (scissorBottom > (int32_t)surface->height)
        scissorBottom = (int32_t)surface->height;
    if (scissorRight <= scissorLeft || scissorBottom <= scissorTop) {
        return VK_SUCCESS;
    }

    minimumX = avkMax3(avkMin3(x0, x1, x2), (float)scissorLeft, 0.0f);
    minimumY = avkMax3(avkMin3(y0, y1, y2), (float)scissorTop, 0.0f);
    maximumX = avkMin3(avkMax3(x0, x1, x2), (float)scissorRight,
                       (float)surface->width);
    maximumY = avkMin3(avkMax3(y0, y1, y2), (float)scissorBottom,
                       (float)surface->height);
    left = (int32_t)minimumX;
    top = (int32_t)minimumY;
    right = (int32_t)maximumX;
    bottom = (int32_t)maximumY;
    if ((float)left < minimumX) ++left;
    if ((float)top < minimumY) ++top;

    for (y = top; y < bottom; ++y) {
        float py = (float)y + 0.5f;
        uint32_t *row = surface->pixels + (uint32_t)y * surface->width;
        for (x = left; x < right; ++x) {
            float px = (float)x + 0.5f;
            float w0 = avkEdge(x1, y1, x2, y2, px, py);
            float w1 = avkEdge(x2, y2, x0, y0, px, py);
            float w2 = avkEdge(x0, y0, x1, y1, px, py);
            int inside = area > 0.0f ?
                (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) :
                (w0 <= 0.0f && w1 <= 0.0f && w2 <= 0.0f);
            if (inside) {
                float inverseArea = 1.0f / area;
                float b0 = w0 * inverseArea;
                float b1 = w1 * inverseArea;
                float b2 = w2 * inverseArea;
                float red = b0 * v[2] + b1 * v[8] + b2 * v[14];
                float green = b0 * v[3] + b1 * v[9] + b2 * v[15];
                float blue = b0 * v[4] + b1 * v[10] + b2 * v[16];
                float alpha = b0 * v[5] + b1 * v[11] + b2 * v[17];
                row[x] = ((uint32_t)avkClampByte(alpha) << 24) |
                         ((uint32_t)avkClampByte(red) << 16) |
                         ((uint32_t)avkClampByte(green) << 8) |
                         (uint32_t)avkClampByte(blue);
            }
        }
    }
    return VK_SUCCESS;
}
