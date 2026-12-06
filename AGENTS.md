# AGENTS.md

Repository of software-rasterizer demos: two native SDL3 builds (a triangle)
and two Sega Genesis (SGDK) builds (rotating cubes and an F-15-style jet).
Current tree:

- `SDL3-Triangle/`
- `SDL3-Pseudo-Sega-Machine/`
- `SGDK-Cube/`
- `SGDK-Plane/`

## Layout

- `SDL3-Triangle/` — native SDL3 demo (`Makefile` + `main.c`), 640x480
  floating-point reference; binary `triangle`.
- `SDL3-Pseudo-Sega-Machine/` — native SDL3 demo at Genesis resolution 320x224,
  scaled 3x, with a Genesis-style software framebuffer; binary `triangle`.
- `SGDK-Cube/` — Sega Genesis rotating 6-face cubes. `src/main.c` is the C
  front-end (joypad, per-cube rotation/projection, dirty-tile upload) and
  `src/raster.s` is the hand-written 68000 scanline rasterizer.
- `SGDK-Plane/` — Sega Genesis low-poly F-15-style jets. `src/main.c` is the C
  front-end (joypad, mesh transform/projection, F-15-style double-buffered tile
  rendering) and `src/raster.s` is the hand-written 68000 scanline rasterizer.

## SGDK-Cube facts

- Video: 320x224, 40x28 tile grid, `TILE_BASE = TILE_USER_INDEX`. One palette
  entry per face color; `tileData` is a per-position tile framebuffer in RAM
  (`u32[TILE_W*TILE_H*8]`), `dirty[]` marks tiles to upload.
- Geometry: cube vertices `±FIX16(1.0)`; `project()` uses
  `cameraDistance = FIX16(4.0)`, `focalLength = FIX16(55.0)`, centered at
  (160,112). Faces are back-face culled before rasterizing.
- Multiple cubes: `cubes[MAX_CUBES]` (8) with `cubeCount`, starting with one at
  the origin. A/B are edge-detected (`pressed = joy & ~previousJoy`, press not
  hold). `addCube()` picks a random on-screen target inside the 160x112 region
  (80,56)..(239,167) plus a random, bounded camera depth
  (`CUBE_NEAR_DEPTH..CUBE_FAR_DEPTH`, 3.5..6.0), converts it to a view-space
  position, and appends it with a random orientation; `removeCube()` pops the
  most recently added. `sceneDirty` forces a redraw on add/remove. Cubes are
  drawn back-to-front (sorted by camera-space depth) with per-cube back-face
  culling.
- Per-cube rotation: each `CubeInstance` stores its own `angleX/Y/Z`. The D-pad
  delta is applied to every cube (`wrapAngle`), so they keep independent
  orientations; START resets all angles to 0.
- Timing: frameskip 4 (render every 4th vblank; skip branch still calls
  `SYS_doVBlankProcess`), rotation `speed = FIX16(8.0)` per rendered frame.
- Optimizations in `main.c`:
  - idle skip when there is no rotation/add/remove (`sceneDirty` false and the
    D-pad/START were not pressed);
  - identity rotation stages skipped exactly;
  - previous bounds stored (`lastBounds`) rather than recomputed;
  - previous frame erased by zeroing its bbox tiles (`clearBoundsTiles`), not by
    re-rasterizing faces;
  - dirty-tile DMA bounded to the previous/current bbox (`uploadDirtyTiles`).
- The 160x112 region (80,56)..(239,167) is only a placement bound for added
  cubes; there is no drawn border, cubes are rasterized across the full screen.
- `initializeVideo()` uses `VDP_fillTileData(0, ...)` (a VDP DMA fill) to clear
  all 1,120 tiles once.
- Footer text: `VDP_drawText` writes `RasterT by zefir1990 (2026)` at (6,26)
  and the controls line at (4,27) on BG_A. `buildDemosceneFont()` builds 96
  tiles at `TILE_FONT_INDEX` from `demosceneGlyphs` (5x7 glyphs, per-row
  gradient `{1,15,15,9,9,2,6,0}`, blue shadow color 4) into
  `demosceneFontTiles` and uploads it with `VDP_loadTileData`.

## SGDK-Plane facts

- Video: 320x224, 40x28 tile grid. The drawing area is a 320x136 canvas at
  (0,40)..(319,175) = 40x17 = 680 tiles (`CANVAS_TILE_W/H`). Rendering is
  F-15-style double buffered with two separate VRAM tile sets
  (`TILE_SET_A = TILE_USER_INDEX`, `TILE_SET_B = TILE_SET_A + 680`) plus one
  blank tile (`TILE_BLANK`): 1,361 tiles total, inside the 1,424-tile user
  space. A full 320x224 buffer would need 1,120 tiles per set and two sets do
  not fit in the Genesis's 2,048 tiles of VRAM, which is why the viewport is
  capped (F-15 itself used ~512 tiles per buffer).
- `tileData` is a single canvas-sized RAM staging buffer
  (`u32[CANVAS_TILE_COUNT*8]`, 21,760 bytes). Updates are partial per hidden
  buffer: `setBounds[2]`/`hasSetBounds[2]` remember what each VRAM set contains,
  the old bbox is cleared in RAM, then the union of the old and new bbox is
  marked in `dirty[]` and only those tile runs are uploaded to the hidden set
  with a CPU transfer (`VDP_loadTileData(..., CPU)`) during active display, so
  no vblank DMA budget is used for tiles. `canvasMaps[2]` holds the two fixed
  canvas tilemaps; `showCanvas()` queues a 1,360-byte map DMA and the flip is
  completed in `SYS_doVBlankProcess()`.
- Geometry: `project()` uses `cameraDistance = FIX16(4.0)`,
  `focalLength = FIX16(55.0)`, centered at (160,112). The rasterizer receives
  canvas-local coordinates (projection minus (0,40)), clamped to 319x135; the
  tile layout is 40 tiles wide, so one tile row is 1,280 bytes.
- Meshes: `Mesh` is a vertex array plus flat-shaded triangles
  (`MeshFace { a, b, c, color, layer }`). Triangles are drawn without
  back-face culling (so single-sided wings are visible from both sides), sorted
  back-to-front by average view-space Z; `layer` is the first sort key so the
  canopy (layer 1) always draws over the fuselage.
- The model is a low-poly F-15-style jet: `planeVertices[46]` /
  `planeFaces[46]` — fuselage rings, nose cone, canopy, swept wings, horizontal
  stabilizers, twin canted vertical tails, orange exhaust faces. It is scaled by
  `OBJECT_SCALE = FIX16(1.6)` into `planeScaledVertices` at startup. Colours:
  fuselage grey 8, underside/wings 12, canopy 14, nozzles 9.
- Objects: `objects[MAX_OBJECTS]` (4) with `objectCount`, starting with one
  plane at the origin in a 3/4 pose (`REST_ANGLE_X = -22`, `REST_ANGLE_Y = 38`,
  `REST_ANGLE_Z = 0`). A/B are edge-detected (press not hold): A appends a plane
  at a random on-screen target at least 48 px inside the canvas, with a random
  depth in `OBJECT_NEAR_DEPTH..OBJECT_FAR_DEPTH` (4.5..6.0) and a random
  orientation; B pops the most recent. `previousJoy` is seeded from a first
  `JOY_readJoypad()` before the loop so the first frame cannot fake an A press.
  Objects are drawn back-to-front by camera-space depth.
- Per-object rotation: each `ObjectInstance` stores its own `angleX/Y/Z`. The
  D-pad delta is applied to every object (`wrapAngle`); START resets every
  object to the rest pose.
- Timing: frameskip 2 (renders every 2nd vblank; skipped frames only call
  `SYS_doVBlankProcess`, as do idle frames), rotation `speed = FIX16(4.0)` per
  rendered frame, i.e. 120 deg/s.
- Performance: at frameskip 1 a rendered frame costs one vblank at 60 Hz even
  with 4 planes (measured by encoding vblanks/render in the backdrop colour), so
  the double-buffered pipeline has headroom; frameskip 2 halves the render
  cadence.
- `initializeVideo()` clears both tile sets and the blank tile with one
  `VDP_fillTileData(0, ...)`. Footer text and demoscene font are the same as
  SGDK-Cube (rows 26/27, outside the canvas rows 5..21).

## Toolchain

The Genesis projects use the marsdev m68k toolchain. Two local installs exist:

- macOS: `/Users/zefir1990/marsdev/mars/m68k-elf` (GCC 15.2.0, current SGDK).
- Windows: `C:/marsdev/mars/m68k-elf` (prebuilt marsdev shell with GCC 10.3.0
  and SGDK 2.12; see `C:/marsdev/README.md`). Builds run in MSYS2
  (`C:/msys64`) and `C:/marsdev/mars/mars.sh` exports `MARSDEV`, `GDK`, PATH
  and the JDK.

Both `SGDK-Cube/Makefile` and `SGDK-Plane/Makefile` default `GDK` to the macOS
path. On Windows, set `GDK` from the environment (`source
/c/marsdev/mars/mars.sh`) or pass `GDK=C:/marsdev/mars/m68k-elf` on the make
command line.

SGDK's resource/sizing tools need Java. On macOS Homebrew's JDK is not linked,
so prefix builds with its `bin` directory; on Windows `mars.sh` adds
`C:/Users/Ilia/.jdks/jdk-21.0.13.1+2/bin`.

## Build

Genesis projects (same commands for `SGDK-Cube` and `SGDK-Plane`):

macOS:

```sh
cd SGDK-Plane
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

Windows (MSYS2):

```sh
C:\msys64\usr\bin\bash.exe -l
source /c/marsdev/mars/mars.sh
cd /c/Users/Ilia/Sources/RasterT/SGDK-Plane
make
```

Output ROM: `out/rom.bin`. Optionally `make clean`. A prebuilt `rom.bin` is
tracked in each project directory; it may have been built with either
toolchain, so it can differ byte-wise from a fresh local build.

`src/rom_header.c` is copied from the GDK by the SGDK makefile; it is tracked in
git, so rebuilds may mark it modified (that is expected).

Native SDL3 demos: run `make` in their directory; the binary is `triangle`.

## Assembly conventions for `src/raster.s`

- Assembled through GCC with `-Wa,--register-prefix-optional,--bitwise-or`.
  Use `%` register prefixes; avoid `|` line comments.
- C symbols in this m68k-elf toolchain have no leading underscore.
- `asm_rasterize(const s32 *params)` receives one pointer at `4(%sp)`.
  `params` = `{ ax, ay, bx, by, cx, cy, color, tileData }` (8 longs).
  Preserve callee-saved `d2-d7/a2-a6`; `d0-d1/a0-a1` are scratch.
- The function reserves a 128-byte frame and keeps its base in `%a4` so the
  `bsr`-called per-edge helper can address frame slots (`bsr` shifts `%sp`).
- 68000 immediate shifts are limited to 1..8; use `swap` for a 16-bit shift.
- `muls.w`/`mulu.w` are 16x16 and `divs.w` is 32/16; ensure operands fit signed
  16-bit (true for on-screen coordinates and edge slopes).
- Both rasterizers compute each scanline's span arithmetically instead of
  stepping edges per pixel: for `t = x - minX`,
  - lower bound from edges with slope > 0 and value < 0 using
    `ceil(-value / slope)` (add 1 when the remainder is non-zero),
  - upper bound from edges with slope < 0 and value >= 0 using
    `floor(value / -slope)`,
  - empty row if a slope-0 edge is negative or a negative-slope edge starts
    negative; treat `divs.w` overflow as out of range.
  Then fill `[minX+lower .. minX+upper]`; interior tile rows are written as full
  longwords with nibble masks at the ends (`L_mask_table`).
- Project-specific constants:
  - `SGDK-Cube`: screen coordinates, bbox clamped to [0..319]x[0..223], 40-tile
    row stride (1,280 bytes).
  - `SGDK-Plane`: canvas-local coordinates (offset (0,-40)), bbox clamped to
    [0..319]x[0..135], same 40-tile row stride (1,280 bytes).

## Notes / gotchas

- BlastEm is at `/opt/homebrew/bin/blastem` (macOS) and
  `C:/blastem/blastem.exe` (Windows). `blastem ROM -D` starts the GDB stub
  (per-frame breakpoint at `SYS_doVBlankProcessEx`, then read the `tileData`
  symbol) for framebuffer comparisons. A `tileData` dump is 35,840 bytes for
  SGDK-Cube (40x28 tiles) and 21,760 bytes for SGDK-Plane (40x17 tiles); the
  GDB stub caps each read at 255 bytes.
- On Windows, screenshot/automation of BlastEm must be DPI-aware; a plain
  `PrintWindow` on the 125%-scaled window clips the bottom of the frame.
- `.gitignore` ignores `out/`, `*.elf`, `*.lst`, `symbol.txt`, and Python caches.
  Do not commit build output.
- Only commit when explicitly asked, and never push without being asked.
