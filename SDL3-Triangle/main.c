
#include <SDL3/SDL.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define WIDTH  640
#define HEIGHT 480
#define PI 3.14159265358979323846f

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    int x, y;
} Point;

static Vec3 vertices[] = {
    {  0.0f,  1.0f, 0.0f },
    { -1.0f, -1.0f, 0.0f },
    {  1.0f, -1.0f, 0.0f }
};

static Vec3 rotateXYZ(Vec3 v, float ax, float ay, float az)
{
    float cx = cosf(ax), sx = sinf(ax);
    float cy = cosf(ay), sy = sinf(ay);
    float cz = cosf(az), sz = sinf(az);

    // Rotate X
    float y = v.y * cx - v.z * sx;
    float z = v.y * sx + v.z * cx;
    v.y = y;
    v.z = z;

    // Rotate Y
    float x = v.x * cy + v.z * sy;
    z = -v.x * sy + v.z * cy;
    v.x = x;
    v.z = z;

    // Rotate Z
    x = v.x * cz - v.y * sz;
    y = v.x * sz + v.y * cz;
    v.x = x;
    v.y = y;

    return v;
}

static Point project(Vec3 v)
{
    const float focalLength = 300.0f;
    const float cameraDistance = 4.0f;

    float z = v.z + cameraDistance;

    if (z < 0.1f)
        z = 0.1f;

    Point p = {
        (int)(WIDTH / 2 + v.x * focalLength / z),
        (int)(HEIGHT / 2 - v.y * focalLength / z)
    };

    return p;
}

static float edge(Point a, Point b, float x, float y)
{
    return (x - a.x) * (float)(b.y - a.y)
         - (y - a.y) * (float)(b.x - a.x);
}

static void drawTriangle(
    SDL_Surface *surface,
    Point a,
    Point b,
    Point c,
    uint32_t color)
{
    int minX = SDL_min(a.x, SDL_min(b.x, c.x));
    int maxX = SDL_max(a.x, SDL_max(b.x, c.x));
    int minY = SDL_min(a.y, SDL_min(b.y, c.y));
    int maxY = SDL_max(a.y, SDL_max(b.y, c.y));

    minX = SDL_max(minX, 0);
    minY = SDL_max(minY, 0);
    maxX = SDL_min(maxX, WIDTH - 1);
    maxY = SDL_min(maxY, HEIGHT - 1);

    float area = edge(a, b, c.x, c.y);

    if (fabsf(area) < 0.001f)
        return;

    if (!SDL_LockSurface(surface))
        return;

    uint32_t *pixels = (uint32_t *)surface->pixels;
    int pitch = surface->pitch / 4;

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            float w0 = edge(b, c, (float)x, (float)y);
            float w1 = edge(c, a, (float)x, (float)y);
            float w2 = edge(a, b, (float)x, (float)y);

            if ((area > 0 && w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                (area < 0 && w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                pixels[y * pitch + x] = color;
            }
        }
    }

    SDL_UnlockSurface(surface);
}

int main(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow(
        "SDL3 - Rotating 3D Triangle",
        WIDTH, HEIGHT,
        SDL_WINDOW_RESIZABLE
    );

    if (!window) {
        SDL_Log("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Surface *framebuffer = SDL_CreateSurface(
        WIDTH, HEIGHT, SDL_PIXELFORMAT_ARGB8888
    );

    if (!framebuffer) {
        SDL_Log("SDL_CreateSurface: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    float angle = 0.0f;
    bool running = true;

    while (running) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
                running = false;
        }

        SDL_FillSurfaceRect(framebuffer, NULL, 0xFF101018);

        Point projected[3];

        for (int i = 0; i < 3; i++) {
            Vec3 v = rotateXYZ(vertices[i], angle, angle * 0.8f, angle * 0.6f);
            projected[i] = project(v);
        }

        drawTriangle(
            framebuffer,
            projected[0],
            projected[1],
            projected[2],
            0xFFFF4040
        );

        SDL_Surface *windowSurface = SDL_GetWindowSurface(window);

        if (windowSurface) {
            SDL_BlitSurface(framebuffer, NULL, windowSurface, NULL);
            SDL_UpdateWindowSurface(window);
        }

        angle += 0.015f;
    }

    SDL_DestroySurface(framebuffer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}

