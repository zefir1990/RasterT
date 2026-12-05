#include <genesis.h>

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#define SCREEN_W 320
#define SCREEN_H 224

#define TILE_W 40
#define TILE_H 28

#define TILE_COUNT (TILE_W * TILE_H)
#define TILE_BASE TILE_USER_INDEX

#define FRAME_COLOR 2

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

typedef struct
{
    s16 minX;
    s16 minY;
    s16 maxX;
    s16 maxY;
    bool valid;
} Bounds;

extern void asm_rasterize(const s32 *params);

static u32 tileData[TILE_COUNT * 8];
static u8 dirty[TILE_COUNT];
static u16 tileMap[TILE_COUNT];

static s32 rasterParams[8];

static const Vec3 vertices[3] =
{
    { FIX16( 0.0), FIX16( 1.0), FIX16(0.0) },
    { FIX16(-1.0), FIX16(-1.0), FIX16(0.0) },
    { FIX16( 1.0), FIX16(-1.0), FIX16(0.0) }
};

static const u16 palette[16] =
{
    RGB24_TO_VDPCOLOR(0x000000),
    RGB24_TO_VDPCOLOR(0xFFFFFF),
    RGB24_TO_VDPCOLOR(0xFF0000),
    RGB24_TO_VDPCOLOR(0x00FF00),
    RGB24_TO_VDPCOLOR(0x0000FF),
    RGB24_TO_VDPCOLOR(0xFFFF00),
    RGB24_TO_VDPCOLOR(0xFF00FF),
    RGB24_TO_VDPCOLOR(0x00FFFF),
    RGB24_TO_VDPCOLOR(0x808080),
    RGB24_TO_VDPCOLOR(0xFF8000),
    RGB24_TO_VDPCOLOR(0x8000FF),
    RGB24_TO_VDPCOLOR(0x008000),
    RGB24_TO_VDPCOLOR(0x404040),
    RGB24_TO_VDPCOLOR(0xFF8080),
    RGB24_TO_VDPCOLOR(0x8080FF),
    RGB24_TO_VDPCOLOR(0xFFFF80)
};

static fix16 angle = FIX16(0);

static Point previousPoints[3];
static bool hasPrevious = FALSE;

static void markDirtyRect(s16 minX, s16 minY, s16 maxX, s16 maxY)
{
    if (minX < 0) minX = 0;
    if (minY < 0) minY = 0;
    if (maxX >= SCREEN_W) maxX = SCREEN_W - 1;
    if (maxY >= SCREEN_H) maxY = SCREEN_H - 1;

    if (minX > maxX || minY > maxY)
        return;

    s16 tx1 = minX >> 3;
    s16 ty1 = minY >> 3;
    s16 tx2 = maxX >> 3;
    s16 ty2 = maxY >> 3;

    for (s16 ty = ty1; ty <= ty2; ty++)
    {
        for (s16 tx = tx1; tx <= tx2; tx++)
        {
            dirty[ty * TILE_W + tx] = TRUE;
        }
    }
}

static fix16 multiply(fix16 a, fix16 b)
{
    return F16_mul(a, b);
}

static Vec3 rotateXYZ(Vec3 v, fix16 ax, fix16 ay, fix16 az)
{
    fix16 cx = F16_cos(ax);
    fix16 sx = F16_sin(ax);

    fix16 cy = F16_cos(ay);
    fix16 sy = F16_sin(ay);

    fix16 cz = F16_cos(az);
    fix16 sz = F16_sin(az);

    fix16 y;
    fix16 z;
    fix16 x;

    y = multiply(v.y, cx) - multiply(v.z, sx);
    z = multiply(v.y, sx) + multiply(v.z, cx);

    v.y = y;
    v.z = z;

    x = multiply(v.x, cy) + multiply(v.z, sy);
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
    fix16 focalLength = FIX16(110.0);

    fix16 z = v.z + cameraDistance;

    Point p;

    p.x = 160 + F16_toInt(
        F16_div(multiply(v.x, focalLength), z)
    );

    p.y = 112 - F16_toInt(
        F16_div(multiply(v.y, focalLength), z)
    );

    return p;
}

static Bounds getBounds(Point a, Point b, Point c)
{
    Bounds bounds;

    bounds.minX = MIN(a.x, MIN(b.x, c.x));
    bounds.maxX = MAX(a.x, MAX(b.x, c.x));

    bounds.minY = MIN(a.y, MIN(b.y, c.y));
    bounds.maxY = MAX(a.y, MAX(b.y, c.y));

    if (bounds.minX < 0) bounds.minX = 0;
    if (bounds.minY < 0) bounds.minY = 0;

    if (bounds.maxX >= SCREEN_W)
        bounds.maxX = SCREEN_W - 1;

    if (bounds.maxY >= SCREEN_H)
        bounds.maxY = SCREEN_H - 1;

    bounds.valid =
        bounds.minX <= bounds.maxX &&
        bounds.minY <= bounds.maxY;

    return bounds;
}

static void rasterize(const Point *points, u8 color)
{
    rasterParams[0] = points[0].x;
    rasterParams[1] = points[0].y;
    rasterParams[2] = points[1].x;
    rasterParams[3] = points[1].y;
    rasterParams[4] = points[2].x;
    rasterParams[5] = points[2].y;
    rasterParams[6] = color;
    rasterParams[7] = (s32)tileData;

    asm_rasterize(rasterParams);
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

    PAL_setPalette(PAL0, palette, DMA);

    VDP_fillTileData(
        0,
        TILE_BASE,
        TILE_COUNT,
        TRUE
    );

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
        if (hasPrevious)
        {
            Bounds oldBounds = getBounds(
                previousPoints[0],
                previousPoints[1],
                previousPoints[2]
            );

            if (oldBounds.valid)
            {
                markDirtyRect(
                    oldBounds.minX,
                    oldBounds.minY,
                    oldBounds.maxX,
                    oldBounds.maxY
                );

                rasterize(previousPoints, 0);
            }
        }

        fix16 ax = angle;
        fix16 ay = (angle * 4) / 5;
        fix16 az = (angle * 3) / 5;

        Point projected[3];

        for (u16 i = 0; i < 3; i++)
        {
            Vec3 v = rotateXYZ(vertices[i], ax, ay, az);
            projected[i] = project(v);
        }

        Bounds bounds = getBounds(
            projected[0],
            projected[1],
            projected[2]
        );

        if (bounds.valid)
        {
            markDirtyRect(
                bounds.minX,
                bounds.minY,
                bounds.maxX,
                bounds.maxY
            );

            rasterize(projected, FRAME_COLOR);

            for (u16 i = 0; i < 3; i++)
                previousPoints[i] = projected[i];

            hasPrevious = TRUE;
        }
        else
        {
            hasPrevious = FALSE;
        }

        uploadDirtyTiles();

        angle += FIX16(1.0);

        if (angle >= FIX16(360.0))
            angle -= FIX16(360.0);

        SYS_doVBlankProcess();
    }

    return 0;
}
