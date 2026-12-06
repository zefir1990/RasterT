#include <genesis.h>

#define TILE_W 40
#define TILE_H 28

#define TILE_COUNT (TILE_W * TILE_H)

#define CANVAS_X 0
#define CANVAS_Y 40
#define CANVAS_W 320
#define CANVAS_H 136

#define CANVAS_TILE_X (CANVAS_X / 8)
#define CANVAS_TILE_Y (CANVAS_Y / 8)
#define CANVAS_TILE_W (CANVAS_W / 8)
#define CANVAS_TILE_H (CANVAS_H / 8)
#define CANVAS_TILE_COUNT (CANVAS_TILE_W * CANVAS_TILE_H)

#define TILE_SET_COUNT 2
#define TILE_SET_A TILE_USER_INDEX
#define TILE_SET_B (TILE_SET_A + CANVAS_TILE_COUNT)
#define TILE_BLANK (TILE_SET_B + CANVAS_TILE_COUNT)

#define MAX_OBJECTS 4
#define OBJECT_NEAR_DEPTH FIX16(4.5)
#define OBJECT_FAR_DEPTH FIX16(6.0)
#define CAMERA_DISTANCE FIX16(4.0)
#define FOCAL_LENGTH FIX16(55.0)

#define REST_ANGLE_X FIX16(-22.0)
#define REST_ANGLE_Y FIX16(38.0)
#define REST_ANGLE_Z FIX16(0.0)

#define MAX_MESH_VERTICES 48
#define MAX_MESH_FACES 64

#define OBJECT_SCALE FIX16(1.6)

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
    u8 a;
    u8 b;
    u8 c;
    u8 color;
    u8 layer;
} MeshFace;

typedef struct
{
    const Vec3 *vertices;
    const MeshFace *faces;
    u16 vertexCount;
    u16 faceCount;
} Mesh;

typedef struct
{
    const Mesh *mesh;
    Vec3 position;
    fix16 angleX;
    fix16 angleY;
    fix16 angleZ;
} ObjectInstance;

extern void asm_rasterize(const s32 *params);

static u32 tileData[CANVAS_TILE_COUNT * 8];
static u16 canvasMaps[TILE_SET_COUNT][CANVAS_TILE_COUNT];
static u16 screenMap[TILE_COUNT];
static u8 dirty[CANVAS_TILE_COUNT];
static Bounds setBounds[TILE_SET_COUNT];
static bool hasSetBounds[TILE_SET_COUNT] = { FALSE, FALSE };
static u8 frontSet = 0;
static bool hasRendered = FALSE;

static s32 rasterParams[8];

static ObjectInstance objects[MAX_OBJECTS];
static u16 objectCount = 1;
static bool sceneDirty = TRUE;
static u16 previousJoy = 0;

static Vec3 objectView[MAX_OBJECTS][MAX_MESH_VERTICES];
static Point objectScreen[MAX_OBJECTS][MAX_MESH_VERTICES];
static fix16 objectDepth[MAX_OBJECTS];
static u16 objectOrder[MAX_OBJECTS];

static fix16 faceDepth[MAX_MESH_FACES];
static u16 faceOrder[MAX_MESH_FACES];

static const Vec3 planeVertices[46] =
{
    { FIX16( 0.000), FIX16( 0.000), FIX16(-2.000) },
    { FIX16( 0.000), FIX16( 0.100), FIX16(-1.400) },
    { FIX16( 0.110), FIX16( 0.000), FIX16(-1.400) },
    { FIX16( 0.000), FIX16(-0.100), FIX16(-1.400) },
    { FIX16(-0.110), FIX16( 0.000), FIX16(-1.400) },
    { FIX16( 0.000), FIX16( 0.240), FIX16(-0.300) },
    { FIX16( 0.240), FIX16( 0.000), FIX16(-0.300) },
    { FIX16( 0.000), FIX16(-0.210), FIX16(-0.300) },
    { FIX16(-0.240), FIX16( 0.000), FIX16(-0.300) },
    { FIX16( 0.000), FIX16( 0.220), FIX16( 0.850) },
    { FIX16( 0.220), FIX16( 0.000), FIX16( 0.850) },
    { FIX16( 0.000), FIX16(-0.200), FIX16( 0.850) },
    { FIX16(-0.220), FIX16( 0.000), FIX16( 0.850) },
    { FIX16( 0.000), FIX16( 0.140), FIX16( 1.600) },
    { FIX16( 0.140), FIX16( 0.000), FIX16( 1.600) },
    { FIX16( 0.000), FIX16(-0.130), FIX16( 1.600) },
    { FIX16(-0.140), FIX16( 0.000), FIX16( 1.600) },
    { FIX16( 0.000), FIX16( 0.140), FIX16(-1.260) },
    { FIX16(-0.085), FIX16( 0.150), FIX16(-0.870) },
    { FIX16( 0.085), FIX16( 0.150), FIX16(-0.870) },
    { FIX16( 0.000), FIX16( 0.210), FIX16(-0.490) },
    { FIX16( 0.000), FIX16( 0.380), FIX16(-0.840) },
    { FIX16( 0.200), FIX16(-0.030), FIX16(-0.420) },
    { FIX16( 1.540), FIX16(-0.030), FIX16( 0.210) },
    { FIX16( 1.540), FIX16(-0.030), FIX16( 0.770) },
    { FIX16( 0.200), FIX16(-0.030), FIX16( 0.770) },
    { FIX16(-0.200), FIX16(-0.030), FIX16(-0.420) },
    { FIX16(-1.540), FIX16(-0.030), FIX16( 0.210) },
    { FIX16(-1.540), FIX16(-0.030), FIX16( 0.770) },
    { FIX16(-0.200), FIX16(-0.030), FIX16( 0.770) },
    { FIX16( 0.130), FIX16( 0.030), FIX16( 1.190) },
    { FIX16( 0.700), FIX16( 0.030), FIX16( 1.430) },
    { FIX16( 0.700), FIX16( 0.030), FIX16( 1.790) },
    { FIX16( 0.130), FIX16( 0.030), FIX16( 1.790) },
    { FIX16(-0.130), FIX16( 0.030), FIX16( 1.190) },
    { FIX16(-0.700), FIX16( 0.030), FIX16( 1.430) },
    { FIX16(-0.700), FIX16( 0.030), FIX16( 1.790) },
    { FIX16(-0.130), FIX16( 0.030), FIX16( 1.790) },
    { FIX16( 0.130), FIX16( 0.110), FIX16( 1.010) },
    { FIX16( 0.130), FIX16( 0.110), FIX16( 1.540) },
    { FIX16( 0.420), FIX16( 0.670), FIX16( 1.540) },
    { FIX16( 0.360), FIX16( 0.620), FIX16( 1.120) },
    { FIX16(-0.130), FIX16( 0.110), FIX16( 1.010) },
    { FIX16(-0.130), FIX16( 0.110), FIX16( 1.540) },
    { FIX16(-0.420), FIX16( 0.670), FIX16( 1.540) },
    { FIX16(-0.360), FIX16( 0.620), FIX16( 1.120) }
};

static const MeshFace planeFaces[46] =
{
    { 0, 1, 2, 8, 0 },
    { 0, 2, 3, 12, 0 },
    { 0, 3, 4, 12, 0 },
    { 0, 4, 1, 8, 0 },
    { 1, 2, 6, 8, 0 },
    { 1, 6, 5, 8, 0 },
    { 2, 3, 7, 12, 0 },
    { 2, 7, 6, 12, 0 },
    { 3, 4, 8, 12, 0 },
    { 3, 8, 7, 12, 0 },
    { 4, 1, 5, 8, 0 },
    { 4, 5, 8, 8, 0 },
    { 5, 6, 10, 8, 0 },
    { 5, 10, 9, 8, 0 },
    { 6, 7, 11, 12, 0 },
    { 6, 11, 10, 12, 0 },
    { 7, 8, 12, 12, 0 },
    { 7, 12, 11, 12, 0 },
    { 8, 5, 9, 8, 0 },
    { 8, 9, 12, 8, 0 },
    { 9, 10, 14, 8, 0 },
    { 9, 14, 13, 8, 0 },
    { 10, 11, 15, 12, 0 },
    { 10, 15, 14, 12, 0 },
    { 11, 12, 16, 12, 0 },
    { 11, 16, 15, 12, 0 },
    { 12, 9, 13, 8, 0 },
    { 12, 13, 16, 8, 0 },
    { 13, 14, 15, 9, 0 },
    { 13, 15, 16, 9, 0 },
    { 17, 18, 21, 14, 1 },
    { 17, 21, 19, 14, 1 },
    { 20, 19, 21, 14, 1 },
    { 20, 21, 18, 14, 1 },
    { 22, 23, 24, 12, 0 },
    { 22, 24, 25, 12, 0 },
    { 26, 27, 28, 12, 0 },
    { 26, 28, 29, 12, 0 },
    { 30, 31, 32, 12, 0 },
    { 30, 32, 33, 12, 0 },
    { 34, 35, 36, 12, 0 },
    { 34, 36, 37, 12, 0 },
    { 38, 39, 40, 8, 0 },
    { 38, 40, 41, 8, 0 },
    { 42, 43, 44, 8, 0 },
    { 42, 44, 45, 8, 0 }
};

static Vec3 planeScaledVertices[46];

static const Mesh planeMesh =
{
    planeScaledVertices,
    planeFaces,
    46,
    46
};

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
    RGB24_TO_VDPCOLOR(0xC0C0C0),
    RGB24_TO_VDPCOLOR(0xFF8000),
    RGB24_TO_VDPCOLOR(0x8000FF),
    RGB24_TO_VDPCOLOR(0x008000),
    RGB24_TO_VDPCOLOR(0x707070),
    RGB24_TO_VDPCOLOR(0xFF8080),
    RGB24_TO_VDPCOLOR(0x8080FF),
    RGB24_TO_VDPCOLOR(0xFFFF80)
};

static u16 tileSetBase(u8 set)
{
    return (set == 0) ? TILE_SET_A : TILE_SET_B;
}

static Bounds boundsOfPoints(const Point *points, u16 count)
{
    Bounds bounds;

    bounds.minX = points[0].x;
    bounds.maxX = points[0].x;
    bounds.minY = points[0].y;
    bounds.maxY = points[0].y;

    for (u16 index = 1; index < count; index++)
    {
        if (points[index].x < bounds.minX) bounds.minX = points[index].x;
        if (points[index].x > bounds.maxX) bounds.maxX = points[index].x;
        if (points[index].y < bounds.minY) bounds.minY = points[index].y;
        if (points[index].y > bounds.maxY) bounds.maxY = points[index].y;
    }

    if (bounds.minX < CANVAS_X) bounds.minX = CANVAS_X;
    if (bounds.minY < CANVAS_Y) bounds.minY = CANVAS_Y;
    if (bounds.maxX >= CANVAS_X + CANVAS_W) bounds.maxX = CANVAS_X + CANVAS_W - 1;
    if (bounds.maxY >= CANVAS_Y + CANVAS_H) bounds.maxY = CANVAS_Y + CANVAS_H - 1;

    bounds.valid =
        bounds.minX <= bounds.maxX &&
        bounds.minY <= bounds.maxY;

    return bounds;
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

    if (bounds->minX < accumulator->minX) accumulator->minX = bounds->minX;
    if (bounds->minY < accumulator->minY) accumulator->minY = bounds->minY;
    if (bounds->maxX > accumulator->maxX) accumulator->maxX = bounds->maxX;
    if (bounds->maxY > accumulator->maxY) accumulator->maxY = bounds->maxY;
}

static void markDirtyRect(const Bounds *bounds)
{
    if (!bounds->valid)
        return;

    s16 tileX1 = (bounds->minX - CANVAS_X) >> 3;
    s16 tileY1 = (bounds->minY - CANVAS_Y) >> 3;
    s16 tileX2 = (bounds->maxX - CANVAS_X) >> 3;
    s16 tileY2 = (bounds->maxY - CANVAS_Y) >> 3;

    for (s16 tileY = tileY1; tileY <= tileY2; tileY++)
    {
        for (s16 tileX = tileX1; tileX <= tileX2; tileX++)
            dirty[tileY * CANVAS_TILE_W + tileX] = TRUE;
    }
}

static void clearBoundsTiles(const Bounds *bounds)
{
    if (!bounds->valid)
        return;

    s16 tileX1 = (bounds->minX - CANVAS_X) >> 3;
    s16 tileX2 = (bounds->maxX - CANVAS_X) >> 3;
    s16 tileY1 = (bounds->minY - CANVAS_Y) >> 3;
    s16 tileY2 = (bounds->maxY - CANVAS_Y) >> 3;

    for (s16 tileY = tileY1; tileY <= tileY2; tileY++)
    {
        u32 *pixels = &tileData[(tileY * CANVAS_TILE_W + tileX1) * 8];
        u32 *pixelsEnd = pixels + (tileX2 - tileX1 + 1) * 8;

        while (pixels < pixelsEnd)
            *pixels++ = 0;
    }
}

static void uploadDirtyTiles(u8 set)
{
    u16 base = tileSetBase(set);
    u16 index = 0;

    while (index < CANVAS_TILE_COUNT)
    {
        if (!dirty[index])
        {
            index++;
            continue;
        }

        u16 start = index;

        while (index < CANVAS_TILE_COUNT && dirty[index])
            index++;

        VDP_loadTileData(
            &tileData[start * 8],
            base + start,
            index - start,
            CPU
        );

        for (u16 tile = start; tile < index; tile++)
            dirty[tile] = FALSE;
    }
}

static void showCanvas(u8 set)
{
    VDP_setTileMapDataRect(
        BG_A,
        canvasMaps[set],
        CANVAS_TILE_X,
        CANVAS_TILE_Y,
        CANVAS_TILE_W,
        CANVAS_TILE_H,
        CANVAS_TILE_W,
        DMA_QUEUE
    );
}

static void buildCanvasMaps(void)
{
    for (u16 index = 0; index < CANVAS_TILE_COUNT; index++)
    {
        canvasMaps[0][index] = TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_SET_A + index);
        canvasMaps[1][index] = TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_SET_B + index);
    }
}

static void buildScreenMap(void)
{
    u16 blank = TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_BLANK);

    for (u16 index = 0; index < TILE_COUNT; index++)
        screenMap[index] = blank;

    for (u16 row = 0; row < CANVAS_TILE_H; row++)
    {
        u16 destination = (CANVAS_TILE_Y + row) * TILE_W + CANVAS_TILE_X;
        u16 source = row * CANVAS_TILE_W;

        for (u16 column = 0; column < CANVAS_TILE_W; column++)
            screenMap[destination + column] = canvasMaps[0][source + column];
    }
}

static fix16 wrapAngle(fix16 angle)
{
    if (angle < 0)
        angle += FIX16(360.0);

    if (angle >= FIX16(360.0))
        angle -= FIX16(360.0);

    return angle;
}

static void addObject(void)
{
    if (objectCount >= MAX_OBJECTS)
        return;

    s16 targetX = CANVAS_X + 48 + (s16)(random() % (CANVAS_W - 96));
    s16 targetY = CANVAS_Y + 48 + (s16)(random() % (CANVAS_H - 96));
    fix16 depthRange = OBJECT_FAR_DEPTH - OBJECT_NEAR_DEPTH;
    fix16 depth = OBJECT_NEAR_DEPTH + (fix16)(random() % (depthRange + 1));

    fix16 offsetX = targetX - 160;
    fix16 offsetY = targetY - 112;

    ObjectInstance *object = &objects[objectCount];

    object->mesh = &planeMesh;
    object->position.x =
        F16_div(F16_mul(FIX16(offsetX), depth), FOCAL_LENGTH);
    object->position.y =
        -F16_div(F16_mul(FIX16(offsetY), depth), FOCAL_LENGTH);
    object->position.z = depth - CAMERA_DISTANCE;
    object->angleX = (fix16)(random() % (360 * 64));
    object->angleY = (fix16)(random() % (360 * 64));
    object->angleZ = (fix16)(random() % (360 * 64));

    objectCount++;
    sceneDirty = TRUE;
}

static void removeObject(void)
{
    if (objectCount == 0)
        return;

    objectCount--;
    sceneDirty = TRUE;
}

static void initializeMeshes(void)
{
    for (u16 vertex = 0; vertex < 46; vertex++)
    {
        const Vec3 *source = &planeVertices[vertex];
        Vec3 *target = &planeScaledVertices[vertex];

        target->x = F16_mul(source->x, OBJECT_SCALE);
        target->y = F16_mul(source->y, OBJECT_SCALE);
        target->z = F16_mul(source->z, OBJECT_SCALE);
    }
}

static void initializeScene(void)
{
    ObjectInstance *object = &objects[0];

    object->mesh = &planeMesh;
    object->position.x = 0;
    object->position.y = 0;
    object->position.z = 0;
    object->angleX = REST_ANGLE_X;
    object->angleY = REST_ANGLE_Y;
    object->angleZ = REST_ANGLE_Z;

    objectCount = 1;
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
    fix16 z = v.z + CAMERA_DISTANCE;

    Point p;

    p.x = 160 + F16_toInt(
        F16_div(multiply(v.x, FOCAL_LENGTH), z)
    );

    p.y = 112 - F16_toInt(
        F16_div(multiply(v.y, FOCAL_LENGTH), z)
    );

    return p;
}

static void rasterizeTriangle(Point a, Point b, Point c, u8 color)
{
    rasterParams[0] = a.x - CANVAS_X;
    rasterParams[1] = a.y - CANVAS_Y;
    rasterParams[2] = b.x - CANVAS_X;
    rasterParams[3] = b.y - CANVAS_Y;
    rasterParams[4] = c.x - CANVAS_X;
    rasterParams[5] = c.y - CANVAS_Y;
    rasterParams[6] = color;
    rasterParams[7] = (s32)tileData;

    asm_rasterize(rasterParams);
}

static void transformObject(u16 index)
{
    const ObjectInstance *object = &objects[index];
    const Mesh *mesh = object->mesh;

    fix16 cx = F16_cos(object->angleX);
    fix16 sx = F16_sin(object->angleX);
    fix16 cy = F16_cos(object->angleY);
    fix16 sy = F16_sin(object->angleY);
    fix16 cz = F16_cos(object->angleZ);
    fix16 sz = F16_sin(object->angleZ);

    Vec3 *view = objectView[index];
    Point *screen = objectScreen[index];

    for (u16 vertex = 0; vertex < mesh->vertexCount; vertex++)
    {
        Vec3 transformed = rotateXYZ(mesh->vertices[vertex], cx, sx, cy, sy, cz, sz);

        transformed.x += object->position.x;
        transformed.y += object->position.y;
        transformed.z += object->position.z;

        view[vertex] = transformed;
        screen[vertex] = project(transformed);
    }

    objectDepth[index] = object->position.z + CAMERA_DISTANCE;
}

static void sortObjects(void)
{
    for (u16 index = 0; index < objectCount; index++)
        objectOrder[index] = index;

    for (u16 i = 1; i < objectCount; i++)
    {
        u16 key = objectOrder[i];
        s16 j = (s16)i - 1;

        while (j >= 0 && objectDepth[objectOrder[j]] < objectDepth[key])
        {
            objectOrder[j + 1] = objectOrder[j];
            j--;
        }

        objectOrder[j + 1] = key;
    }
}

static bool faceBefore(const Mesh *mesh, u16 faceA, u16 faceB)
{
    u8 layerA = mesh->faces[faceA].layer;
    u8 layerB = mesh->faces[faceB].layer;

    if (layerA != layerB)
        return layerA < layerB;

    return faceDepth[faceA] > faceDepth[faceB];
}

static void drawObject(u16 index)
{
    const Mesh *mesh = objects[index].mesh;
    const Vec3 *view = objectView[index];
    const Point *screen = objectScreen[index];

    for (u16 face = 0; face < mesh->faceCount; face++)
    {
        const MeshFace *triangle = &mesh->faces[face];

        faceDepth[face] =
            (view[triangle->a].z + view[triangle->b].z + view[triangle->c].z) / 3;
        faceOrder[face] = face;
    }

    for (u16 i = 1; i < mesh->faceCount; i++)
    {
        u16 key = faceOrder[i];
        s16 j = (s16)i - 1;

        while (j >= 0 && faceBefore(mesh, key, faceOrder[j]))
        {
            faceOrder[j + 1] = faceOrder[j];
            j--;
        }

        faceOrder[j + 1] = key;
    }

    for (u16 i = 0; i < mesh->faceCount; i++)
    {
        const MeshFace *triangle = &mesh->faces[faceOrder[i]];

        rasterizeTriangle(
            screen[triangle->a],
            screen[triangle->b],
            screen[triangle->c],
            triangle->color
        );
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
        TILE_SET_A,
        TILE_SET_COUNT * CANVAS_TILE_COUNT + 1,
        TRUE
    );

    buildDemosceneFont();
    buildCanvasMaps();
    buildScreenMap();

    VDP_setTileMapDataRect(
        BG_A,
        screenMap,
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

    frontSet = 0;
    hasRendered = FALSE;

    VDP_setEnable(TRUE);
}

int main(bool hardReset)
{
    (void)hardReset;

    JOY_init();

    initializeVideo();
    initializeMeshes();
    initializeScene();

    previousJoy = JOY_readJoypad(JOY_1);

    u16 frameSkip = 0;

    while (TRUE)
    {
        frameSkip++;

        if (frameSkip & 1)
        {
            SYS_doVBlankProcess();
            continue;
        }

        u16 joy = JOY_readJoypad(JOY_1);
        u16 pressed = joy & ~previousJoy;
        fix16 speed = FIX16(4.0);

        if (pressed & BUTTON_A) addObject();
        if (pressed & BUTTON_B) removeObject();

        bool orientationDirty = FALSE;

        if (pressed & BUTTON_START)
        {
            for (u16 object = 0; object < objectCount; object++)
            {
                objects[object].angleX = REST_ANGLE_X;
                objects[object].angleY = REST_ANGLE_Y;
                objects[object].angleZ = REST_ANGLE_Z;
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
            for (u16 object = 0; object < objectCount; object++)
            {
                objects[object].angleX = wrapAngle(objects[object].angleX + deltaX);
                objects[object].angleY = wrapAngle(objects[object].angleY + deltaY);
            }

            orientationDirty = TRUE;
        }

        previousJoy = joy;

        if (!sceneDirty && !orientationDirty && hasRendered)
        {
            SYS_doVBlankProcess();
            continue;
        }

        Bounds sceneBounds;
        sceneBounds.valid = FALSE;

        for (u16 object = 0; object < objectCount; object++)
        {
            transformObject(object);

            Bounds objectBounds = boundsOfPoints(
                objectScreen[object],
                objects[object].mesh->vertexCount
            );

            expandBounds(&sceneBounds, &objectBounds);
        }

        sortObjects();

        u8 backSet = frontSet ^ 1;

        if (hasSetBounds[backSet])
        {
            clearBoundsTiles(&setBounds[backSet]);
            markDirtyRect(&setBounds[backSet]);
        }

        if (sceneBounds.valid)
        {
            for (u16 index = 0; index < objectCount; index++)
                drawObject(objectOrder[index]);

            markDirtyRect(&sceneBounds);
        }

        uploadDirtyTiles(backSet);
        showCanvas(backSet);

        setBounds[backSet] = sceneBounds;
        hasSetBounds[backSet] = sceneBounds.valid;

        hasRendered = TRUE;
        sceneDirty = FALSE;

        SYS_doVBlankProcess();

        frontSet = backSet;
    }

    return 0;
}
