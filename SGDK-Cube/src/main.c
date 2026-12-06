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

#define CANVAS_X 80
#define CANVAS_Y 56
#define CANVAS_W 160
#define CANVAS_H 112
#define CANVAS_BORDER_COLOR 1
#define CANVAS_BORDER_THICKNESS 1

#define CUBE_VERTICES 8
#define CUBE_FACES 6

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

static const Vec3 cubeVertices[CUBE_VERTICES] =
{
    { FIX16(-1.0), FIX16(-1.0), FIX16(-1.0) },
    { FIX16( 1.0), FIX16(-1.0), FIX16(-1.0) },
    { FIX16( 1.0), FIX16( 1.0), FIX16(-1.0) },
    { FIX16(-1.0), FIX16( 1.0), FIX16(-1.0) },
    { FIX16(-1.0), FIX16(-1.0), FIX16( 1.0) },
    { FIX16( 1.0), FIX16(-1.0), FIX16( 1.0) },
    { FIX16( 1.0), FIX16( 1.0), FIX16( 1.0) },
    { FIX16(-1.0), FIX16( 1.0), FIX16( 1.0) }
};

static const u8 cubeFaces[CUBE_FACES][4] =
{
    { 0, 3, 2, 1 },
    { 4, 5, 6, 7 },
    { 0, 4, 7, 3 },
    { 1, 2, 6, 5 },
    { 3, 7, 6, 2 },
    { 0, 1, 5, 4 }
};

static const u8 faceColors[CUBE_FACES] = { 2, 3, 4, 5, 6, 7 };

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

static fix16 angleX = FIX16(0);
static fix16 angleY = FIX16(0);
static fix16 angleZ = FIX16(0);

static Bounds lastBounds;
static bool hasLastBounds = FALSE;
static bool hasRendered = FALSE;

static fix16 lastRenderAngleX = FIX16(0);
static fix16 lastRenderAngleY = FIX16(0);
static fix16 lastRenderAngleZ = FIX16(0);

static fix16 cachedAngleX = FIX16(0);
static fix16 cachedCosX = FIX16(1.0);
static fix16 cachedSinX = FIX16(0);
static fix16 cachedAngleY = FIX16(0);
static fix16 cachedCosY = FIX16(1.0);
static fix16 cachedSinY = FIX16(0);
static fix16 cachedAngleZ = FIX16(0);
static fix16 cachedCosZ = FIX16(1.0);
static fix16 cachedSinZ = FIX16(0);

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

static void clearBoundsTiles(s16 minX, s16 minY, s16 maxX, s16 maxY)
{
    s16 tx1 = minX >> 3;
    s16 tx2 = maxX >> 3;
    s16 ty1 = minY >> 3;
    s16 ty2 = maxY >> 3;

    for (s16 ty = ty1; ty <= ty2; ty++)
    {
        u32 *pixels = &tileData[(ty * TILE_W + tx1) * 8];
        u32 *pixelsEnd = pixels + (tx2 - tx1 + 1) * 8;

        while (pixels < pixelsEnd)
            *pixels++ = 0;
    }
}

static void setPixel(u16 x, u16 y, u8 color)
{
    if (x >= SCREEN_W || y >= SCREEN_H)
        return;

    u16 tileIndex = (y >> 3) * TILE_W + (x >> 3);
    u8 *tileBytes = (u8 *)&tileData[tileIndex * 8];
    u16 byteIndex = (y & 7) * 4 + ((x & 7) >> 1);

    if (x & 1)
        tileBytes[byteIndex] = (tileBytes[byteIndex] & 0xF0) | (color & 0x0F);
    else
        tileBytes[byteIndex] = (tileBytes[byteIndex] & 0x0F) | ((color & 0x0F) << 4);
}

static void drawCanvasBorder(void)
{
    s16 right = CANVAS_X + CANVAS_W - 1;
    s16 bottom = CANVAS_Y + CANVAS_H - 1;

    for (u16 thickness = 0; thickness < CANVAS_BORDER_THICKNESS; thickness++)
    {
        s16 left = CANVAS_X + thickness;
        s16 top = CANVAS_Y + thickness;
        s16 edgeRight = right - thickness;
        s16 edgeBottom = bottom - thickness;

        for (s16 x = left; x <= edgeRight; x++)
        {
            setPixel(x, top, CANVAS_BORDER_COLOR);
            setPixel(x, edgeBottom, CANVAS_BORDER_COLOR);
        }

        for (s16 y = top; y <= edgeBottom; y++)
        {
            setPixel(left, y, CANVAS_BORDER_COLOR);
            setPixel(edgeRight, y, CANVAS_BORDER_COLOR);
        }
    }
}

static fix16 multiply(fix16 a, fix16 b)
{
    return F16_mul(a, b);
}

static Vec3 rotateXYZ(Vec3 v, fix16 cx, fix16 sx, fix16 cy, fix16 sy, fix16 cz, fix16 sz)
{
    if (!(cx == FIX16(1.0) && sx == FIX16(0)))
    {
        fix16 y = multiply(v.y, cx) - multiply(v.z, sx);
        fix16 z = multiply(v.y, sx) + multiply(v.z, cx);

        v.y = y;
        v.z = z;
    }

    if (!(cy == FIX16(1.0) && sy == FIX16(0)))
    {
        fix16 x = multiply(v.x, cy) + multiply(v.z, sy);
        fix16 z = -multiply(v.x, sy) + multiply(v.z, cy);

        v.x = x;
        v.z = z;
    }

    if (!(cz == FIX16(1.0) && sz == FIX16(0)))
    {
        fix16 x = multiply(v.x, cz) - multiply(v.y, sz);
        fix16 y = multiply(v.x, sz) + multiply(v.y, cz);

        v.x = x;
        v.y = y;
    }

    return v;
}

static Point project(Vec3 v)
{
    fix16 cameraDistance = FIX16(4.0);
    fix16 focalLength = FIX16(55.0);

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

static Bounds boundsOfPoints(const Point *points)
{
    Bounds bounds;

    bounds.minX = points[0].x;
    bounds.maxX = points[0].x;
    bounds.minY = points[0].y;
    bounds.maxY = points[0].y;

    for (u16 i = 1; i < CUBE_VERTICES; i++)
    {
        bounds.minX = MIN(bounds.minX, points[i].x);
        bounds.maxX = MAX(bounds.maxX, points[i].x);
        bounds.minY = MIN(bounds.minY, points[i].y);
        bounds.maxY = MAX(bounds.maxY, points[i].y);
    }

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

static bool faceIsVisible(const Point *points, const u8 *face)
{
    const Point *p0 = &points[face[0]];
    const Point *p1 = &points[face[1]];
    const Point *p2 = &points[face[2]];

    s32 area =
        ((s32)p1->x - p0->x) * ((s32)p2->y - p0->y) -
        ((s32)p1->y - p0->y) * ((s32)p2->x - p0->x);

    return area > 0;
}

static void rasterizeTriangle(Point a, Point b, Point c, u8 color)
{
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

static void drawFace(const Point *points, u16 faceIndex, u8 color)
{
    const u8 *face = cubeFaces[faceIndex];

    rasterizeTriangle(
        points[face[0]],
        points[face[1]],
        points[face[2]],
        color
    );

    rasterizeTriangle(
        points[face[0]],
        points[face[2]],
        points[face[3]],
        color
    );
}

static void uploadDirtyTiles(s16 minX, s16 minY, s16 maxX, s16 maxY)
{
    if (minX > maxX || minY > maxY)
        return;

    s16 tx1 = minX >> 3;
    s16 ty1 = minY >> 3;
    s16 tx2 = maxX >> 3;
    s16 ty2 = maxY >> 3;

    u16 i = (u16)(ty1 * TILE_W + tx1);
    u16 last = (u16)(ty2 * TILE_W + tx2);

    while (i <= last)
    {
        if (!dirty[i])
        {
            i++;
            continue;
        }

        u16 start = i;

        while (i <= last && dirty[i])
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

    drawCanvasBorder();

    s16 canvasRight = CANVAS_X + CANVAS_W - 1;
    s16 canvasBottom = CANVAS_Y + CANVAS_H - 1;

    markDirtyRect(CANVAS_X, CANVAS_Y, canvasRight, canvasBottom);
    uploadDirtyTiles(CANVAS_X, CANVAS_Y, canvasRight, canvasBottom);

    VDP_setEnable(TRUE);
}

int main(bool hardReset)
{
    (void)hardReset;

    JOY_init();

    initializeVideo();

    u16 frameSkip = 0;

    while (TRUE)
    {
        frameSkip++;

        if (frameSkip & 3)
        {
            SYS_doVBlankProcess();
            continue;
        }

        u16 joy = JOY_readJoypad(JOY_1);
        fix16 speed = FIX16(8.0);

        if (joy & BUTTON_START)
        {
            angleX = FIX16(0);
            angleY = FIX16(0);
            angleZ = FIX16(0);
        }
        if (joy & BUTTON_LEFT) angleY -= speed;
        if (joy & BUTTON_RIGHT) angleY += speed;
        if (joy & BUTTON_UP) angleX -= speed;
        if (joy & BUTTON_DOWN) angleX += speed;
        if (joy & BUTTON_A) angleZ -= speed;
        if (joy & BUTTON_B) angleZ += speed;

        if (angleX < 0) angleX += FIX16(360.0);
        if (angleX >= FIX16(360.0)) angleX -= FIX16(360.0);
        if (angleY < 0) angleY += FIX16(360.0);
        if (angleY >= FIX16(360.0)) angleY -= FIX16(360.0);
        if (angleZ < 0) angleZ += FIX16(360.0);
        if (angleZ >= FIX16(360.0)) angleZ -= FIX16(360.0);

        if (hasRendered &&
            angleX == lastRenderAngleX &&
            angleY == lastRenderAngleY &&
            angleZ == lastRenderAngleZ)
        {
            SYS_doVBlankProcess();
            continue;
        }

        Bounds previousBounds = lastBounds;
        bool hasPreviousBounds = hasLastBounds;

        fix16 ax = angleX;
        fix16 ay = angleY;
        fix16 az = angleZ;

        if (ax != cachedAngleX)
        {
            cachedAngleX = ax;
            cachedCosX = F16_cos(ax);
            cachedSinX = F16_sin(ax);
        }
        if (ay != cachedAngleY)
        {
            cachedAngleY = ay;
            cachedCosY = F16_cos(ay);
            cachedSinY = F16_sin(ay);
        }
        if (az != cachedAngleZ)
        {
            cachedAngleZ = az;
            cachedCosZ = F16_cos(az);
            cachedSinZ = F16_sin(az);
        }

        fix16 cx = cachedCosX;
        fix16 sx = cachedSinX;
        fix16 cy = cachedCosY;
        fix16 sy = cachedSinY;
        fix16 cz = cachedCosZ;
        fix16 sz = cachedSinZ;

        Point points[CUBE_VERTICES];

        for (u16 i = 0; i < CUBE_VERTICES; i++)
        {
            Vec3 v = rotateXYZ(cubeVertices[i], cx, sx, cy, sy, cz, sz);
            points[i] = project(v);
        }

        Bounds bounds = boundsOfPoints(points);

        bool visible[CUBE_FACES];

        for (u16 face = 0; face < CUBE_FACES; face++)
            visible[face] = bounds.valid && faceIsVisible(points, cubeFaces[face]);

        if (hasPreviousBounds)
        {
            markDirtyRect(
                previousBounds.minX,
                previousBounds.minY,
                previousBounds.maxX,
                previousBounds.maxY
            );

            clearBoundsTiles(
                previousBounds.minX,
                previousBounds.minY,
                previousBounds.maxX,
                previousBounds.maxY
            );
        }

        if (bounds.valid)
        {
            markDirtyRect(
                bounds.minX,
                bounds.minY,
                bounds.maxX,
                bounds.maxY
            );

            for (u16 face = 0; face < CUBE_FACES; face++)
            {
                if (visible[face])
                    drawFace(points, face, faceColors[face]);
            }
        }

        if (hasPreviousBounds && bounds.valid)
        {
            uploadDirtyTiles(
                MIN(previousBounds.minX, bounds.minX),
                MIN(previousBounds.minY, bounds.minY),
                MAX(previousBounds.maxX, bounds.maxX),
                MAX(previousBounds.maxY, bounds.maxY)
            );
        }
        else if (hasPreviousBounds)
        {
            uploadDirtyTiles(
                previousBounds.minX,
                previousBounds.minY,
                previousBounds.maxX,
                previousBounds.maxY
            );
        }
        else if (bounds.valid)
        {
            uploadDirtyTiles(
                bounds.minX,
                bounds.minY,
                bounds.maxX,
                bounds.maxY
            );
        }

        lastBounds = bounds;
        hasLastBounds = bounds.valid;
        hasRendered = TRUE;
        lastRenderAngleX = ax;
        lastRenderAngleY = ay;
        lastRenderAngleZ = az;

        SYS_doVBlankProcess();
    }

    return 0;
}
