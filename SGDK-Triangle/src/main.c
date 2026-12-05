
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

typedef struct {
    fix16 x;
    fix16 y;
    fix16 z;
} Vec3;

typedef struct {
    s16 x;
    s16 y;
} Point;

typedef struct {
    s16 minX;
    s16 minY;
    s16 maxX;
    s16 maxY;
    bool valid;
} Bounds;

// 1120 tiles, 32 bytes per tile.
// u32 storage ensures DMA source alignment.
static u32 tileData[TILE_COUNT * 8];

static u8 dirty[TILE_COUNT];
static u16 tileMap[TILE_COUNT];

static const Vec3 vertices[3] = {
    { FIX16( 0.0), FIX16( 1.0), FIX16(0.0) },
    { FIX16(-1.0), FIX16(-1.0), FIX16(0.0) },
    { FIX16( 1.0), FIX16(-1.0), FIX16(0.0) }
};

static const u16 palette[16] = {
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

static Bounds previousBounds = {
    0, 0, 0, 0, FALSE
};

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

    for (s16 ty = ty1; ty <= ty2; ty++) {
        for (s16 tx = tx1; tx <= tx2; tx++) {
            dirty[ty * TILE_W + tx] = TRUE;
        }
    }
}

static void setPixel(s16 x, s16 y, u8 color)
{
    if (x < 0 || x >= SCREEN_W ||
        y < 0 || y >= SCREEN_H)
        return;

    u16 tile = (y >> 3) * TILE_W + (x >> 3);

    u16 px = x & 7;
    u16 py = y & 7;

    // Genesis tile: 8 rows, 4 bytes per row.
    u16 offset = tile * 32 + py * 4 + (px >> 1);

    u8 *data = (u8 *)tileData;
    u8 value = data[offset];

    if (px & 1)
        value = (value & 0xF0) | (color & 0x0F);
    else
        value = (value & 0x0F) | ((color & 0x0F) << 4);

    data[offset] = value;
}

static void clearRect(Bounds bounds)
{
    if (!bounds.valid)
        return;

    markDirtyRect(
        bounds.minX,
        bounds.minY,
        bounds.maxX,
        bounds.maxY
    );

    for (s16 y = bounds.minY; y <= bounds.maxY; y++) {
        for (s16 x = bounds.minX; x <= bounds.maxX; x++) {
            setPixel(x, y, 0);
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

    // X rotation
    y = multiply(v.y, cx) - multiply(v.z, sx);
    z = multiply(v.y, sx) + multiply(v.z, cx);

    v.y = y;
    v.z = z;

    // Y rotation
    x = multiply(v.x, cy) + multiply(v.z, sy);
    z = -multiply(v.x, sy) + multiply(v.z, cy);

    v.x = x;
    v.z = z;

    // Z rotation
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

static s32 edge(Point a, Point b, s16 x, s16 y)
{
    return ((s32)x - a.x) * ((s32)b.y - a.y)
         - ((s32)y - a.y) * ((s32)b.x - a.x);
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

static void drawTriangle(Point a, Point b, Point c)
{
    Bounds bounds = getBounds(a, b, c);

    if (!bounds.valid)
        return;

    markDirtyRect(
        bounds.minX,
        bounds.minY,
        bounds.maxX,
        bounds.maxY
    );

    s32 area = edge(a, b, c.x, c.y);

    if (area == 0)
        return;

    for (s16 y = bounds.minY; y <= bounds.maxY; y++) {
        for (s16 x = bounds.minX; x <= bounds.maxX; x++) {
            s32 w0 = edge(b, c, x, y);
            s32 w1 = edge(c, a, x, y);
            s32 w2 = edge(a, b, x, y);

            if ((area > 0 &&
                 w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                (area < 0 &&
                 w0 <= 0 && w1 <= 0 && w2 <= 0)) {

                setPixel(x, y, FRAME_COLOR);
            }
        }
    }
}

static void uploadDirtyTiles(void)
{
    u16 i = 0;

    while (i < TILE_COUNT) {
        if (!dirty[i]) {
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

    // Initialize all tile patterns as black.
    VDP_fillTileData(
        0,
        TILE_BASE,
        TILE_COUNT,
        TRUE
    );

    // Every screen cell references its own tile.
    for (u16 i = 0; i < TILE_COUNT; i++) {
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

    while (TRUE) {
        // Remove the previous triangle.
        clearRect(previousBounds);

        // Three independent rotation speeds.
        fix16 ax = angle;
        fix16 ay = (angle * 4) / 5;
        fix16 az = (angle * 3) / 5;

        Point projected[3];

        for (u16 i = 0; i < 3; i++) {
            Vec3 v = rotateXYZ(vertices[i], ax, ay, az);
            projected[i] = project(v);
        }

        previousBounds = getBounds(
            projected[0],
            projected[1],
            projected[2]
        );

        drawTriangle(
            projected[0],
            projected[1],
            projected[2]
        );

        // Queue changed tile patterns for VBlank DMA.
        uploadDirtyTiles();

        angle += FIX16(1.0);

        if (angle >= FIX16(360.0))
            angle -= FIX16(360.0);

        SYS_doVBlankProcess();
    }

    return 0;
}

