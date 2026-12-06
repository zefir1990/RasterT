# RasterT

Rotating 3D primitives — a triangle, a six-faced cube, and a low-poly
F-15-style jet — rendered with a **software rasterizer**, from desktop SDL3
down to the Sega Genesis (Motorola 68000 + VDP).

Each version rotates the model, projects it to 2D, scan-converts the triangles
into a framebuffer, and presents the result. The Genesis versions rasterize
into 8x8 tiles: SGDK-Cube uploads only the changed tiles to VRAM with DMA, and
SGDK-Plane keeps two tile sets in VRAM, updates the hidden one, and flips the
tilemap at vblank (the technique F-15 Strike Eagle II used).

![SGDK-Cube running on Sega Genesis](Screenshot.webp)

![SGDK-Plane running on Sega Genesis](Screenshot-Plane.png)

The Genesis builds run on real hardware — tested on a Sega Genesis with an
Overdrive flash cart — not only in emulators.

## Projects

| Directory | Target | Description |
| --- | --- | --- |
| `SDL3-Triangle/` | Native | SDL3, 640x480, floating-point reference. |
| `SDL3-Pseudo-Sega-Machine/` | Native | SDL3 at Genesis resolution 320x224 (scaled 3x), Genesis-style software framebuffer. |
| `SGDK-Cube/` | Sega Genesis | Joypad-controlled rotating 6-face cubes (distinct face colors, back-face culled) on a 320x224 tile framebuffer, dirty-tile DMA upload. Frameskip 4. C front-end plus a hand-written 68000 rasterizer. |
| `SGDK-Plane/` | Sega Genesis | Low-poly F-15-style jets in a 320x136 double-buffered viewport: flat-shaded mesh triangles, painter-sorted, partial per-buffer tile uploads and a vblank tilemap flip. Frameskip 2. C front-end plus a hand-written 68000 rasterizer. |

### SGDK-Cube details

- 320x224 full-screen tile framebuffer; one palette entry per face color.
- Joypad: the D-pad delta rotates every cube while each keeps its own angles; A
  adds a cube at a random position within the 160x112 placement area, with a
  random bounded depth (near..far) and a random orientation; B removes the most
  recently added cube; START resets all angles.
  Up to 8 cubes are kept and drawn back-to-front by depth.
- Renders every 4th vblank (frameskip 4); rotation speed is scaled to keep the
  same angular velocity.
- The previous frame's footprint is erased by zeroing its bbox tiles in RAM (no
  re-rasterizing to erase); renders are skipped when nothing changed (no
  rotation, add, or remove); identity rotation stages are skipped.
- Dirty tiles are marked and uploaded via a single DMA queue; the initial
  full-screen tile clear uses a VDP DMA fill.
- Footer text `RasterT by zefir1990 (2026)` plus a controls line (rows 26/27)
  is rendered with a custom demoscene font: 5x7 glyphs with a per-row copper
  gradient and a blue drop shadow, uploaded over the default font tiles.

### SGDK-Plane details

- 320x136 viewport at (0,40) inside the 320x224 screen. Two 680-tile VRAM sets
  (`1,361` tiles total) are double buffered: the CPU renders into a RAM staging
  buffer, clears the target set's previous bbox, uploads only the changed tile
  runs during active display, and a 1,360-byte tilemap DMA flips the canvas at
  vblank. A full 320x224 buffer would need 2x1,120 tiles, which does not fit in
  the Genesis's 2,048 tiles of VRAM.
- Low-poly F-15-style jet: 46 vertices / 46 flat-shaded triangles (tapered
  fuselage rings, nose cone, raised canopy, swept wings, horizontal stabilizers,
  twin canted vertical tails, orange exhaust faces). No texture mapping; faces
  are painter-sorted by depth and the canopy is drawn last.
- Joypad: D-pad rotates the planes, START resets them to a 3/4 rest pose, A adds
  a plane (up to 4) at a random position/depth/orientation, B removes the last.
- Renders every 2nd vblank (frameskip 2) with rotation scaled to keep 120 deg/s.
  The pipeline was measured at 60 Hz with frameskip 1 and four planes.
- Footer text and demoscene font are shared with SGDK-Cube.

## Requirements

- **SDL3 demos:** a C compiler and SDL3 (`pkg-config sdl3`).
- **Genesis builds:** the marsdev m68k toolchain, a Java runtime for SGDK's
  resource/size tools, and optionally BlastEm for testing.
  - macOS: `/Users/zefir1990/marsdev/mars/m68k-elf` (GCC 15.2.0).
  - Windows: `C:/marsdev/mars/m68k-elf` (prebuilt marsdev with GCC 10.3.0 and
    SGDK 2.12), driven from MSYS2 (`C:/msys64`); see `C:/marsdev/README.md`.
- Tested on macOS (Apple silicon) and Windows for building, and the Genesis ROM
  on real hardware (Sega Genesis with an Overdrive flash cart) as well as
  emulators.

## Build and run

### SDL3 demos

```sh
cd SDL3-Triangle          # or SDL3-Pseudo-Sega-Machine
make
make run                  # or ./triangle
```

Close the window to quit.

### Sega Genesis (macOS)

The Makefiles point `GDK` at the local marsdev toolchain. Java is needed for the
resource tools; Homebrew's JDK is not linked, so prefix the build with its `bin`:

```sh
cd SGDK-Cube              # or SGDK-Plane
PATH="/opt/homebrew/opt/openjdk/bin:$PATH" make -j8
```

### Sega Genesis (Windows, MSYS2)

The Makefiles default to the macOS `GDK`, so set the Windows toolchain first:

```sh
C:\msys64\usr\bin\bash.exe -l
source /c/marsdev/mars/mars.sh
cd /c/Users/Ilia/Sources/RasterT/SGDK-Plane
make
```

The ROM is written to `out/rom.bin` (checksum applied); a prebuilt copy is
included in each project directory (`SGDK-Cube/rom.bin`, `SGDK-Plane/rom.bin`).
Run it in any Genesis emulator, or on real hardware through a flash cart such as
an Overdrive, e.g.:

```sh
blastem out/rom.bin     # or: blastem rom.bin (prebuilt)
```

Other targets: `make clean`.

## How it works

1. The model's vertices are rotated around X/Y/Z and projected with a simple
   perspective divide (`x/z`, `y/z`).
2. Each projected triangle is filled with a scanline rasterizer using edge
   functions; the screen is covered by an 8x8 Genesis tile grid.
3. The two Genesis builds update VRAM differently:
   - SGDK-Cube marks changed tiles dirty and uploads them to the VDP via a DMA
     queue.
   - SGDK-Plane uploads the changed tiles of a hidden VRAM tile set during
     active display and flips a fixed tilemap to it at vblank, so the visible
     frame is never modified mid-frame.

The hand-written `src/raster.s` solves each scanline's intersections from the
edge functions (one integer division per edge) and writes interior tile rows a
whole longword at a time with nibble masking, so the inner cost is per-tile-row
rather than per-pixel.

## License

MIT — see [LICENSE](LICENSE).
