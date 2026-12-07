#include <nk/app.h>
#include <nk/canvas.h>
#include <nk/hid.h>

#include <algorithm>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>

#include "../draw_multiple_images/image.h"

struct Sprite {
    float x;
    float y;
    float rotation;
    uint32_t color;
    uint32_t imageIndex;
};

static double nowMs() {
    using namespace std::chrono;
    return duration<double, std::milli>(
               high_resolution_clock::now().time_since_epoch())
        .count();
}

static uint32_t rngState = 0x12345678u;
static uint32_t rng() {
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
}
static float rngFloat() { return (float)(rng() & 0xffffff) / (float)0xffffff; }

int main(int argc, char** argv) {
    uint32_t spriteCount = argc > 1 ? (uint32_t)atoi(argv[1]) : 100000;
    uint32_t frameCount = argc > 2 ? (uint32_t)atoi(argv[2]) : 300;
    float spriteScale = argc > 3 ? (float)atof(argv[3]) : 0.25f;
    bool animate = argc > 4 ? atoi(argv[4]) != 0 : true;
    uint32_t mode = argc > 5 ? (uint32_t)atoi(argv[5]) : 1;
    const uint32_t warmupFrames = 60;

    NkApp* app = nk::app::create({1280, 720, "sprite_bench", false, 0, false});
    NkCanvas* canvas = nk::app::canvas(app);

    NkImage* images[4] = {
        nk::canvas::createImage(canvas, image_img1_width, image_img1_height,
                                image_img1),
        nk::canvas::createImage(canvas, image_img2_width, image_img2_height,
                                image_img2),
        nk::canvas::createImage(canvas, image_img3_width, image_img3_height,
                                image_img3),
        nk::canvas::createImage(canvas, image_img4_width, image_img4_height,
                                image_img4),
    };

    Sprite* sprites = (Sprite*)malloc(sizeof(Sprite) * spriteCount);
    float viewWidth = nk::canvas::viewWidth(canvas);
    float viewHeight = nk::canvas::viewHeight(canvas);
    for (uint32_t index = 0; index < spriteCount; ++index) {
        sprites[index].x = rngFloat() * viewWidth;
        sprites[index].y = rngFloat() * viewHeight;
        sprites[index].rotation = rngFloat() * 6.28f;
        sprites[index].color =
            NK_COLOR_RGB_UINT(rng() & 0xff, rng() & 0xff, rng() & 0xff);
        sprites[index].imageIndex = rng() % 4;
    }

    NkSprite* nkSprites = (NkSprite*)malloc(sizeof(NkSprite) * spriteCount);
    for (uint32_t index = 0; index < spriteCount; ++index) {
        nkSprites[index] = {.x = sprites[index].x,
                            .y = sprites[index].y,
                            .rotation = sprites[index].rotation,
                            .scaleX = spriteScale,
                            .scaleY = spriteScale,
                            .originX = 0.5f,
                            .originY = 0.5f,
                            .color = sprites[index].color,
                            .image = images[sprites[index].imageIndex]};
    }

    double sumWait = 0, sumDraw = 0, sumSubmit = 0, sumPresent = 0,
           sumFrame = 0, minFrame = 1e9, maxFrame = 0;
    uint32_t measured = 0;
    double* frameTimes = (double*)malloc(sizeof(double) * frameCount);

    for (uint32_t frame = 0;
         frame < warmupFrames + frameCount && !nk::app::shouldQuit(app);
         ++frame) {
        double t0 = nowMs();
        nk::app::update(app);
        nk::canvas::beginFrame(canvas);
        double t1 = nowMs();

        nk::canvas::pushMatrix(canvas);
        nk::canvas::translate(canvas, 8.0f, 4.0f);
        if (mode == 0) {
            for (uint32_t index = 0; index < spriteCount; ++index) {
                Sprite& sprite = sprites[index];
                NkImage* image = images[sprite.imageIndex];
                nk::canvas::pushMatrix(canvas);
                nk::canvas::translate(canvas, sprite.x, sprite.y);
                nk::canvas::rotate(canvas, sprite.rotation);
                nk::canvas::scale(canvas, spriteScale, spriteScale);
                nk::canvas::drawImage(canvas, -nk::img::width(image) * 0.5f,
                                      -nk::img::height(image) * 0.5f,
                                      sprite.color, image);
                nk::canvas::popMatrix(canvas);
                if (animate) {
                    sprite.rotation += 1.0f / 60.0f;
                }
            }
        } else {
            for (uint32_t index = 0; index < spriteCount; ++index) {
                nk::canvas::drawSprite(canvas, nkSprites[index]);
                if (animate) {
                    nkSprites[index].rotation += 1.0f / 60.0f;
                }
            }
        }
        nk::canvas::popMatrix(canvas);
        for (uint32_t index = 0; index < 16; ++index) {
            float y = 20.0f + index * 20.0f;
            nk::canvas::drawLine(canvas, 20.0f, y, 300.0f, y + 40.0f, 3.0f,
                                 NK_COLOR_RGB_UINT(0xff, 0xff, 0xff));
            nk::canvas::drawRect(canvas, 320.0f + index * 12.0f, 20.0f, 10.0f,
                                 10.0f, NK_COLOR_RGB_UINT(0xff, 0x40, 0x40));
        }

        double t2 = nowMs();
        nk::canvas::endFrame(canvas);
        double t3 = nowMs();
        nk::canvas::present(canvas);
        double t4 = nowMs();

        if (frame >= warmupFrames) {
            double frameMs = t4 - t0;
            sumWait += t1 - t0;
            sumDraw += t2 - t1;
            sumSubmit += t3 - t2;
            sumPresent += t4 - t3;
            sumFrame += frameMs;
            minFrame = frameMs < minFrame ? frameMs : minFrame;
            maxFrame = frameMs > maxFrame ? frameMs : maxFrame;
            frameTimes[measured++] = frameMs;
        }
    }

    if (measured > 0) {
        double n = (double)measured;
        std::sort(frameTimes, frameTimes + measured);
        double median = frameTimes[measured / 2];
        double p95 = frameTimes[(uint32_t)(measured * 0.95)];
        printf("mode=%u sprites=%u frames=%u scale=%.2f | wait=%.3f draw=%.3f "
               "submit=%.3f present=%.3f | frame median=%.3f p95=%.3f "
               "avg=%.3f min=%.3f max=%.3f ms\n",
               mode, spriteCount, measured, spriteScale, sumWait / n,
               sumDraw / n, sumSubmit / n, sumPresent / n, median, p95,
               sumFrame / n, minFrame, maxFrame);
    }

    for (uint32_t index = 0; index < 4; ++index) {
        nk::canvas::destroyImage(canvas, images[index]);
    }
    free(sprites);
    free(nkSprites);
    free(frameTimes);
    nk::app::destroy(app);
    return 0;
}
