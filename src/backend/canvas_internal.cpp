#include "canvas_internal.h"
#include <stdlib.h>
#include <string.h>

#if defined(_M_X64) || defined(__SSE2__)
#define NK_CANVAS_SSE2 1
#include <emmintrin.h>
#else
#define NK_CANVAS_SSE2 0
#endif

void NkCanvasVertexBufferAllocator::init() {
    vertexBuffers = (NkCanvasVertexBuffer**)nk::utils::memZeroAlloc(
        NK_CANVAS_MAX_VERTEX_BUFFERS, sizeof(NkCanvasVertexBuffer*));
    vertexBufferNum = 0;
    vertexBufferMax = 0;
    vertexBufferCapacity = NK_CANVAS_MAX_VERTEX_BUFFERS;
}

void NkCanvasVertexBufferAllocator::destroy() {
    for (uint32_t index = 0; index < vertexBufferMax; ++index) {
        NkCanvasVertexBuffer* vertexBuffer = vertexBuffers[index];
        if (!vertexBuffer->backendOwnsVertices) {
            nk::utils::memFree(vertexBuffer->vertices);
        }
        nk::canvas_internal::destroyVertexBuffer(vertexBuffer);
        nk::utils::memFree(vertexBuffer);
    }
    nk::utils::memFree(vertexBuffers);
}

void NkCanvasVertexBufferAllocator::reset() { vertexBufferNum = 0; }

NkCanvasVertexBuffer* NkCanvasVertexBufferAllocator::allocate() {
    if (vertexBufferNum == vertexBufferMax) {
        if (vertexBufferMax == vertexBufferCapacity) {
            NkCanvasVertexBuffer** newVertexBuffers =
                (NkCanvasVertexBuffer**)nk::utils::memRealloc(
                    vertexBuffers, (size_t)vertexBufferCapacity * 2 *
                                       sizeof(NkCanvasVertexBuffer*));
            if (!newVertexBuffers) {
                NK_PANIC("Error: Failed to allocate vertex buffers.");
                return nullptr;
            }
            vertexBuffers = newVertexBuffers;
            vertexBufferCapacity *= 2;
        }
        NkCanvasVertexBuffer* vertexBuffer =
            (NkCanvasVertexBuffer*)nk::utils::memZeroAlloc(
                1, sizeof(NkCanvasVertexBuffer));
        if (!vertexBuffer) {
            NK_PANIC("Error: Failed to allocate vertex buffer.");
            return nullptr;
        }
        nk::canvas_internal::initVertexBuffer(vertexBuffer);
        if (!vertexBuffer->vertices) {
            vertexBuffer->vertices = (NkCanvasElement*)nk::utils::memRealloc(
                nullptr,
                NK_CANVAS_MAX_DRAW_VERTS_PER_BUFFER * sizeof(NkCanvasElement));
            vertexBuffer->backendOwnsVertices = false;
        }
        vertexBuffers[vertexBufferMax++] = vertexBuffer;
    }
    NkCanvasVertexBuffer* vertexBuffer = vertexBuffers[vertexBufferNum++];
    vertexBuffer->vertexCount = 0;
    return vertexBuffer;
}

void NkCanvasDrawBatchInternalArray::init() {
    drawBatches = (NkCanvasDrawBatchInternal*)nk::utils::memZeroAlloc(
        NK_CANVAS_MAX_BATCHES, sizeof(NkCanvasDrawBatchInternal));
    drawBatchNum = 0;
    drawBatchMax = NK_CANVAS_MAX_BATCHES;
}

void NkCanvasDrawBatchInternalArray::destroy() {
    nk::utils::memFree(drawBatches);
}

void NkCanvasDrawBatchInternalArray::reset() { drawBatchNum = 0; }

void NkCanvasDrawBatchInternalArray::add(
    const NkCanvasDrawBatchInternal& drawBatch) {
    if (drawBatchNum == drawBatchMax) {
        NkCanvasDrawBatchInternal* newDrawBatches =
            (NkCanvasDrawBatchInternal*)nk::utils::memRealloc(
                drawBatches,
                (size_t)drawBatchMax * 2 * sizeof(NkCanvasDrawBatchInternal));
        if (!newDrawBatches) {
            NK_PANIC("Error: Failed to allocate draw batches.");
            return;
        }
        drawBatches = newDrawBatches;
        drawBatchMax *= 2;
    }
    drawBatches[drawBatchNum++] = drawBatch;
}

NkCanvasDrawBatchInternal* NkCanvasDrawBatchInternalArray::last() {
    if (drawBatchNum > 0) {
        return &drawBatches[drawBatchNum - 1];
    }
    return nullptr;
}

void NkCanvasBase::init(NkCanvas* canvas, float width, float height) {
    for (uint32_t index = 0; index < NK_CANVAS_MAX_FRAMES; ++index) {
        vertexBufferAllocator[index].init();
        drawBatchArray[index].init();
        nk::canvas_internal::initFrameSyncPoint(&gpuFrameSyncPoint[index]);
    }
#if NK_CANVAS_INSTANCED_SPRITES
    indices = nullptr;
    gpuIndexBuffer = nullptr;
#else
    indices = (uint32_t*)nk::utils::memZeroAlloc(NK_CANVAS_MAX_INDICES,
                                                 NK_CANVAS_INDEX_SIZE);

    if (!indices) {
        NK_PANIC("Error: Failed to allocate resource for canvas.");
        return;
    }

    for (uint32_t index = 0, vertex = 0; index < NK_CANVAS_MAX_INDICES;
         index += NK_CANVAS_INDICES_PER_QUAD) {
        uint32_t v0 = vertex;
        uint32_t v1 = vertex + 1;
        uint32_t v2 = vertex + 2;
        uint32_t v3 = vertex + 3;
        indices[index + 0] = v0;
        indices[index + 1] = v1;
        indices[index + 2] = v2;
        indices[index + 3] = v0;
        indices[index + 4] = v2;
        indices[index + 5] = v3;
        vertex += 4;
    }
    nk::canvas_internal::initIndexBuffer(&gpuIndexBuffer);
#endif
    whiteImage = nullptr;
    resolution[0] = width;
    resolution[1] = height;
    currVertexBuffer = nullptr;
    lastOriginX = 0.0f;
    lastOriginY = 0.0f;
    lastOrigin = 0;
    lastFrameIndex = 0;
    currentFrame = 1;
    matrixStack.init();
    currDrawBatch = nullptr;
    this->canvas = canvas;
#if NK_CANVAS_TEXTURE_ATLAS_ENABLED
    frameTextureAtlas.init(NK_CANVAS_TEXTURE_ATLAS_WIDTH,
                           NK_CANVAS_TEXTURE_ATLAS_HEIGHT);
#endif
}

void NkCanvasBase::destroy(NkCanvas* canvas) {
    for (uint32_t index = 0; index < NK_CANVAS_MAX_FRAMES; ++index) {
        nk::canvas_internal::waitFrameSyncPoint(gpuFrameSyncPoint[index],
                                                gpuFrameWaitValue[index]);
        vertexBufferAllocator[index].destroy();
        drawBatchArray[index].destroy();
        nk::canvas_internal::destroyFrameSyncPoint(&gpuFrameSyncPoint[index]);
    }

#if NK_CANVAS_TEXTURE_ATLAS_ENABLED
    frameTextureAtlas.destroy();
    nk::canvas_internal::destroyTextureAtlasResource(frameTextureAtlas);
#endif
#if !NK_CANVAS_INSTANCED_SPRITES
    nk::canvas_internal::destroyIndexBuffer(&gpuIndexBuffer);
    nk::utils::memFree(indices);
#endif
    nk::canvas::destroyImage(canvas, whiteImage);
}

void NkCanvasBase::waitCurrentFrame() {
    nk::canvas_internal::waitFrameSyncPoint(
        gpuFrameSyncPoint[currentFrameIndex],
        gpuFrameWaitValue[currentFrameIndex]);
}

void NkCanvasBase::signalCurrentFrame() {
    nk::canvas_internal::signalFrameSyncPoint(
        canvas, gpuFrameSyncPoint[currentFrameIndex], currentFrame);
    gpuFrameWaitValue[currentFrameIndex] = currentFrame;
}

NkCanvasVertexBuffer* NkCanvasBase::allocateVertexBuffer() {
    NkCanvasVertexBuffer* vertexBuffer =
        vertexBufferAllocator[currentFrameIndex].allocate();
    vertexBuffer->vertexCount = 0;
    return vertexBuffer;
}

const void* NkCanvasBase::indexBufferData() const {
    return (const void*)indices;
}

#if NK_CANVAS_INSTANCED_SPRITES
static inline uint16_t floatToHalf(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    uint32_t sign = (bits >> 16) & 0x8000;
    int32_t exponent = (int32_t)((bits >> 23) & 0xff) - 112;
    uint32_t mantissa = bits & 0x7fffff;
    if (exponent <= 0)
        return (uint16_t)sign;
    if (exponent >= 31)
        return (uint16_t)(sign | 0x7c00);
    uint32_t half = sign | ((uint32_t)exponent << 10) | (mantissa >> 13);
    return (uint16_t)(half + ((mantissa >> 12) & 1));
}
#endif

void NkCanvasBase::pushSprite(float x, float y, float width, float height,
                              float originX, float originY, float rotation,
                              float u0, float v0, float u1, float v1,
                              uint32_t color, NkImage* image) {
    NK_ASSERT(image != nullptr, "Error: Passing null image to canvas");
    if (!currVertexBuffer ||
        currVertexBuffer->vertexCount + NK_CANVAS_ELEMENTS_PER_QUAD >
            NK_CANVAS_MAX_DRAW_VERTS_PER_BUFFER) {
        bool shouldAddNewBatch = currVertexBuffer != nullptr;
        currVertexBuffer = allocateVertexBuffer();
        if (shouldAddNewBatch) {
            currDrawBatch = nextDrawBatch(image);
        }
    }

    if (!currDrawBatch
#if !NK_CANVAS_TEXTURE_ATLAS_ENABLED && !NK_CANVAS_BINDLESS_RESOURCE_ENABLED
        || currDrawBatch->image != image
#endif
    ) {
        currDrawBatch = nextDrawBatch(image);
    }

#if NK_CANVAS_BINDLESS_RESOURCE_ENABLED
    uint32_t textureId = nk::canvas_internal::addImageToTable(canvas, image);
#elif NK_CANVAS_INSTANCED_SPRITES
    uint32_t textureId = 0;
#endif

    const NkCanvasMatrix& m = currentMatrix();
#if NK_CANVAS_INSTANCED_SPRITES
    if (originX != lastOriginX || originY != lastOriginY) {
        lastOriginX = originX;
        lastOriginY = originY;
        lastOrigin = (uint32_t)floatToHalf(originX) |
                     ((uint32_t)floatToHalf(originY) << 16);
    }
#if NK_CANVAS_SSE2
    float* dst = (float*)allocElements();
    __m128 originBits = _mm_castsi128_ps(_mm_cvtsi32_si128((int)lastOrigin));
    __m128i colorTexture = _mm_unpacklo_epi32(
        _mm_cvtsi32_si128((int)color), _mm_cvtsi32_si128((int)textureId));
    _mm_store_ps(dst, _mm_loadu_ps(m.components));
    _mm_store_ps(dst + 4, _mm_setr_ps(m.a * x + m.c * y + m.tx,
                                      m.b * x + m.d * y + m.ty, width, height));
    _mm_store_ps(dst + 8, _mm_movelh_ps(
                              _mm_unpacklo_ps(originBits, _mm_set_ss(rotation)),
                              _mm_unpacklo_ps(_mm_set_ss(u0), _mm_set_ss(v0))));
    _mm_store_ps(dst + 12,
                 _mm_movelh_ps(_mm_unpacklo_ps(_mm_set_ss(u1), _mm_set_ss(v1)),
                               _mm_castsi128_ps(colorTexture)));
#else
    NkCanvasSprite* sprite = allocElements();
    sprite->transform[0] = m.a;
    sprite->transform[1] = m.b;
    sprite->transform[2] = m.c;
    sprite->transform[3] = m.d;
    sprite->transform[4] = m.a * x + m.c * y + m.tx;
    sprite->transform[5] = m.b * x + m.d * y + m.ty;
    sprite->size[0] = width;
    sprite->size[1] = height;
    memcpy(sprite->origin, &lastOrigin, sizeof(lastOrigin));
    sprite->rotation = rotation;
    sprite->texCoord[0] = u0;
    sprite->texCoord[1] = v0;
    sprite->texCoord[2] = u1;
    sprite->texCoord[3] = v1;
    sprite->color = color;
    sprite->textureId = textureId;
#endif
#else
    float cr = 1.0f;
    float sr = 0.0f;
    if (rotation != 0.0f) {
        cr = cosf(rotation);
        sr = sinf(rotation);
    }
    float axisUX = cr * width;
    float axisUY = sr * width;
    float axisVX = -sr * height;
    float axisVY = cr * height;
    float ox = -originX * width;
    float oy = -originY * height;
    float x0 = x + cr * ox - sr * oy, y0 = y + sr * ox + cr * oy;
    float x1 = x0 + axisVX, y1 = y0 + axisVY;
    float x2 = x0 + axisUX + axisVX, y2 = y0 + axisUY + axisVY;
    float x3 = x0 + axisUX, y3 = y0 + axisUY;
    NkCanvasVertex quad[NK_CANVAS_VERTICES_PER_QUAD] = {
        {{m.a * x0 + m.c * y0 + m.tx, m.b * x0 + m.d * y0 + m.ty},
         {u0, v0},
         color},
        {{m.a * x1 + m.c * y1 + m.tx, m.b * x1 + m.d * y1 + m.ty},
         {u0, v1},
         color},
        {{m.a * x2 + m.c * y2 + m.tx, m.b * x2 + m.d * y2 + m.ty},
         {u1, v1},
         color},
        {{m.a * x3 + m.c * y3 + m.tx, m.b * x3 + m.d * y3 + m.ty},
         {u1, v0},
         color}};
#if NK_CANVAS_BINDLESS_RESOURCE_ENABLED
    quad[0].textureId = textureId;
    quad[1].textureId = textureId;
    quad[2].textureId = textureId;
    quad[3].textureId = textureId;
#endif
    memcpy(allocElements(), quad, sizeof(quad));
#endif
    currDrawBatch->count += NK_CANVAS_BATCH_COUNT_PER_QUAD;
}

NkCanvasDrawBatchInternal*
NkCanvasBase::addDrawBatch(const NkCanvasDrawBatchInternal& drawBatch) {
    drawBatchArray[currentFrameIndex].add(drawBatch);
    return drawBatchArray[currentFrameIndex].last();
}

NkCanvasDrawBatchInternal* NkCanvasBase::nextDrawBatch(NkImage* image) {
    NkCanvasDrawBatchInternal drawBatch{};
    drawBatch.image = image;
    drawBatch.buffer = currVertexBuffer;
    drawBatch.bufferOffset = currVertexBuffer->vertexCount;
    drawBatch.count = 0;

    return addDrawBatch(drawBatch);
}

NkCanvasElement* NkCanvasBase::allocElements() {
    NK_ASSERT(currVertexBuffer->vertexCount + NK_CANVAS_ELEMENTS_PER_QUAD <=
                  NK_CANVAS_MAX_DRAW_VERTS_PER_BUFFER,
              "Error: Can't allocate more vertices.")
    NkCanvasElement* elements =
        &currVertexBuffer->vertices[currVertexBuffer->vertexCount];
    currVertexBuffer->vertexCount += NK_CANVAS_ELEMENTS_PER_QUAD;
    return elements;
}

void NkCanvasBase::pushMatrix() { matrixStack.pushMatrix(); }

void NkCanvasBase::popMatrix() { matrixStack.popMatrix(); }

void NkCanvasBase::translate(float x, float y) { matrixStack.translate(x, y); }

void NkCanvasBase::rotate(float rad) { matrixStack.rotate(rad); }

void NkCanvasBase::scale(float x, float y) { matrixStack.scale(x, y); }

void NkCanvasBase::loadIdentity() { matrixStack.loadIdentity(); }

NkCanvasMatrix& NkCanvasBase::currentMatrix() {
    return matrixStack.currentMatrix();
}

float NkCanvasBase::width() const { return resolution[0]; }

float NkCanvasBase::height() const { return resolution[1]; }

void NkCanvasBase::beginFrame(NkCanvas* canvas) {
    if (!whiteImage) {
        const uint32_t pixels[] = {0xffffffff, 0xffffffff, 0xffffffff,
                                   0xffffffff};
        whiteImage =
            nk::canvas::createImage(canvas, NK_CANVAS_WHITE_IMAGE_WIDTH,
                                    NK_CANVAS_WHITE_IMAGE_HEIGHT, pixels);
#if NK_CANVAS_TEXTURE_ATLAS_ENABLED
        nk::canvas_internal::initTextureAtlasResource(canvas,
                                                      frameTextureAtlas);
#endif
    }
    nk::canvas_internal::waitFrameSyncPoint(
        gpuFrameSyncPoint[currentFrameIndex],
        gpuFrameWaitValue[currentFrameIndex]);
    vertexBufferAllocator[currentFrameIndex].reset();
    drawBatchArray[currentFrameIndex].reset();
    memset(&currDrawBatch, 0, sizeof(currDrawBatch));
#if NK_CANVAS_TEXTURE_ATLAS_ENABLED
    frameTextureAtlas.reset();
#endif
}

void NkCanvasBase::endFrame(NkCanvas* canvas) {}

void NkCanvasBase::swapFrame(NkCanvas* canvas) {
    lastFrameIndex = currentFrameIndex;
    nk::canvas_internal::signalFrameSyncPoint(
        canvas, gpuFrameSyncPoint[currentFrameIndex], currentFrame);
    gpuFrameWaitValue[currentFrameIndex] = currentFrame;
    currentFrame++;
    currentFrameIndex = currentFrame % NK_CANVAS_MAX_FRAMES;
    currVertexBuffer = nullptr;
}

void NkCanvasBase::drawLine(float x0, float y0, float x1, float y1,
                            float lineWidth, uint32_t color) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    float rotation = atan2f(dy, dx);

#if NK_CANVAS_TEXTURE_ATLAS_ENABLED
    NkTextureAtlasRect textureRect = frameTextureAtlas.addImage(whiteImage);
    float u0 = (float)(textureRect.x) / frameTextureAtlas.width;
    float v0 = (float)(textureRect.y) / frameTextureAtlas.height;
    float u1 = (float)(textureRect.x + NK_CANVAS_WHITE_IMAGE_WIDTH) /
               frameTextureAtlas.width;
    float v1 = (float)(textureRect.y + NK_CANVAS_WHITE_IMAGE_HEIGHT) /
               frameTextureAtlas.height;
#else
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 1.0f;
    float v1 = 1.0f;
#endif

    pushSprite(x0, y0, len, lineWidth, 0.0f, 0.5f, rotation, u0, v0, u1, v1,
               color, whiteImage);
}

void NkCanvasBase::drawRect(float x, float y, float width, float height,
                            uint32_t color) {
    drawImage(x, y, width, height, 0, 0, NK_CANVAS_WHITE_IMAGE_WIDTH,
              NK_CANVAS_WHITE_IMAGE_HEIGHT, color, whiteImage);
}

void NkCanvasBase::drawImage(float x, float y, NkImage* image) {
    float width = nk::img::width(image);
    float height = nk::img::height(image);
    drawImage(x, y, width, height, 0, 0, width, height, 0xffffffff, image);
}

void NkCanvasBase::drawImage(float x, float y, uint32_t color, NkImage* image) {
    float width = nk::img::width(image);
    float height = nk::img::height(image);
    drawImage(x, y, width, height, 0, 0, width, height, color, image);
}

void NkCanvasBase::drawImage(float x, float y, float width, float height,
                             NkImage* image) {
    drawImage(x, y, width, height, 0, 0, width, height, 0xffffffff, image);
}

void NkCanvasBase::drawImage(float x, float y, float width, float height,
                             uint32_t color, NkImage* image) {
    drawImage(x, y, width, height, 0, 0, width, height, color, image);
}

void NkCanvasBase::drawImage(float x, float y, float frameX, float frameY,
                             float frameWidth, float frameHeight,
                             uint32_t color, NkImage* image) {
    float width = nk::img::width(image);
    float height = nk::img::height(image);
    drawImage(x, y, width, height, frameX, frameY, frameWidth, frameHeight,
              color, image);
}

void NkCanvasBase::drawImage(float x, float y, float width, float height,
                             float frameX, float frameY, float frameWidth,
                             float frameHeight, uint32_t color,
                             NkImage* image) {
    float texCoords[4];
    frameTexCoords(image, frameX, frameY, frameWidth, frameHeight, texCoords);
    pushSprite(x, y, width, height, 0.0f, 0.0f, 0.0f, texCoords[0],
               texCoords[1], texCoords[2], texCoords[3], color, image);
}

void NkCanvasBase::drawSprite(const NkSprite& sprite) {
    NkImage* image = sprite.image;
    float frameWidth =
        sprite.frameWidth > 0.0f ? sprite.frameWidth : nk::img::width(image);
    float frameHeight =
        sprite.frameHeight > 0.0f ? sprite.frameHeight : nk::img::height(image);
    float texCoords[4];
    frameTexCoords(image, sprite.frameX, sprite.frameY, frameWidth, frameHeight,
                   texCoords);

    pushSprite(sprite.x, sprite.y, frameWidth * sprite.scaleX,
               frameHeight * sprite.scaleY, sprite.originX, sprite.originY,
               sprite.rotation, texCoords[0], texCoords[1], texCoords[2],
               texCoords[3], sprite.color, image);
}

void NkCanvasBase::frameTexCoords(NkImage* image, float frameX, float frameY,
                                  float frameWidth, float frameHeight,
                                  float* texCoords) {
#if NK_CANVAS_TEXTURE_ATLAS_ENABLED
    NkTextureAtlasRect textureRect = frameTextureAtlas.addImage(image);
    texCoords[0] = (textureRect.x + frameX) / frameTextureAtlas.width;
    texCoords[1] = (textureRect.y + frameY) / frameTextureAtlas.height;
    texCoords[2] =
        (textureRect.x + frameX + frameWidth) / frameTextureAtlas.width;
    texCoords[3] =
        (textureRect.y + frameY + frameHeight) / frameTextureAtlas.height;
#else
    float imageWidth = nk::img::width(image);
    float imageHeight = nk::img::height(image);
    texCoords[0] = frameX / imageWidth;
    texCoords[1] = frameY / imageHeight;
    texCoords[2] = (frameX + frameWidth) / imageWidth;
    texCoords[3] = (frameY + frameHeight) / imageHeight;
#endif
}
