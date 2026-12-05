#!/usr/bin/env python3
import argparse
import hashlib
import os
import select
import shutil
import subprocess
import sys
import time
from pathlib import Path

TILE_COUNT = 40 * 28
TILE_BYTES = TILE_COUNT * 32


class RSP:
    def __init__(self, blastem, rom):
        self.process = subprocess.Popen(
            [blastem, str(rom), "-D"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
        )
        self.buffer = b""
        self.drain()

    def drain(self, quiet=0.4):
        deadline = time.time() + quiet
        while time.time() < deadline:
            ready, _, _ = select.select([self.process.stdout], [], [], 0.1)
            if ready:
                chunk = self.process.stdout.read1(65536)
                if chunk:
                    self.buffer += chunk
                    deadline = time.time() + quiet

    def read_available(self, timeout):
        ready, _, _ = select.select([self.process.stdout], [], [], timeout)
        if not ready:
            return False
        chunk = self.process.stdout.read1(65536)
        if not chunk:
            return False
        self.buffer += chunk
        return True

    def send(self, payload):
        checksum = sum(payload.encode()) & 0xFF
        packet = "$%s#%02x" % (payload, checksum)
        self.process.stdin.write(packet.encode())
        self.process.stdin.flush()

    def next_packet(self, deadline):
        while time.time() < deadline:
            if self.buffer[:1] in (b"+", b"-"):
                self.buffer = self.buffer[1:]
                continue
            if self.buffer[:1] == b"$":
                separator = self.buffer.find(b"#")
                if separator >= 0 and len(self.buffer) >= separator + 3:
                    body = self.buffer[1:separator].decode(errors="replace")
                    self.buffer = self.buffer[separator + 3:]
                    self.process.stdin.write(b"+")
                    self.process.stdin.flush()
                    return body
            if not self.read_available(2.0):
                break
        return None

    def cmd(self, payload, timeout=10.0):
        self.send(payload)
        return self.next_packet(time.time() + timeout)

    def read_memory(self, address, size, chunk=255):
        data = bytearray()
        while size > 0:
            request = min(chunk, size)
            reply = self.cmd("m%x,%x" % (address, request), 5.0)
            if reply is None or reply.startswith("E") or len(reply) == 0 or len(reply) % 2:
                raise RuntimeError("memory read failed (%r) at %x" % (reply, address))
            received = bytes.fromhex(reply)
            data += received
            address += len(received)
            size -= len(received)
        return bytes(data)

    def close(self):
        try:
            self.process.kill()
            self.process.wait(timeout=5)
        except Exception:
            pass


def find_symbol(symbol_file, predicate):
    for line in symbol_file.read_text().splitlines():
        parts = line.split()
        if len(parts) >= 3:
            try:
                address = int(parts[0], 16)
            except ValueError:
                continue
            if predicate(parts[2]):
                return address
    return None


def resolve_breakpoint(symbol_file):
    for predicate in (
        lambda name: name.startswith("SYS_doVBlankProcessEx"),
        lambda name: name == "SYS_doVBlankProcess",
    ):
        address = find_symbol(symbol_file, predicate)
        if address is not None:
            return address
    raise SystemExit("breakpoint symbol not found in %s" % symbol_file)


def resolve_project(project_dir):
    release = Path(project_dir) / "out" / "release"
    rom = release / "rom.bin"
    symbols = release / "symbol.txt"
    if not rom.exists() or not symbols.exists():
        raise SystemExit("build artifacts missing in %s (run make first)" % release)
    tile = find_symbol(symbols, lambda name: name == "tileData")
    if tile is None:
        raise SystemExit("tileData symbol not found in %s" % symbols)
    return rom, resolve_breakpoint(symbols), tile


def capture(blastem, rom, breakpoint, tile, frames, timeout):
    rsp = RSP(blastem, rom)
    try:
        rsp.cmd("qSupported")
        if rsp.cmd("?") is None:
            raise RuntimeError("emulator did not report initial stop")
        if rsp.cmd("Z0,%x,2" % breakpoint) != "OK":
            raise RuntimeError("failed to set breakpoint at %x" % breakpoint)
        snapshots = []
        for _ in range(frames):
            stop = rsp.cmd("c", timeout)
            if stop is None or stop[:1] not in ("S", "T"):
                raise RuntimeError("unexpected stop reply %r" % (stop,))
            snapshots.append(rsp.read_memory(tile, TILE_BYTES))
        return snapshots
    finally:
        rsp.close()


def decode(frame):
    image = [[0] * 320 for _ in range(224)]
    for tile in range(TILE_COUNT):
        ty, tx = divmod(tile, 40)
        for py in range(8):
            for column in range(4):
                value = frame[tile * 32 + py * 4 + column]
                image[ty * 8 + py][tx * 8 + column * 2] = value >> 4
                image[ty * 8 + py][tx * 8 + column * 2 + 1] = value & 0x0F
    return image


def render_ascii(image, step=8):
    lines = []
    for y in range(0, 224, step * 2):
        line = ""
        for x in range(80, 240, step):
            filled = sum(
                1
                for yy in range(y, min(y + step * 2, 224))
                for xx in range(x, min(x + step, 320))
                if image[yy][xx]
            )
            line += "#" if filled > step else ("." if filled == 0 else "+")
        lines.append(line)
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Compare two SGDK Genesis ROMs frame-by-frame under BlastEm.")
    parser.add_argument("--reference", default=None, help="reference project directory")
    parser.add_argument("--candidate", default=None, help="candidate project directory")
    parser.add_argument("--frames", type=int, default=20, help="number of frames to compare")
    parser.add_argument("--blastem", default=os.environ.get("BLASTEM", "blastem"), help="BlastEm executable")
    parser.add_argument("--timeout", type=float, default=30.0, help="per-frame continue timeout in seconds")
    parser.add_argument("--render", action="store_true", help="print ASCII of the last candidate frame")
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[2]
    reference_dir = Path(args.reference) if args.reference else repo_root / "SGDK-Triangle"
    candidate_dir = Path(args.candidate) if args.candidate else repo_root / "SGDK-Triangle-ASM"

    blastem = shutil.which(args.blastem) if os.sep not in args.blastem else args.blastem
    if not blastem or not Path(blastem).exists():
        raise SystemExit("BlastEm executable not found: %s" % args.blastem)

    reference_rom, reference_bp, reference_tile = resolve_project(reference_dir)
    candidate_rom, candidate_bp, candidate_tile = resolve_project(candidate_dir)

    print("reference:", reference_rom, "bp=%x tile=%x" % (reference_bp, reference_tile))
    print("candidate:", candidate_rom, "bp=%x tile=%x" % (candidate_bp, candidate_tile))

    reference_frames = capture(blastem, reference_rom, reference_bp, reference_tile, args.frames, args.timeout)
    candidate_frames = capture(blastem, candidate_rom, candidate_bp, candidate_tile, args.frames, args.timeout)

    differences = 0
    for index in range(args.frames):
        reference_hash = hashlib.sha1(reference_frames[index]).hexdigest()[:10]
        candidate_hash = hashlib.sha1(candidate_frames[index]).hexdigest()[:10]
        matched = reference_frames[index] == candidate_frames[index]
        if not matched:
            differences += 1
        print("frame %2d %s ref=%s cand=%s" % (index, "MATCH" if matched else "DIFF ", reference_hash, candidate_hash))

    if args.render and candidate_frames:
        print(render_ascii(decode(candidate_frames[-1])))

    print("frames compared %d  differences %d" % (args.frames, differences))
    return 0 if differences == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
