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

#define MAX_CUBES 8
#define CUBE_NEAR_DEPTH FIX16(3.5)
#define CUBE_FAR_DEPTH FIX16(6.0)
#define CUBE_CAMERA_DISTANCE FIX16(4.0)
#define CUBE_FOCAL_LENGTH FIX16(55.0)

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

typedef struct
{
    Vec3 position;
    fix16 angleX;
    fix16 angleY;
    fix16 angleZ;
} CubeInstance;

extern void asm_rasterize(const s32 *params);

static u32 tileData[TILE_COUNT * 8];
static u8 dirty[TILE_COUNT];
static u16 tileMap[TILE_COUNT];

static s32 rasterParams[8];

static CubeInstance cubes[MAX_CUBES];
static u16 cubeCount = 1;
static bool sceneDirty = TRUE;
static u16 previousJoy = 0;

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

#define FONT_TILE_COUNT 96
#define FONT_SHADOW_COLOR 4

typedef struct
{
    u8 code;
    u8 rows[7];
} FontGlyph;

static const FontGlyph demosceneGlyphs[] =
{
    { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '(', { 0x06, 0x08, 0x08, 0x08, 0x08, 0x08, 0x06 } },
    { ')', { 0x0C, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0C } },
    { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { ':', { 0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00 } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'a', { 0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F } },
    { 'b', { 0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x1E } },
    { 'd', { 0x01, 0x01, 0x0F, 0x11, 0x11, 0x11, 0x0F } },
    { 'e', { 0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E } },
    { 'f', { 0x06, 0x08, 0x1E, 0x08, 0x08, 0x08, 0x08 } },
    { 'i', { 0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E } },
    { 'm', { 0x00, 0x00, 0x1E, 0x15, 0x15, 0x15, 0x15 } },
    { 'o', { 0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E } },
    { 'p', { 0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10 } },
    { 'r', { 0x00, 0x00, 0x16, 0x18, 0x10, 0x10, 0x10 } },
    { 's', { 0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E } },
    { 't', { 0x08, 0x08, 0x1E, 0x08, 0x08, 0x09, 0x06 } },
    { 'v', { 0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'y', { 0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E } },
    { 'z', { 0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F } }
};

static u32 demosceneFontTiles[FONT_TILE_COUNT * 8];

static void setFontPixel(u32 *tileRows, u16 row, u16 col, u8 color)
{
    u16 shift = 28 - (col * 4);
    tileRows[row] = (tileRows[row] & ~(0xFu << shift)) | ((u32)(color & 0x0F) << shift);
}

static u8 getFontPixel(const u32 *tileRows, u16 row, u16 col)
{
    return (tileRows[row] >> (28 - (col * 4))) & 0x0F;
}

static void buildDemosceneFont(void)
{
    static const u8 gradient[8] = { 1, 15, 15, 9, 9, 2, 6, 0 };

    for (u16 tile = 0; tile < FONT_TILE_COUNT; tile++)
    {
        for (u16 row = 0; row < 8; row++)
            demosceneFontTiles[tile * 8 + row] = 0;
    }

    const u16 glyphCount = sizeof(demosceneGlyphs) / sizeof(demosceneGlyphs[0]);

    for (u16 glyph = 0; glyph < glyphCount; glyph++)
    {
        u16 tile = demosceneGlyphs[glyph].code - 32;
        u32 *tileRows = &demosceneFontTiles[tile * 8];

        for (u16 row = 0; row < 7; row++)
        {
            u8 bits = demosceneGlyphs[glyph].rows[row];

            for (u16 col = 0; col < 5; col++)
            {
                if (bits & (0x10 >> col))
                    setFontPixel(tileRows, row, col, gradient[row]);
            }
        }

        for (u16 row = 0; row < 7; row++)
        {
            u8 bits = demosceneGlyphs[glyph].rows[row];

            for (u16 col = 0; col < 5; col++)
            {
                if ((bits & (0x10 >> col)) && (getFontPixel(tileRows, row + 1, col + 1) == 0))
                    setFontPixel(tileRows, row + 1, col + 1, FONT_SHADOW_COLOR);
            }
        }
    }

    VDP_loadTileData(demosceneFontTiles, TILE_FONT_INDEX, FONT_TILE_COUNT, DMA);
}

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

static Bounds lastBounds;
static bool hasLastBounds = FALSE;
static bool hasRendered = FALSE;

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

static void expandBounds(Bounds *accumulator, const Bounds *bounds)
{
    if (!bounds->valid)
        return;

    if (!accumulator->valid)
    {
        *accumulator = *bounds;
        return;
    }

    accumulator->minX = MIN(accumulator->minX, bounds->minX);
    accumulator->minY = MIN(accumulator->minY, bounds->minY);
    accumulator->maxX = MAX(accumulator->maxX, bounds->maxX);
    accumulator->maxY = MAX(accumulator->maxY, bounds->maxY);
}

static fix16 wrapAngle(fix16 angle)
{
    if (angle < 0)
        angle += FIX16(360.0);

    if (angle >= FIX16(360.0))
        angle -= FIX16(360.0);

    return angle;
}

static void addCube(void)
{
    if (cubeCount >= MAX_CUBES)
        return;

    s16 targetX = CANVAS_X + 20 + (s16)(random() % (CANVAS_W - 40));
    s16 targetY = CANVAS_Y + 16 + (s16)(random() % (CANVAS_H - 32));
    fix16 depthRange = CUBE_FAR_DEPTH - CUBE_NEAR_DEPTH;
    fix16 depth = CUBE_NEAR_DEPTH + (fix16)(random() % (depthRange + 1));

    fix16 offsetX = targetX - 160;
    fix16 offsetY = targetY - 112;

    cubes[cubeCount].position.x =
        F16_div(F16_mul(FIX16(offsetX), depth), CUBE_FOCAL_LENGTH);
    cubes[cubeCount].position.y =
        -F16_div(F16_mul(FIX16(offsetY), depth), CUBE_FOCAL_LENGTH);
    cubes[cubeCount].position.z = depth - CUBE_CAMERA_DISTANCE;
    cubes[cubeCount].angleX = (fix16)(random() % (360 * 64));
    cubes[cubeCount].angleY = (fix16)(random() % (360 * 64));
    cubes[cubeCount].angleZ = (fix16)(random() % (360 * 64));

    cubeCount++;
    sceneDirty = TRUE;
}

static void removeCube(void)
{
    if (cubeCount == 0)
        return;

    cubeCount--;
    sceneDirty = TRUE;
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
    fix16 z = v.z + CUBE_CAMERA_DISTANCE;

    Point p;

    p.x = 160 + F16_toInt(
        F16_div(multiply(v.x, CUBE_FOCAL_LENGTH), z)
    );

    p.y = 112 - F16_toInt(
        F16_div(multiply(v.y, CUBE_FOCAL_LENGTH), z)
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

    buildDemosceneFont();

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

    VDP_setTextPlane(BG_A);
    VDP_setTextPalette(PAL0);
    VDP_setTextPriority(TRUE);

    VDP_drawText("RasterT by zefir1990 (2026)", 6, 26);
    VDP_drawText("A: add  B: remove  D-pad: rotate", 4, 27);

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
        u16 pressed = joy & ~previousJoy;
        fix16 speed = FIX16(8.0);

        if (pressed & BUTTON_A) addCube();
        if (pressed & BUTTON_B) removeCube();

        bool orientationDirty = FALSE;

        if (pressed & BUTTON_START)
        {
            for (u16 cube = 0; cube < cubeCount; cube++)
            {
                cubes[cube].angleX = FIX16(0);
                cubes[cube].angleY = FIX16(0);
                cubes[cube].angleZ = FIX16(0);
            }

            orientationDirty = TRUE;
        }

        fix16 deltaX = FIX16(0);
        fix16 deltaY = FIX16(0);

        if (joy & BUTTON_LEFT) deltaY -= speed;
        if (joy & BUTTON_RIGHT) deltaY += speed;
        if (joy & BUTTON_UP) deltaX -= speed;
        if (joy & BUTTON_DOWN) deltaX += speed;

        if ((deltaX != FIX16(0)) || (deltaY != FIX16(0)))
        {
            for (u16 cube = 0; cube < cubeCount; cube++)
            {
                cubes[cube].angleX = wrapAngle(cubes[cube].angleX + deltaX);
                cubes[cube].angleY = wrapAngle(cubes[cube].angleY + deltaY);
            }

            orientationDirty = TRUE;
        }

        previousJoy = joy;

        if (!sceneDirty && !orientationDirty && hasRendered)
        {
            SYS_doVBlankProcess();
            continue;
        }

        Bounds previousBounds = lastBounds;
        bool hasPreviousBounds = hasLastBounds;

        Point cubePoints[MAX_CUBES][CUBE_VERTICES];
        Bounds cubeBounds[MAX_CUBES];
        fix16 cubeDepth[MAX_CUBES];
        u16 drawOrder[MAX_CUBES];

        Bounds sceneBounds;
        sceneBounds.valid = FALSE;

        for (u16 cube = 0; cube < cubeCount; cube++)
        {
            Vec3 position = cubes[cube].position;

            fix16 cx = F16_cos(cubes[cube].angleX);
            fix16 sx = F16_sin(cubes[cube].angleX);
            fix16 cy = F16_cos(cubes[cube].angleY);
            fix16 sy = F16_sin(cubes[cube].angleY);
            fix16 cz = F16_cos(cubes[cube].angleZ);
            fix16 sz = F16_sin(cubes[cube].angleZ);

            for (u16 vertex = 0; vertex < CUBE_VERTICES; vertex++)
            {
                Vec3 rotated = rotateXYZ(cubeVertices[vertex], cx, sx, cy, sy, cz, sz);

                rotated.x += position.x;
                rotated.y += position.y;
                rotated.z += position.z;

                cubePoints[cube][vertex] = project(rotated);
            }

            cubeBounds[cube] = boundsOfPoints(cubePoints[cube]);
            cubeDepth[cube] = position.z + CUBE_CAMERA_DISTANCE;

            expandBounds(&sceneBounds, &cubeBounds[cube]);
        }

        for (u16 cube = 0; cube < cubeCount; cube++)
            drawOrder[cube] = cube;

        for (u16 i = 1; i < cubeCount; i++)
        {
            u16 key = drawOrder[i];
            s16 j = (s16)i - 1;

            while (j >= 0 && cubeDepth[drawOrder[j]] < cubeDepth[key])
            {
                drawOrder[j + 1] = drawOrder[j];
                j--;
            }

            drawOrder[j + 1] = key;
        }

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

        if (sceneBounds.valid)
        {
            markDirtyRect(
                sceneBounds.minX,
                sceneBounds.minY,
                sceneBounds.maxX,
                sceneBounds.maxY
            );

            for (u16 index = 0; index < cubeCount; index++)
            {
                u16 cube = drawOrder[index];

                if (!cubeBounds[cube].valid)
                    continue;

                for (u16 face = 0; face < CUBE_FACES; face++)
                {
                    if (faceIsVisible(cubePoints[cube], cubeFaces[face]))
                        drawFace(cubePoints[cube], face, faceColors[face]);
                }
            }
        }

        Bounds uploadBounds;
        uploadBounds.valid = FALSE;

        if (hasPreviousBounds)
            expandBounds(&uploadBounds, &previousBounds);
        if (sceneBounds.valid)
            expandBounds(&uploadBounds, &sceneBounds);

        if (uploadBounds.valid)
        {
            uploadDirtyTiles(
                uploadBounds.minX,
                uploadBounds.minY,
                uploadBounds.maxX,
                uploadBounds.maxY
            );
        }

        lastBounds = sceneBounds;
        hasLastBounds = sceneBounds.valid;
        hasRendered = TRUE;
        sceneDirty = FALSE;

        SYS_doVBlankProcess();
    }

    return 0;
}
