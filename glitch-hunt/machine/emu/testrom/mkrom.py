#!/usr/bin/env python3
"""Build the glitch-hunt plumbing ROM (ghtest.z64). Needs gcc-mips-linux-gnu.
Usage: mkrom.py [output.z64]   (default: $GH_EMU_LIBDIR/ghtest.z64)"""
import os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.environ.get("GH_EMU_LIBDIR", "/home/user/ext/glitch-hunt-emu"), "ghtest.z64")
P = "mips-linux-gnu-"
CFLAGS = ["-EB", "-mabi=32", "-mips2", "-mfp32", "-O2", "-G0", "-ffreestanding", "-nostdlib", "-fno-pic",
          "-mno-abicalls", "-fno-builtin", "-fno-stack-protector", "-mno-check-zero-division",
          "-fno-tree-loop-distribute-patterns", "-Wall"]


def run(*a):
    subprocess.run(a, check=True)


with tempfile.TemporaryDirectory() as t:
    for src in ("boot.S", "crt0.S", "main.c"):
        run(P + "gcc", *CFLAGS, "-c", os.path.join(HERE, src), "-o", os.path.join(t, src + ".o"))
    run(P + "ld", "-EB", "-T", os.path.join(HERE, "rom.ld"), "-o", os.path.join(t, "prog.elf"),
        os.path.join(t, "crt0.S.o"), os.path.join(t, "main.c.o"))
    run(P + "objcopy", "-O", "binary", "-j", ".text", os.path.join(t, "prog.elf"), os.path.join(t, "prog.bin"))
    run(P + "objcopy", "-O", "binary", "-j", ".boot", os.path.join(t, "boot.S.o"), os.path.join(t, "boot.bin"))
    prog = open(os.path.join(t, "prog.bin"), "rb").read()
    boot = open(os.path.join(t, "boot.bin"), "rb").read()

assert len(boot) <= 0xFC0 and len(prog) <= 0x40000
hdr = bytearray(0x40)
struct.pack_into(">IIII", hdr, 0, 0x80371240, 0x0000000F, 0x80000400, 0x00001444)
hdr[0x20:0x34] = b"GLITCHHUNT PLUMBING ".ljust(20)[:20]
hdr[0x3B:0x3F] = b"NGHE"          # N = cartridge, GH = id, E = North America (NTSC)
rom = bytearray(0x1000 + 0x40000)  # header + boot + 256 KB program area
rom[0:0x40] = hdr
rom[0x40:0x40 + len(boot)] = boot
rom[0x1000:0x1000 + len(prog)] = prog
# header checksum words: not verified by the emulator; fill with a simple sum so they are stable
c = sum(struct.unpack(">%dI" % (len(rom) // 4 - 0x400), rom[0x1000:])) & 0xFFFFFFFF
struct.pack_into(">II", rom, 0x10, c, c ^ 0xFFFFFFFF)
os.makedirs(os.path.dirname(OUT), exist_ok=True)
open(OUT, "wb").write(rom)
print("wrote %s (%d bytes, program %d bytes)" % (OUT, len(rom), len(prog)))
