#include <nk/app.h>
#include <nk/canvas.h>
#include <nk/hid.h>

#include <chrono>
#include <random>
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
    uint32_t color;
};

#define SPRITE_COUNT 1
static Sprite sprites[SPRITE_COUNT];

#define MAX_DRAW_COMMANDS 1000000
struct Point {
    float x;
    float y;
    float width;
    float height;
    float rotation;
    float rotationIncrement;
    uint32_t color;
};

float randomFloat() {
    static std::random_device randDevice;
    static std::mt19937 mtGen(randDevice());
    static std::uniform_real_distribution<float> udt;
    return udt(mtGen);
}

uint32_t randomUint() {
    static std::random_device randDevice;
    static std::mt19937 mtGen(randDevice());
    static std::uniform_int_distribution<unsigned int> udt;
    return udt(mtGen);
}

double getSeconds() {
    double time = std::chrono::time_point_cast<std::chrono::duration<double>>(
                      std::chrono::high_resolution_clock::now())
                      .time_since_epoch()
                      .count();
    return time;
}

int main() {
    NkApp* app = nk::app::create({1920, 1080, "Demo", true});
    NkCanvas* canvas = nk::app::canvas(app);
    NkHID* hid = nk::app::hid(app);
    NkImage* image = nk::canvas::createImage(canvas, image_img_width,
                                             image_img_height, image_img);

    float rotation = 0.0f;

    srand((uint32_t)time(NULL));

    for (uint32_t index = 0; index < SPRITE_COUNT; ++index) {
        sprites[index].x =
            ((float)rand() / (float)RAND_MAX) * nk::canvas::viewWidth(canvas);
        sprites[index].y =
            ((float)rand() / (float)RAND_MAX) * nk::canvas::viewHeight(canvas);
        sprites[index].rotation = ((float)rand() / (float)RAND_MAX) * 3.14f;
        sprites[index].color = NK_COLOR_RGB_UINT(
            rand() % RAND_MAX, rand() % RAND_MAX, rand() % RAND_MAX);
    }

    Point* points = new Point[MAX_DRAW_COMMANDS - 1];
    for (uint32_t index = 0; index < MAX_DRAW_COMMANDS - 1; ++index) {
        points[index].x = randomFloat() * nk::canvas::viewWidth(canvas);
        points[index].y = randomFloat() * nk::canvas::viewHeight(canvas);
        points[index].width = 10.0f + randomFloat() * 100.0f;
        points[index].height = 10.0f + randomFloat() * 100.0f;
        points[index].rotation = randomFloat();
        points[index].rotationIncrement = (randomFloat() * 2.0f - 1.0f) * 0.01f;
        points[index].color = NK_COLOR_UINT(0x000000FF | randomUint());
    }

#if __EMSCRIPTEN__
    struct AppData {
        NkApp* app;
        NkCanvas* canvas;
        NkHID* hid;
        NkImage* image;
        float& rotation;
        Point* points;
    };
    AppData appData = {app, canvas, hid, image, rotation, points};
    emscripten_set_main_loop_arg(
        [](void* userData) {
            AppData* appData = (AppData*)userData;
            NkApp* app = appData->app;
            NkCanvas* canvas = appData->canvas;
            NkHID* hid = appData->hid;
            NkImage* image = appData->image;
            float& rotation = appData->rotation;
            Point* points = appData->points;
#else
    while (!nk::app::shouldQuit(app)) {
#endif
            double startTime = getSeconds();
            nk::app::update(app);

            if (nk::hid::keyClick(hid, NkKeyCode::ESC)) {
                nk::app::quit(app);
            }

            nk::canvas::beginFrame(canvas);

            for (uint32_t index = 0; index < MAX_DRAW_COMMANDS - 1; ++index) {
                nk::canvas::pushMatrix(canvas);
                nk::canvas::translate(canvas, points[index].x, points[index].y);
                nk::canvas::rotate(canvas, points[index].rotation);
                nk::canvas::drawRect(canvas, -points[index].width * 0.5f,
                                     -points[index].height * 0.5f,
                                     points[index].width, points[index].height,
                                     points[index].color);
                nk::canvas::popMatrix(canvas);
                points[index].rotation += points[index].rotationIncrement;
            }

            nk::canvas::pushMatrix(canvas);
            nk::canvas::translate(canvas, nk::hid::mouseX(hid),
                                  nk::hid::mouseY(hid));
            nk::canvas::rotate(canvas, -rotation);
            nk::canvas::drawRect(canvas, -50.0f, -50.0f, 100.0f, 100.0f,
                                 NK_COLOR_UINT(0xff00ffff));
            nk::canvas::popMatrix(canvas);
            nk::canvas::endFrame(canvas);
            nk::canvas::present(canvas);

            rotation += 1.0f / 60.0f;
            double endTime = getSeconds();
            printf("%.4lf ms\n", (endTime - startTime) * 1000.0);

#if __EMSCRIPTEN__
        },
        &appData, 0, 1);
#else
    }
#endif

    nk::canvas::destroyImage(canvas, image);
    nk::app::destroy(app);
    return 0;
}
