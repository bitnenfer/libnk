#include <nk/app.h>
#include <nk/canvas.h>
#include <nk/hid.h>

#include <stdlib.h>
#include <time.h>

#include "image.h"

#if __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

struct Sprite {
    float x;
    float y;
    float rotation;
    float scale;
    uint32_t color;
    uint32_t imageIndex;
};

#define SPRITE_COUNT 1000000
static Sprite* sprites = nullptr;

#include <chrono>
double getSeconds() {
    double time = std::chrono::time_point_cast<std::chrono::duration<double>>(
                      std::chrono::high_resolution_clock::now())
                      .time_since_epoch()
                      .count();
    return time;
}

int main() {
    NkApp* app = nk::app::create({1920, 1080, "Demo", false, 0, true});
    NkCanvas* canvas = nk::app::canvas(app);
    NkHID* hid = nk::app::hid(app);
    sprites = (Sprite*)malloc(SPRITE_COUNT * sizeof(Sprite));
    NkImage* images[4] = {};

    images[0] = nk::canvas::createImage(canvas, image_img1_width,
                                        image_img1_height, image_img1);
    images[1] = nk::canvas::createImage(canvas, image_img2_width,
                                        image_img2_height, image_img2);
    images[2] = nk::canvas::createImage(canvas, image_img3_width,
                                        image_img3_height, image_img3);
    images[3] = nk::canvas::createImage(canvas, image_img4_width,
                                        image_img4_height, image_img4);

    float rotation = 0.0f;

    srand((unsigned int)time(NULL));
    float spriteScale = 1.f;
    const float canvasScale = 50.0f;
    float spriteScrollX = 0.0f;
    float spriteScrollY = 0.0f;

    for (uint32_t index = 0; index < SPRITE_COUNT; ++index) {
        sprites[index].x = ((float)rand() / (float)RAND_MAX) *
                           nk::canvas::viewWidth(canvas) * canvasScale;
        sprites[index].y = ((float)rand() / (float)RAND_MAX) *
                           nk::canvas::viewHeight(canvas) * canvasScale;
        sprites[index].rotation = ((float)rand() / (float)RAND_MAX) * 3.14f;
        sprites[index].color = NK_COLOR_RGB_UINT(
            rand() % RAND_MAX, rand() % RAND_MAX, rand() % RAND_MAX);
        sprites[index].scale = (float)rand() / (float)RAND_MAX + 0.2f;
        sprites[index].imageIndex = rand() % 4;
    }

    NkSprite* nkSprites = (NkSprite*)malloc(sizeof(NkSprite) * SPRITE_COUNT);
    for (uint32_t index = 0; index < SPRITE_COUNT; ++index) {
        nkSprites[index] = {.x = sprites[index].x,
                            .y = sprites[index].y,
                            .rotation = sprites[index].rotation,
                            .scaleX = 1.0f,
                            .scaleY = 1.0f,
                            .originX = 0.5f,
                            .originY = 0.5f,
                            .color = sprites[index].color,
                            .image = images[sprites[index].imageIndex]};
    }

    double deltaAccumulation = 0.0;
    double accumulationCounter = 0.0;
    float deltaTime = 0.0;
    float speedX = 0.0f;
    float speedY = 0.0f;
    float speedZ = 0.0f;
#if __EMSCRIPTEN__
    struct AppData {
        NkApp* app;
        NkCanvas* canvas;
        NkHID* hid;
        NkImage** images;
        float& rotation;
        double& deltaAccumulation;
        double& accumulationCounter;
    };
    AppData appData = {app,
                       canvas,
                       hid,
                       &images[0],
                       rotation,
                       deltaAccumulation,
                       accumulationCounter};
    emscripten_set_main_loop_arg(
        [](void* userData) {
            AppData* appData = (AppData*)userData;
            NkApp* app = appData->app;
            NkCanvas* canvas = appData->canvas;
            NkHID* hid = appData->hid;
            NkImage** images = appData->images;
            float& rotation = appData->rotation;
            double& deltaAccumulation = appData->deltaAccumulation;
            double& accumulationCounter = appData->accumulationCounter;
#else
    while (!nk::app::shouldQuit(app)) {
#endif
            double startTime = getSeconds();
            nk::app::update(app);

            if (nk::hid::keyClick(hid, NkKeyCode::ESC)) {
                nk::app::quit(app);
            }

            speedX *= 0.95f;
            speedY *= 0.95f;
            speedZ *= 0.95f;

            if (nk::hid::keyDown(hid, NkKeyCode::A)) {
                speedX = +300.0f * spriteScale;
            } else if (nk::hid::keyDown(hid, NkKeyCode::D)) {
                speedX = -300.0f * spriteScale;
            }

            if (nk::hid::keyDown(hid, NkKeyCode::W)) {
                speedY = +300.0f * spriteScale;
            } else if (nk::hid::keyDown(hid, NkKeyCode::S)) {
                speedY = -300.0f * spriteScale;
            }

            if (nk::hid::mouseWheelDeltaY(hid) > 0.0f) {
                speedZ = 0.15f * spriteScale;
            } else if (nk::hid::mouseWheelDeltaY(hid) < 0.0f) {
                speedZ = -0.15f * spriteScale;
            }

            spriteScrollX += speedX * 0.1666f;
            spriteScrollY += speedY * 0.1666f;
            spriteScale += speedZ * 0.1666f;
            if (spriteScale < 0.02f)
                spriteScale = 0.02f;
            else if (spriteScale > 2.0f)
                spriteScale = 2.0f;

            nk::canvas::beginFrame(canvas);

#if 0
            for (uint32_t index = 0; index < SPRITE_COUNT; ++index) {
                Sprite& sprite = sprites[index];
                nk::canvas::pushMatrix(canvas);
                nk::canvas::translate(canvas, sprite.x, sprite.y);
                nk::canvas::rotate(canvas, sprite.rotation);
                nk::canvas::scale(canvas, 0.25f, 0.25f);
                nk::canvas::drawImage(
                    canvas, -nk::img::width(images[sprite.imageIndex]) * 0.5f,
                    -nk::img::height(images[sprite.imageIndex]) * 0.5f,
                    sprite.color, images[sprite.imageIndex]);
                nk::canvas::popMatrix(canvas);
                sprite.rotation -= 1.0f / 60.0f;
            }
#else
            nk::canvas::pushMatrix(canvas);
            nk::canvas::translate(canvas, spriteScrollX, spriteScrollY);
            nk::canvas::scale(canvas, spriteScale, spriteScale);
            for (uint32_t index = 0; index < SPRITE_COUNT; ++index) {
                nk::canvas::drawSprite(canvas, nkSprites[index]);
                nkSprites[index].rotation += 1.0f / 60.0f;
            }
            nk::canvas::popMatrix(canvas);
#endif

            nk::canvas::pushMatrix(canvas);
            nk::canvas::translate(canvas, nk::hid::mouseX(hid),
                                  nk::hid::mouseY(hid));
            nk::canvas::rotate(canvas, rotation);
            nk::canvas::drawImage(canvas, -nk::img::width(images[0]) * 0.5f,
                                  -nk::img::height(images[0]) * 0.5f,
                                  images[0]);
            nk::canvas::popMatrix(canvas);
            nk::canvas::endFrame(canvas);
            nk::canvas::present(canvas);

            rotation += 1.0f / 60.0f;

            double endTime = getSeconds();
            deltaTime = (float)(endTime - startTime);
            deltaAccumulation += deltaTime * 1000.0;
            accumulationCounter += 1.0f;
            if (accumulationCounter == 20) {
                printf("%.4lf ms\n", deltaAccumulation / accumulationCounter);
                accumulationCounter = 0.0f;
                deltaAccumulation = 0.0f;
            }

#if __EMSCRIPTEN__
        },
        &appData, 0, 1);
#else
    }
#endif

    for (uint32_t index = 0; index < 4; ++index) {
        nk::canvas::destroyImage(canvas, images[index]);
    }
    nk::app::destroy(app);
    return 0;
}
