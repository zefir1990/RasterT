#include <genesis.h>

#include "teapot_mesh.h"

#define SCREEN_W 320
#define SCREEN_H 224

#define TILE_W 40
#define TILE_H 28
#define TILE_COUNT (TILE_W * TILE_H)
#define TILE_BASE TILE_USER_INDEX

#define DEPTH_BUCKETS 32

typedef struct
{
    fix16 x;
    fix16 y;
    fix16 z;
} Vec3;

typedef struct
{
    s16 x;
    s16 y;
} Point;

extern void asm_rasterize(const s32 *params);

static u32 tileData[TILE_COUNT * 8];
static u8 dirty[TILE_COUNT];
static u16 tileMap[TILE_COUNT];
static u16 palette[16];
static s32 rasterParams[8];

static Vec3 rotated[TEAPOT_VERTEX_COUNT];
static Point projected[TEAPOT_VERTEX_COUNT];
static s16 normalX[TEAPOT_VERTEX_COUNT];
static s16 normalY[TEAPOT_VERTEX_COUNT];
static s16 normalZ[TEAPOT_VERTEX_COUNT];

static u8 triangleBucket[TEAPOT_TRIANGLE_COUNT];
static u8 triangleShade[TEAPOT_TRIANGLE_COUNT];

static s16 previousMinX;
static s16 previousMinY;
static s16 previousMaxX;
static s16 previousMaxY;
static bool hasPrevious = FALSE;

static fix16 angle = FIX16(0);

static fix16 multiply(fix16 a, fix16 b)
{
    return F16_mul(a, b);
}

static Vec3 rotateXYZ(Vec3 v, fix16 cx, fix16 sx, fix16 cy, fix16 sy, fix16 cz, fix16 sz)
{
    fix16 y = multiply(v.y, cx) - multiply(v.z, sx);
    fix16 z = multiply(v.y, sx) + multiply(v.z, cx);

    v.y = y;
    v.z = z;

    fix16 x = multiply(v.x, cy) + multiply(v.z, sy);
    z = -multiply(v.x, sy) + multiply(v.z, cy);

    v.x = x;
    v.z = z;

    x = multiply(v.x, cz) - multiply(v.y, sz);
    y = multiply(v.x, sz) + multiply(v.y, cz);

    v.x = x;
    v.y = y;

    return v;
}

static Point project(Vec3 v)
{
    fix16 cameraDistance = FIX16(4.0);
    fix16 focalLength = FIX16(220.0);

    fix16 z = v.z + cameraDistance;

    Point p;

    p.x = SCREEN_W / 2 + F16_toInt(
        F16_div(multiply(v.x, focalLength), z)
    );

    p.y = SCREEN_H / 2 - F16_toInt(
        F16_div(multiply(v.y, focalLength), z)
    );

    return p;
}

static void rasterizeTriangle(Point a, Point b, Point c, u8 color)
{
    s16 gx = (a.x + b.x + c.x) / 3;
    s16 gy = (a.y + b.y + c.y) / 3;

    if (a.x > gx) a.x++; else if (a.x < gx) a.x--;
    if (a.y > gy) a.y++; else if (a.y < gy) a.y--;
    if (b.x > gx) b.x++; else if (b.x < gx) b.x--;
    if (b.y > gy) b.y++; else if (b.y < gy) b.y--;
    if (c.x > gx) c.x++; else if (c.x < gx) c.x--;
    if (c.y > gy) c.y++; else if (c.y < gy) c.y--;

    rasterParams[0] = a.x;
    rasterParams[1] = a.y;
    rasterParams[2] = b.x;
    rasterParams[3] = b.y;
    rasterParams[4] = c.x;
    rasterParams[5] = c.y;
    rasterParams[6] = color;
    rasterParams[7] = (s32)tileData;

    asm_rasterize(rasterParams);
}

static void clearRegion(s16 minX, s16 minY, s16 maxX, s16 maxY)
{
    if (minX < 0) minX = 0;
    if (minY < 0) minY = 0;
    if (maxX >= SCREEN_W) maxX = SCREEN_W - 1;
    if (maxY >= SCREEN_H) maxY = SCREEN_H - 1;

    if (minX > maxX || minY > maxY)
        return;

    s16 tx0 = minX >> 3;
    s16 ty0 = minY >> 3;
    s16 tx1 = maxX >> 3;
    s16 ty1 = maxY >> 3;

    for (s16 ty = ty0; ty <= ty1; ty++)
    {
        for (s16 tx = tx0; tx <= tx1; tx++)
        {
            u16 tile = ty * TILE_W + tx;
            u32 *pattern = &tileData[tile * 8];

            for (u16 i = 0; i < 8; i++)
                pattern[i] = 0;

            dirty[tile] = TRUE;
        }
    }
}

static void shadeTriangle(u16 index)
{
    const u16 *tri = teapotTriangles[index];

    s16 ax = normalX[tri[0]];
    s16 ay = normalY[tri[0]];
    s16 az = normalZ[tri[0]];

    s32 ux = (s32)normalX[tri[1]] - ax;
    s32 uy = (s32)normalY[tri[1]] - ay;
    s32 uz = (s32)normalZ[tri[1]] - az;

    s32 vx = (s32)normalX[tri[2]] - ax;
    s32 vy = (s32)normalY[tri[2]] - ay;
    s32 vz = (s32)normalZ[tri[2]] - az;

    s32 nx = uy * vz - uz * vy;
    s32 ny = uz * vx - ux * vz;
    s32 nz = ux * vy - uy * vx;

    s32 light = nx * -3 + ny * 4 + nz * -5;
    if (light < 0) light = -light;

    s32 length = (nx < 0 ? -nx : nx) + (ny < 0 ? -ny : ny) + (nz < 0 ? -nz : nz);
    if (length < 1) length = 1;

    s32 shade = 3 + (light * 12) / (length * 7 + 1);
    if (shade < 2) shade = 2;
    if (shade > 15) shade = 15;

    triangleShade[index] = (u8)shade;

    s32 z = (rotated[tri[0]].z + rotated[tri[1]].z + rotated[tri[2]].z) / 3;
    s32 bucket = (z + FIX16(2.0)) >> 3;
    if (bucket < 0) bucket = 0;
    if (bucket >= DEPTH_BUCKETS) bucket = DEPTH_BUCKETS - 1;

    triangleBucket[index] = (u8)bucket;
}

static void uploadDirtyTiles(void)
{
    u16 i = 0;

    while (i < TILE_COUNT)
    {
        if (!dirty[i])
        {
            i++;
            continue;
        }

        u16 start = i;

        while (i < TILE_COUNT && dirty[i])
            i++;

        u16 count = i - start;

        VDP_loadTileData(
            &tileData[start * 8],
            TILE_BASE + start,
            count,
            DMA_QUEUE
        );

        for (u16 j = start; j < i; j++)
            dirty[j] = FALSE;
    }
}

static void initializeVideo(void)
{
    VDP_setEnable(FALSE);

    VDP_setScreenWidth320();
    VDP_setPlaneSize(64, 32, TRUE);

    for (u16 i = 0; i < 16; i++)
    {
        u16 r = i * 10;
        u16 g = i * 16;
        u16 b = i * 17;
        palette[i] = RGB24_TO_VDPCOLOR((r << 16) | (g << 8) | b);
    }

    PAL_setPalette(PAL0, palette, DMA);

    VDP_fillTileData(0, TILE_BASE, TILE_COUNT, TRUE);

    for (u16 i = 0; i < TILE_COUNT; i++)
    {
        tileMap[i] = TILE_ATTR_FULL(
            PAL0,
            FALSE,
            FALSE,
            FALSE,
            TILE_BASE + i
        );
    }

    VDP_setTileMapDataRect(
        BG_A,
        tileMap,
        0, 0,
        TILE_W, TILE_H,
        TILE_W,
        DMA
    );

    VDP_setEnable(TRUE);
}

int main(bool hardReset)
{
    (void)hardReset;

    initializeVideo();

    while (TRUE)
    {
        fix16 ax = angle;
        fix16 ay = (angle * 4) / 5;
        fix16 az = (angle * 3) / 5;

        fix16 cx = F16_cos(ax);
        fix16 sx = F16_sin(ax);
        fix16 cy = F16_cos(ay);
        fix16 sy = F16_sin(ay);
        fix16 cz = F16_cos(az);
        fix16 sz = F16_sin(az);

        s16 minX = SCREEN_W - 1;
        s16 minY = SCREEN_H - 1;
        s16 maxX = 0;
        s16 maxY = 0;

        for (u16 i = 0; i < TEAPOT_VERTEX_COUNT; i++)
        {
            Vec3 v;

            v.x = teapotVertices[i][0];
            v.y = teapotVertices[i][1];
            v.z = teapotVertices[i][2];

            v = rotateXYZ(v, cx, sx, cy, sy, cz, sz);

            rotated[i] = v;
            projected[i] = project(v);

            normalX[i] = (s16)(v.x >> 1);
            normalY[i] = (s16)(v.y >> 1);
            normalZ[i] = (s16)(v.z >> 1);

            if (projected[i].x < minX) minX = projected[i].x;
            if (projected[i].y < minY) minY = projected[i].y;
            if (projected[i].x > maxX) maxX = projected[i].x;
            if (projected[i].y > maxY) maxY = projected[i].y;
        }

        minX -= 2; minY -= 2; maxX += 2; maxY += 2;

        if (minX < 0) minX = 0;
        if (minY < 0) minY = 0;
        if (maxX >= SCREEN_W) maxX = SCREEN_W - 1;
        if (maxY >= SCREEN_H) maxY = SCREEN_H - 1;

        if (hasPrevious)
            clearRegion(previousMinX, previousMinY, previousMaxX, previousMaxY);

        clearRegion(minX, minY, maxX, maxY);

        for (u16 i = 0; i < TEAPOT_TRIANGLE_COUNT; i++)
            shadeTriangle(i);

        for (s16 bucket = DEPTH_BUCKETS - 1; bucket >= 0; bucket--)
        {
            for (u16 i = 0; i < TEAPOT_TRIANGLE_COUNT; i++)
            {
                if (triangleBucket[i] != bucket)
                    continue;

                const u16 *tri = teapotTriangles[i];

                rasterizeTriangle(
                    projected[tri[0]],
                    projected[tri[1]],
                    projected[tri[2]],
                    triangleShade[i]
                );
            }
        }

        uploadDirtyTiles();

        previousMinX = minX;
        previousMinY = minY;
        previousMaxX = maxX;
        previousMaxY = maxY;
        hasPrevious = TRUE;

        angle += FIX16(1.0);

        if (angle >= FIX16(360.0))
            angle -= FIX16(360.0);

        SYS_doVBlankProcess();
    }

    return 0;
}
