# AGENTS.md

Repository of software-rasterizer demos: two native SDL3 builds (a triangle)
and one Sega Genesis (SGDK) build (a rotating cube). Current tree:

- `SDL3-Triangle/`
- `SDL3-Pseudo-Sega-Machine/`
- `SGDK-Cube/`

## Layout

- `SDL3-Triangle/` — native SDL3 demo (`Makefile` + `main.c`), 640x480
  floating-point reference; binary `triangle`.
- `SDL3-Pseudo-Sega-Machine/` — native SDL3 demo at Genesis resolution 320x224,
  scaled 3x, with a Genesis-style software framebuffer; binary `triangle`.
- `SGDK-Cube/` — Sega Genesis rotating 6-face cubes. `src/main.c` is the C
  front-end (joypad, per-cube rotation/projection, dirty-tile upload) and
  `src/raster.s` is the hand-written 68000 scanline rasterizer.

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
  cubes; there is no drawn border.
- `initializeVideo()` uses `VDP_fillTileData(0, ...)` (a VDP DMA fill) to clear
  all tiles once.
- Footer text: `VDP_drawText` writes `RasterT by zefir1990 (2026)` at (6,26)
  and the controls line at (4,27) on BG_A. `buildDemosceneFont()` builds 96
  tiles at `TILE_FONT_INDEX` from `demosceneGlyphs` (5x7 glyphs, per-row
  gradient `{1,15,15,9,9,2,6,0}`, blue shadow color 4) into
  `demosceneFontTiles` and uploads it with `VDP_loadTileData`.

## Toolchain

The Genesis toolchain is the locally built marsdev toolchain:

- GDK: `/Users/zefir1990/marsdev/mars/m68k-elf` (GCC 15.2.0)
- SGDK project Makefiles set `GDK` to that path.

SGDK resource/sizing tools need Java. Homebrew's JDK is not linked, so prefix
builds with its `bin` directory:

```sh
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

## Build

Genesis project:

```sh
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

Output ROM: `out/rom.bin`. Optionally `make clean`.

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
- Scanline span is computed, not stepped: clamp the bbox to [0..319]x[0..223],
  then for `t = x - minX` derive
  - lower bound from edges with slope > 0 and value < 0 using
    `ceil(-value / slope)` (add 1 when the remainder is non-zero),
  - upper bound from edges with slope < 0 and value >= 0 using
    `floor(value / -slope)`,
  - empty row if a slope-0 edge is negative or a negative-slope edge starts
    negative; treat `divs.w` overflow as out of range.
  Then fill `[minX+lower .. minX+upper]`; interior tile rows are written as full
  longwords with nibble masks at the ends (`L_mask_table`).

## Notes / gotchas

- `blastem` is available at `/opt/homebrew/bin/blastem`; `blastem ROM -D` starts
  the GDB stub (per-frame breakpoint at `SYS_doVBlankProcessEx`, then read the
  `tileData` symbol) for framebuffer comparisons. A `tileData` dump is 35,840
  bytes; the GDB stub caps each read at 255 bytes.
- `.gitignore` ignores `out/`, `*.elf`, `*.lst`, `symbol.txt`, and Python caches.
  Do not commit build output.
- Only commit when explicitly asked, and never push without being asked.
