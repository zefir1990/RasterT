# AGENTS.md

Repository of software-rasterizer demos: two native SDL3 builds plus a family of
Sega Genesis (SGDK) C and hand-written 68000-assembly variants for a triangle,
a cube, and the Newell/Utah teapot (resolution, canvas, joypad, frameskip).

## Layout

- `SDL3-Triangle/`, `SDL3-Pseudo-Sega-Machine/` — native SDL3 demos (`Makefile` + `main.c`), output binary `triangle`.
- `SGDK-Triangle/` — C reference SGDK project.
- `SGDK-Triangle-ASM/` — SGDK project whose hot rasterizer is hand-written 68000 asm (`src/raster.s`), with a C front-end (`src/main.c`) for SGDK calls and math.
- `SGDK-Cube-ASM/` — rotating 6-face cube (distinct face colors, back-face culled) reusing the same `src/raster.s`; C front-end only for geometry/projection.
- `SGDK-Triangle-ASM-0-DOT-5-RES/` — half horizontal-resolution triangle; samples every 2nd column and fills whole bytes (both nibbles equal).
- `SGDK-Cube-ASM-0-DOT-5-RES/` — half horizontal-resolution cube; same rasterizer variant.
- `SGDK-Triangle-ASM-0-DOT-25-RES/` — quarter horizontal-resolution triangle; samples every 4th column and fills words (4 pixels per color).
- `SGDK-Cube-ASM-0-DOT-25-RES/` — quarter horizontal-resolution cube; same rasterizer variant.
- `SGDK-Cube-ASM-0-DOT-125-RES/` — one-eighth horizontal-resolution cube; samples one tile-aligned column per 8 pixels and fills one longword per tile row.
- `SGDK-Cube-ASM-80x56-CANVAS/` — full 1px cube with the whole scene scaled 1/4 about the screen center into an 80x56 centered canvas (`project()` uses focal length/4).
- `SGDK-Cube-ASM-BLOCKY-FULLSCREEN/` — fullscreen cube at 40x28 cell resolution; the rasterizer treats coords as cells and writes one solid 8x8 tile (8 longwords) per inside cell. Fastest scaling approach (blocky).
- `SGDK-Cube-ASM-80x56-CANVAS-JOYPAD/` — canvas cube with joypad-controlled rotation (`JOY_init` + `JOY_readJoypad(JOY_1)`): D-pad adjusts X/Y angles, A/B adjust Z, START resets; angles kept in `angleX/Y/Z` and wrapped 0..360.
- `SGDK-Cube-ASM-80x56-CANVAS-JOYPAD-FRAMESKIP-2/` — same joypad cube but renders only every 2nd vblank (`frameSkip` counter, skip branch still calls `SYS_doVBlankProcess`), with rotation speed doubled to keep the same angular velocity.
- `SGDK-Cube-ASM-80x56-CANVAS-JOYPAD-FRAMESKIP-4/` — renders only every 4th vblank (`if (frameSkip & 3) skip`), rotation speed ×4 (`FIX16(8.0)`).
- `SGDK-Cube-ASM-160x112-CANVAS-JOYPAD-FRAMESKIP-4/` — same joypad + frameskip-4 cube but 2x larger (focal `FIX16(55.0)` vs `27.5`) for a 160x112 canvas. Rendering is optimized: the previous frame is erased by zeroing its bbox tiles (`clearBoundsTiles`) instead of re-rasterizing faces, renders are skipped when `angleX/Y/Z` are unchanged, and dirty-tile DMA is bounded to the previous/current bbox (`uploadDirtyTiles`). `src/raster.s` computes each scanline's span endpoints arithmetically from the edge functions (one `divs.w` bound per edge) instead of stepping/tests per pixel; per-axis sin/cos are cached and identity rotation stages are skipped; the previous bounds are stored rather than recomputed. Output is byte-identical to the unoptimized version (verified across 260 emulated frames of single- and multi-axis rotation).
- `SGDK-Teapot-ASM-80x56-CANVAS/` — canonical Newell/Utah teapot mesh (`src/teapot_mesh.h`, tessellated from the three.js TeapotGeometry patch data, with proper pole caps and welded seams) into the 80x56 center canvas; painter depth buckets + normal shading.
- `SGDK-Teapot-ASM-FULLSCREEN/` — same canonical teapot mesh rendered fullscreen at 1x (320x224). `fix16` is 16-bit (10 int / 6 frac bits), so mesh coordinates use `×64` scaling; keep per-product values under ~511 to avoid fix16 overflow.
- `SGDK-Teapot-ASM-80x56-CANVAS-ASM-ONLY/` — the whole 80x56 teapot front-end in 68000 asm: `src/main.s` (trig LUT, fixed-point mul/div, rotation/projection, depth shading, painter buckets, tile clear, dirty DMA), `src/raster.s`, `src/data.s` (mesh, sin LUT, palette, tilemap). No application C files. Watch: 68000 indexed addressing is unscaled (multiply index for word tables); convert fix16 to int (`>>6`) before adding screen center.
- `SGDK-Teapot-ASM-80x56-CANVAS-ASM-ONLY-NO-SHADING/` — same asm-only renderer with shading removed (flat single-color faces); `compute_buckets` still computes the depth bucket for painter ordering but writes a constant shade.
- `SGDK-Triangle-ASM/tools/blastem_compare.py` — BlastEm-based frame-by-frame verifier.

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

Genesis projects (run inside any `SGDK-*` project directory):

```sh
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

Output ROM: `out/rom.bin`. Optionally `make clean`.

`src/rom_header.c` is copied from the GDK by the SGDK makefile; it is currently
tracked in git, so rebuilds may mark it modified (that is expected).

Native SDL3 demos: run `make` in their directory; the binary is `triangle`.

## Verify (BlastEm)

`blastem` is installed at `/opt/homebrew/bin/blastem`. Build both Genesis ROMs,
then compare the ASM build against the C reference:

```sh
python3 SGDK-Triangle-ASM/tools/blastem_compare.py --frames 20 --render
```

The harness drives BlastEm's GDB stub (`blastem ROM -D`), breaks at each
`SYS_doVBlankProcessEx` call, dumps `tileData` (35,840 bytes) and compares it
byte-for-byte frame-by-frame. It resolves `SYS_doVBlankProcessEx*` and `tileData`
from each project's `out/release/symbol.txt`, so breakpoint addresses stay
correct after rebuilds. Exit code is non-zero on any difference.

Any change to `src/raster.s` must keep output byte-identical to `SGDK-Triangle`
(or any intentional difference must be explained). Do not weaken the comparison.

## Assembly conventions for `src/raster.s`

- Assembled through GCC with `-Wa,--register-prefix-optional,--bitwise-or`.
  Use `%` register prefixes; avoid `|` line comments.
- C symbols in this m68k-elf toolchain have no leading underscore.
- `asm_rasterize(const s32 *params)` receives one pointer at `4(%sp)`. Preserve
  callee-saved `d2-d7/a2-a6`; `d0-d1/a0-a1` are scratch.
- 68000 immediate shifts are limited to 1..8; use `swap` for a 16-bit shift.
- `muls.w`/`mulu.w` are 16x16; ensure operands fit signed 16-bit (true for this
  demo's on-screen coordinates).
- The scanline edge values are stepped incrementally; avoid reintroducing
  per-pixel or per-scanline multiplies.

## Notes / gotchas

- BlastEm's GDB stub caps each memory read at 255 bytes; the harness chunks
  reads accordingly.
- `.gitignore` ignores `out/`, `*.elf`, `*.lst`, `symbol.txt`, and Python caches.
  Do not commit build output.
- Only commit when explicitly asked, and never push without being asked.
