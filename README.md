# RasterT

Rotating 3D primitives — a triangle, a six-faced cube, and the Newell/Utah
teapot — rendered with a **software rasterizer**, from desktop SDL3 down to the
Sega Genesis (Motorola 68000 + VDP).

The Genesis tree is a family of variants: C reference and hand-written 68000
assembly; horizontal-resolution reductions (0.5 / 0.25 / 0.125); centered
canvases (80x56, 160x112); a blocky fullscreen mode; joypad-controlled rotation;
and frameskip (2 / 4). Each rotates the model, projects it to 2D, scan-converts
the triangles into a framebuffer, and presents the result. The Genesis versions
render into VDP tiles and upload changed tiles with DMA.

## Projects

| Directory | Target | Description |
| --- | --- | --- |
| `SDL3-Triangle/` | Native | SDL3, 640×480, floating-point reference. |
| `SDL3-Pseudo-Sega-Machine/` | Native | SDL3 at Genesis resolution 320×224 (scaled 3×), Genesis-style software framebuffer. |
| `SGDK-Triangle/` | Sega Genesis | C reference using SGDK; per-pixel rasterizer writing VDP tile data. |
| `SGDK-Triangle-ASM/` | Sega Genesis | Same front-end, hot rasterizer hand-written in 68000 assembly (span-based, incremental edge stepping). |
| `SGDK-Cube-ASM/` | Sega Genesis | Rotating 6-face cube, each face a distinct color, back-face culled; reuses the assembly rasterizer. |
| `SGDK-Triangle-ASM-0-DOT-5-RES/` | Sega Genesis | Half horizontal resolution variant of the triangle asm demo (one color per 2-pixel pair, whole-byte fills). |
| `SGDK-Cube-ASM-0-DOT-5-RES/` | Sega Genesis | Half horizontal resolution variant of the cube asm demo. |
| `SGDK-Triangle-ASM-0-DOT-25-RES/` | Sega Genesis | Quarter horizontal resolution triangle (one color per 4-pixel group, word fills). |
| `SGDK-Cube-ASM-0-DOT-25-RES/` | Sega Genesis | Quarter horizontal resolution variant of the cube asm demo. |
| `SGDK-Cube-ASM-0-DOT-125-RES/` | Sega Genesis | One-eighth horizontal resolution cube (one color per 8-pixel tile row). |
| `SGDK-Cube-ASM-80x56-CANVAS/` | Sega Genesis | Full 1px cube rendered 4x smaller (whole scene ÷4) into a centered 80x56 canvas. |
| `SGDK-Cube-ASM-BLOCKY-FULLSCREEN/` | Sega Genesis | Cheapest fullscreen cube: rendered at 40x28 cell resolution with one solid 8x8 tile per cell (blocky). |
| `SGDK-Cube-ASM-80x56-CANVAS-JOYPAD/` | Sega Genesis | Canvas cube rotated by joypad: D-pad = X/Y rotation, A/B = Z roll, START = reset. |
| `SGDK-Cube-ASM-80x56-CANVAS-JOYPAD-FRAMESKIP-2/` | Sega Genesis | Joypad canvas cube that renders every 2nd vblank (frameskip 2) with doubled rotation speed. |
| `SGDK-Cube-ASM-80x56-CANVAS-JOYPAD-FRAMESKIP-4/` | Sega Genesis | Joypad canvas cube that renders every 4th vblank (frameskip 4) with 4x rotation speed. |
| `SGDK-Cube-ASM-160x112-CANVAS-JOYPAD-FRAMESKIP-4/` | Sega Genesis | Joypad + frameskip-4 cube at a 160x112 canvas (2x the 80x56 canvas). |
| `SGDK-Teapot-ASM-80x56-CANVAS/` | Sega Genesis | Canonical Newell/Utah teapot (tessellated patch mesh), depth-sorted and shaded, into the centered 80x56 canvas. |
| `SGDK-Teapot-ASM-FULLSCREEN/` | Sega Genesis | Same canonical teapot mesh rendered fullscreen at 1x (320x224), depth-sorted and shaded. |
| `SGDK-Teapot-ASM-80x56-CANVAS-ASM-ONLY/` | Sega Genesis | The 80x56 teapot renderer implemented entirely in 68000 assembly (rotation, projection, depth shading, painter sort, tile clear/DMA) - no C. |
| `SGDK-Teapot-ASM-80x56-CANVAS-ASM-ONLY-NO-SHADING/` | Sega Genesis | Asm-only 80x56 teapot with flat (unshaded) single-color faces. |

`SGDK-Triangle-ASM/tools/blastem_compare.py` verifies the assembly version
against the C reference in the BlastEm emulator.

## Requirements

- **SDL3 demos:** a C compiler and SDL3 (`pkg-config sdl3`).
- **Genesis demos:** the marsdev m68k toolchain (`GDK=/Users/zefir1990/marsdev/mars/m68k-elf`),
  a Java runtime for SGDK's resource/size tools, and optionally BlastEm for testing.
- Tested on macOS (Apple silicon).

## Build and run

### SDL3 demos

```sh
cd SDL3-Triangle          # or SDL3-Pseudo-Sega-Machine
make
make run                  # or ./triangle
```

Close the window to quit.

### Sega Genesis demos

Build inside any SGDK project directory (e.g. `SGDK-Triangle-ASM/` or one of the
`SGDK-Cube-*`/`SGDK-Teapot-*` variants). The Makefiles point `GDK` at the local
marsdev toolchain. Java is needed for the resource tools; Homebrew's
JDK is not linked, so prefix the build with its `bin`:

```sh
cd SGDK-Triangle-ASM
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

The ROM is written to `out/rom.bin` (checksum applied). Run it in any Genesis
emulator, e.g.:

```sh
blastem out/rom.bin
```

Other targets: `make clean`.

## Verify the assembly rasterizer

Build both `SGDK-Triangle` and `SGDK-Triangle-ASM`, then:

```sh
python3 SGDK-Triangle-ASM/tools/blastem_compare.py --frames 20 --render
```

The harness drives BlastEm's GDB stub, breaks once per vblank, dumps the CPU-side
`tileData` framebuffer and compares the assembly build against the C reference
frame-by-frame. It resolves breakpoint and `tileData` addresses from each
project's `out/release/symbol.txt`, so it keeps working after rebuilds. It exits
non-zero on any difference and can print an ASCII preview of the final frame.

## How it works

1. Three vertices are rotated around X/Y/Z and projected with a simple
   perspective divide (`x/z`, `y/z`).
2. The projected triangle is filled with a scanline rasterizer using edge
   functions; the screen is covered with an 8×8 Genesis tile grid.
3. Only changed tiles are marked dirty and uploaded to the VDP via DMA.
4. The previous frame's triangle is cleared before drawing the next one.

The assembly version removes the per-pixel multiplies of the C `edge()` routine:
edge values are stepped incrementally per scanline and per pixel, and interior
tile rows are written a whole longword at a time with nibble masking.

## License

MIT — see [LICENSE](LICENSE).
