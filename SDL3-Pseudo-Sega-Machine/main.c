
#include <SDL3/SDL.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#define WIDTH 320
#define HEIGHT 224
#define SCALE 3

#define PIXELS (WIDTH * HEIGHT)
#define FRAMEBUFFER_SIZE (PIXELS / 2)

// Genesis CRAM format: 0BBB0GGG0RRR
#define GENESIS_RGB(r, g, b) \
    (((b) << 8) | ((g) << 4) | (r))

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    int x, y;
} Point;

// One 16-color Genesis palette.
static const uint16_t palette[16] = {
    GENESIS_RGB(0, 0, 0), // 0: Black
    GENESIS_RGB(7, 7, 7), // 1: White
    GENESIS_RGB(7, 0, 0), // 2: Red
    GENESIS_RGB(0, 7, 0), // 3: Green
    GENESIS_RGB(0, 0, 7), // 4: Blue
    GENESIS_RGB(7, 7, 0), // 5: Yellow
    GENESIS_RGB(7, 0, 7), // 6: Magenta
    GENESIS_RGB(0, 7, 7), // 7: Cyan
    GENESIS_RGB(4, 4, 4), // 8: Gray
    GENESIS_RGB(7, 3, 0), // 9: Orange
    GENESIS_RGB(3, 0, 7), // 10: Purple
    GENESIS_RGB(0, 3, 0), // 11: Dark green
    GENESIS_RGB(3, 3, 3), // 12: Dark gray
    GENESIS_RGB(7, 3, 3), // 13: Pink
    GENESIS_RGB(3, 3, 7), // 14: Light blue
    GENESIS_RGB(7, 7, 5)  // 15: Cream
};

static Vec3 vertices[] = {
    {  0.0f,  1.0f, 0.0f },
    { -1.0f, -1.0f, 0.0f },
    {  1.0f, -1.0f, 0.0f }
};

// Packed 4bpp framebuffer.
static uint8_t framebuffer[FRAMEBUFFER_SIZE];

static void setPixel(int x, int y, uint8_t color)
{
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT)
        return;

    int index = y * WIDTH + x;
    int byteIndex = index / 2;

    if (index & 1)
        framebuffer[byteIndex] =
            (framebuffer[byteIndex] & 0x0F) | ((color & 0x0F) << 4);
    else
        framebuffer[byteIndex] =
            (framebuffer[byteIndex] & 0xF0) | (color & 0x0F);
}

static void clearFramebuffer(uint8_t color)
{
    uint8_t packed = (color & 0x0F) * 0x11;

    for (int i = 0; i < FRAMEBUFFER_SIZE; i++)
        framebuffer[i] = packed;
}

static uint8_t getPixel(int x, int y)
{
    int index = y * WIDTH + x;
    uint8_t value = framebuffer[index / 2];

    return (index & 1) ? value >> 4 : value & 0x0F;
}

static uint32_t genesisToARGB(uint16_t color)
{
    uint8_t r = color & 7;
    uint8_t g = (color >> 4) & 7;
    uint8_t b = (color >> 8) & 7;

    r = (r * 255) / 7;
    g = (g * 255) / 7;
    b = (b * 255) / 7;

    return 0xFF000000 | (r << 16) | (g << 8) | b;
}

static void rotateXYZ(Vec3 *v, float ax, float ay, float az)
{
    float cx = cosf(ax), sx = sinf(ax);
    float cy = cosf(ay), sy = sinf(ay);
    float cz = cosf(az), sz = sinf(az);

    float y = v->y * cx - v->z * sx;
    float z = v->y * sx + v->z * cx;
    v->y = y;
    v->z = z;

    float x = v->x * cy + v->z * sy;
    z = -v->x * sy + v->z * cy;
    v->x = x;
    v->z = z;

    x = v->x * cz - v->y * sz;
    y = v->x * sz + v->y * cz;
    v->x = x;
    v->y = y;
}

static Point project(Vec3 v)
{
    const float focalLength = 150.0f;
    const float cameraDistance = 4.0f;

    float z = v.z + cameraDistance;

    if (z < 0.1f)
        z = 0.1f;

    Point p = {
        WIDTH / 2 + (int)(v.x * focalLength / z),
        HEIGHT / 2 - (int)(v.y * focalLength / z)
    };

    return p;
}

static float edge(Point a, Point b, float x, float y)
{
    return (x - a.x) * (float)(b.y - a.y)
         - (y - a.y) * (float)(b.x - a.x);
}

static void drawTriangle(Point a, Point b, Point c, uint8_t color)
{
    int minX = SDL_max(0, SDL_min(a.x, SDL_min(b.x, c.x)));
    int maxX = SDL_min(WIDTH - 1, SDL_max(a.x, SDL_max(b.x, c.x)));
    int minY = SDL_max(0, SDL_min(a.y, SDL_min(b.y, c.y)));
    int maxY = SDL_min(HEIGHT - 1, SDL_max(a.y, SDL_max(b.y, c.y)));

    float area = edge(a, b, c.x, c.y);

    if (fabsf(area) < 0.001f)
        return;

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            float w0 = edge(b, c, x, y);
            float w1 = edge(c, a, x, y);
            float w2 = edge(a, b, x, y);

            if ((area > 0 && w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                (area < 0 && w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                setPixel(x, y, color);
            }
        }
    }
}

static void present(SDL_Surface *framebufferSurface)
{
    if (!SDL_LockSurface(framebufferSurface))
        return;

    uint32_t *pixels = framebufferSurface->pixels;
    int pitch = framebufferSurface->pitch / 4;

    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            uint8_t index = getPixel(x, y);
            pixels[y * pitch + x] = genesisToARGB(palette[index]);
        }
    }

    SDL_UnlockSurface(framebufferSurface);
}

int main(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;

    SDL_Window *window = SDL_CreateWindow(
        "Genesis 320x224 - 4bpp",
        WIDTH * SCALE,
        HEIGHT * SCALE,
        SDL_WINDOW_RESIZABLE
    );

    if (!window)
        return 1;

    SDL_Surface *surface = SDL_CreateSurface(
        WIDTH, HEIGHT, SDL_PIXELFORMAT_ARGB8888
    );

    if (!surface)
        return 1;

    float angle = 0.0f;
    bool running = true;

    while (running) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
                running = false;
        }

        clearFramebuffer(0);

        Point projected[3];

        for (int i = 0; i < 3; i++) {
            Vec3 v = vertices[i];

            rotateXYZ(
                &v,
                angle,
                angle * 0.8f,
                angle * 0.6f
            );

            projected[i] = project(v);
        }

        drawTriangle(
            projected[0],
            projected[1],
            projected[2],
            2 // Red, palette index 2
        );

        present(surface);

        SDL_Surface *windowSurface = SDL_GetWindowSurface(window);

        if (windowSurface) {
            SDL_BlitSurfaceScaled(
                surface, NULL,
                windowSurface, NULL,
                SDL_SCALEMODE_NEAREST
            );

            SDL_UpdateWindowSurface(window);
        }

        angle += 0.015f;
    }

    SDL_DestroySurface(surface);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}

