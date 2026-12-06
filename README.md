# RasterT

Rotating 3D primitives — a triangle and a six-faced cube — rendered with a
**software rasterizer**, from desktop SDL3 down to the Sega Genesis
(Motorola 68000 + VDP).

Each version rotates the model, projects it to 2D, scan-converts the triangles
into a framebuffer, and presents the result. The Genesis version rasterizes into
a CPU-side tile framebuffer, then uploads only the changed 8x8 tiles to VRAM with
DMA.

![SGDK-Cube running on Sega Genesis](Screenshot.webp)

The Genesis build runs on real hardware — tested on a Sega Genesis with an
Overdrive flash cart — not only in emulators.

## Projects

| Directory | Target | Description |
| --- | --- | --- |
| `SDL3-Triangle/` | Native | SDL3, 640x480, floating-point reference. |
| `SDL3-Pseudo-Sega-Machine/` | Native | SDL3 at Genesis resolution 320x224 (scaled 3x), Genesis-style software framebuffer. |
| `SGDK-Cube/` | Sega Genesis | Joypad-controlled rotating 6-face cubes (distinct face colors, back-face culled), rendered fullscreen at 160x112 points with 2 pixels per point; each cube has its own orientation. Frameskip 4. C front-end plus a hand-written 68000 rasterizer. |

### SGDK-Cube details

- Fullscreen 320x224 render at a 160x112 logical resolution, with 2 pixels
  rendered per point; one palette entry per face color.
- Joypad: the D-pad delta rotates every cube while each keeps its own angles; A
  adds a cube at a random position within the camera's view, with a random
  bounded depth (near..far) and a random orientation; B removes the most
  recently added cube; START resets all angles.
  Up to 8 cubes are kept and drawn back-to-front by depth.
- Renders every 4th vblank (frameskip 4); rotation speed is scaled to keep the
  same angular velocity.
- The previous frame's footprint is erased by zeroing its bbox tiles in RAM (no
  re-rasterizing to erase); renders are skipped when nothing changed (no
  rotation, add, or remove); identity rotation stages are skipped.
- `src/raster.s` computes each scanline's span endpoints arithmetically from the
  edge functions (one `divs.w` bound per edge) and fills whole tile rows with
  nibble masks, instead of testing edges per pixel.
- Dirty tiles are marked and uploaded via a single DMA queue; the initial
  full-screen tile clear uses a VDP DMA fill.
- Footer text `RasterT by zefir1990 (2026)` plus a controls line (rows 26/27)
  is rendered with a custom demoscene font: 5x7 glyphs with a per-row copper
  gradient and a blue drop shadow, uploaded over the default font tiles.

## Requirements

- **SDL3 demos:** a C compiler and SDL3 (`pkg-config sdl3`).
- **SGDK-Cube:** the marsdev m68k toolchain
  (`GDK=/Users/zefir1990/marsdev/mars/m68k-elf`), a Java runtime for SGDK's
  resource/size tools, and optionally BlastEm for testing.
- Tested on macOS (Apple silicon) for building, and the Genesis ROM on real
  hardware (Sega Genesis with an Overdrive flash cart) as well as emulators.

## Build and run

### SDL3 demos

```sh
cd SDL3-Triangle          # or SDL3-Pseudo-Sega-Machine
make
make run                  # or ./triangle
```

Close the window to quit.

### Sega Genesis (`SGDK-Cube`)

The Makefile points `GDK` at the local marsdev toolchain. Java is needed for the
resource tools; Homebrew's JDK is not linked, so prefix the build with its `bin`:

```sh
cd SGDK-Cube
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

The ROM is written to `out/rom.bin` (checksum applied); a prebuilt copy is
included at `SGDK-Cube/rom.bin`. Run it in any Genesis emulator, or on real
hardware through a flash cart such as an Overdrive, e.g.:

```sh
blastem out/rom.bin     # or: blastem rom.bin (prebuilt)
```

Other targets: `make clean`.

## How it works

1. The model's vertices are rotated around X/Y/Z and projected with a simple
   perspective divide (`x/z`, `y/z`).
2. Each projected triangle is filled with a scanline rasterizer using edge
   functions; the screen is covered by an 8x8 Genesis tile grid.
3. Only changed tiles are marked dirty and uploaded to the VDP via DMA.

The hand-written `src/raster.s` solves each scanline's intersections from the
edge functions (one integer division per edge) and writes interior tile rows a
whole longword at a time with nibble masking, so the inner cost is per-tile-row
rather than per-pixel.

## License

MIT — see [LICENSE](LICENSE).
