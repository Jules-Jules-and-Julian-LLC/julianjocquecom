#!/usr/bin/env python3
"""Functional tests of the emulator wrapper on the project's own plumbing ROM (ghtest.z64).

    python3 test_plumbing.py

Covers: controller word reaches the game bit-exactly (every button, both stick axes, 4 ports);
RAM read/write of every width; savestate to memory / file / stock .st; .m64 and .bk2 round trips
and replay equivalence; crash (TLB miss) and hang (pad no longer read) detection; the reset button, the
power switch and resets inside movies; controller paks; fleet job semantics including recovery from a crashed job. PLUMBING ONLY: no commercial game is involved.
"""
import os
import struct
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import emu as E          # noqa: E402
import movies as M       # noqa: E402
import test_determinism as T   # noqa: E402

ROM = os.path.join(E.LIBDIR, "ghtest.z64")
OUT = 0x80200000
fails = []


def check(name, cond, detail=""):
    print("%s  %s %s" % ("ok  " if cond else "FAIL", name, detail))
    if not cond:
        fails.append(name)


def game_word(w):
    """What the game reads from the joybus for our controller word w: buttons<<16 | x<<8 | y."""
    b, x, y = E.unpad(w)
    hi = ((b & 0x80) << 8) | ((b & 0x40) << 8) | ((b & 0x20) << 8) | ((b & 0x10) << 8) | \
         ((b & 0x08) << 8) | ((b & 0x04) << 8) | ((b & 0x02) << 8) | ((b & 0x01) << 8)
    lo = ((b >> 8) & 0x3F)       # CR CL CD CU R L
    return ((hi | lo) << 16 | ((x & 0xFF) << 8) | (y & 0xFF)) & 0xFFFFFFFF


def main():
    if not os.path.isfile(ROM):
        print("ghtest.z64 missing: run build.sh (needs gcc-mips-linux-gnu)")
        return 2
    tmp = tempfile.mkdtemp(prefix="ghplumb_")
    e = E.Emu(ROM, controllers=(1, 1, 1, 1), msg_level=1)
    e.run(10)
    base = e.save_state()

    # ---- every button and stick extreme arrives in the game, on every port
    ok = True
    for name, mask in E.Buttons.NAMES.items():
        for port in range(4):
            row = [0, 0, 0, 0]
            row[port] = E.pad(mask, 0, 0)
            e.run(2, [row, row])
            got = e.read_u32(OUT + (4 if port == 0 else 0x10 + 4 * port))
            ok = ok and got == game_word(row[port])
    check("14 buttons x 4 ports reach the game", ok)
    ok = True
    for x, y in ((127, 0), (-128, 0), (0, 127), (0, -128), (-1, 1), (80, -80)):
        e.run(2, [E.pad(0, x, y)] * 2)
        ok = ok and e.read_u32(OUT + 4) == game_word(E.pad(0, x, y))
    check("stick values reach the game", ok)
    # N64 bit positions: A=0x8000 B=0x4000 Z=0x2000 START=0x1000, L=0x0020 R=0x0010 in the pad's 16-bit word
    e.run(2, [E.pad(E.Buttons.A | E.Buttons.Z | E.Buttons.L)] * 2)
    check("N64-side bit positions (A|Z|L = 0xA020)", (e.read_u32(OUT + 4) >> 16) == 0xA020, hex(e.read_u32(OUT + 4)))

    # ---- stick integration: 60 frames of x=64 moves the game's float position by 60*64/16 = 240
    e.load_state(base)
    px0 = e.read_f32(OUT + 0x30)
    e.run(60, [E.pad(0, 64, 0)] * 60)
    check("float read (stick integration)", abs(e.read_f32(OUT + 0x30) - px0 - 240.0) < 1e-3, str(e.read_f32(OUT + 0x30) - px0))

    # ---- RAM access widths and byte order
    a = 0x80280000
    e.write(a, bytes(range(1, 17)))
    check("read u8/u16/u32 big-endian", e.read_u8(a) == 1 and e.read_u16(a) == 0x0102 and e.read_u32(a) == 0x01020304
          and e.read_u32(a + 1) == 0x02030405 and e.read(a + 3, 6) == bytes([4, 5, 6, 7, 8, 9]))
    e.write_u8(a + 1, 0xAA); e.write_u16(a + 2, 0xBBCC); e.write_u32(a + 4, 0xDEADBEEF); e.write_f32(a + 8, -1.5)
    check("write u8/u16/u32/f32", e.read(a, 8) == bytes([1, 0xAA, 0xBB, 0xCC, 0xDE, 0xAD, 0xBE, 0xEF]) and e.read_f32(a + 8) == -1.5
          and e.read_s16(a + 2) == struct.unpack(">h", b"\xbb\xcc")[0])
    check("KSEG1 alias and physical offset", e.read_u32(0xA0280004) == 0xDEADBEEF and e.read_u32(0x00280004) == 0xDEADBEEF)
    try:
        e.read_u32(0x80800000)
        check("out-of-range read is refused", False)
    except E.EmuError:
        check("out-of-range read is refused", True)
    # a poke changes what the game computes next: flip one byte of its work buffer
    e.load_state(base)
    e.run(5)
    clean = e.read(0x80300000, 0x10000)
    e.load_state(base)
    e.write_u8(0x80300123, e.read_u8(0x80300123) ^ 0x5A)
    e.run(5)
    dirty = e.read(0x80300000, 0x10000)
    diff = [i for i in range(0x10000) if clean[i] != dirty[i]]
    check("a poked byte persists through emulation", diff == [0x123], str(diff[:4]))

    # ---- graphics tasks complete (RDP-done interrupt) with the null video plugin
    e.load_state(base)
    f0, sp0, dp0 = e.read_u32(OUT), e.read_u32(OUT + 0x38), e.read_u32(OUT + 0x3C)
    e.run(50)
    check("graphics task: SP done and DP done arrive every frame",
          e.read_u32(OUT) - f0 == 50 and e.read_u32(OUT + 0x38) - sp0 == 50 and e.read_u32(OUT + 0x3C) - dp0 == 50,
          "display lists seen by the video plugin: %s" % e.health()["display_lists"])

    # ---- audio tasks in the Majora's Mask command set; plugin-side state survives a savestate
    e.load_state(base)
    a0 = e.read_u32(OUT + 0x40)
    e.run(40)
    check("audio tasks complete every frame (high-level RSP, MM command set)", e.read_u32(OUT + 0x40) - a0 == 40
          and any(e.read(0x80217000, 64)))
    while e.read_u32(OUT) % 2:
        e.run(1)                       # stop right after a "load codebook" task
    mid = e.save_state()
    e.run(1)
    pcm_ref, ram_ref = e.read(0x80217000, 64), e.ram_hash()
    e.run(51)                          # other codebooks pass through the plugin
    e.load_state(mid)
    e.run(1)
    check("savestate carries the RSP plugin's audio state", e.read(0x80217000, 64) == pcm_ref and e.ram_hash() == ram_ref)
    e.run(51)
    e.load_state(mid, _skip_rsp=True)
    e.run(1)
    check("... and a stock savestate (core only) would NOT (so the check above means something)",
          e.read(0x80217000, 64) != pcm_ref)

    # ---- savestates: memory, file, stock .st
    e.load_state(base)
    inp = T.make_inputs(400, 77)
    e.run(400, inp)
    h_ref = e.ram_hash()
    p = os.path.join(tmp, "a.ghs")
    e.load_state(base)
    e.save_state_file(p)
    e.run(123)
    e.load_state_file(p)
    e.run(400, inp)
    check("state file round trip", e.ram_hash() == h_ref, "%d bytes on disk" % os.path.getsize(p))
    st_path = os.path.join(tmp, "stock.st")
    e.load_state(base)
    e.export_stock_savestate(st_path)
    e.run(55)
    e.import_stock_savestate(st_path)
    lo, hi = E.STATE_HEADER, E.STATE_HEADER + e._core_state_size
    check("stock mupen64plus .st export/import restores the core part exactly", bytes(e.save_state()[lo:hi]) == bytes(base[lo:hi]),
          "(the stock format has no room for RSP-plugin audio state or save media)")
    try:
        bad = bytearray(base)
        bad[32] ^= 0xFF          # controller mask
        e.load_state(bad)
        check("state with other controller setup is refused", False)
    except E.EmuError:
        check("state with other controller setup is refused", True)

    # ---- movies
    samples = [list(struct.unpack_from("=4I", inp, 16 * k)) for k in range(400)]
    mv = M.Movie(samples, per_poll=True, controllers=(1, 1, 1, 1))
    m64 = os.path.join(tmp, "t.m64")
    M.write_m64(m64, mv, rom_name=e.rom_name, rom_crc32=e.rom_crc[0], author="plumbing test")
    back = M.read_m64(m64)
    check(".m64 round trip", back.samples == samples and back.per_poll and back.meta["rom_name"] == e.rom_name
          and list(back.controllers) == [1, 1, 1, 1] and back.meta["start_type"] == M.M64_START_POWER_ON,
          "%d samples, header rom name %r" % (len(back), back.meta["rom_name"]))
    one = M.Movie([[s[0], 0, 0, 0] for s in samples[:50]], per_poll=True, controllers=(1, 0, 0, 0))
    raw1 = M.write_m64(None, one)
    check(".m64 single controller layout (0x400 header + 4 bytes per sample)", len(raw1) == 0x400 + 200
          and M.read_m64(raw1).samples == one.samples)
    bk2 = os.path.join(tmp, "t.bk2")
    M.write_bk2(bk2, M.Movie(samples, per_poll=False, controllers=(1, 1, 1, 1)), game_name=e.rom_name)
    back2 = M.read_bk2(bk2)
    check(".bk2 round trip", back2.samples == samples and not back2.per_poll, "%d frames" % len(back2))
    # a log line the way BizHawk writes it (two controllers, with the digital-stick columns)
    key = ("LogKey:#Reset|Power|#P1 X Axis|P1 Y Axis|P1 A Up|P1 A Down|P1 A Left|P1 A Right|P1 DPad U|P1 DPad D|"
           "P1 DPad L|P1 DPad R|P1 Start|P1 Z|P1 B|P1 A|P1 C Up|P1 C Down|P1 C Right|P1 C Left|P1 L|P1 R|")
    text = "[Input]\n" + key + "\n|..|    0,    0,..................|\n|..|  -37,  127,........SZ.A...l.r|\n|r.|    5,   -5,U.................|\n[/Input]\n"
    s3, pres, ev = M.parse_bk2_input_log(text)
    want = E.pad(E.Buttons.START | E.Buttons.Z | E.Buttons.A | E.Buttons.CL | E.Buttons.R, -37, 127)
    check("BizHawk-style log line parses", s3[0][0] == 0 and s3[1][0] == want and pres == [1, 0, 0, 0]
          and ev == [(2, "Reset")] and E.unpad(s3[2][0]) == (0, 5, 127), "%08X" % s3[1][0])
    # replay equivalence: the game polls exactly once per frame, so both semantics must agree here
    e.load_state(base)
    M.replay(e, back2, chunk=97)
    h_bk2 = e.ram_hash()
    e.load_state(base)
    M.replay(e, back, chunk=97)
    h_m64 = e.ram_hash()
    check("replay of .bk2 (per frame) reproduces the direct run", h_bk2 == h_ref)
    check("replay of .m64 (per poll) reproduces the direct run", h_m64 == h_ref,
          "consumed %d samples" % back.meta.get("samples_consumed", -1))

    # ---- crash and hang detection
    e.load_state(base)
    e.run(20, [0] * 10 + [E.pad(E.Buttons.L | E.Buttons.R | E.Buttons.Z)] * 10)
    h = e.health()
    check("null-pointer read is detected as a crash", h["crashed"] and "TLBL" in h["fatal_exceptions"]
          and h["fatal_exceptions"]["TLBL"][2] == 0x10 and e.read_u32(OUT + 0x20) == 0xDEAD0002,
          "pc=%08X bad=%08X" % (h["fatal_exceptions"].get("TLBL", (0, 0, 0))[1], h["fatal_exceptions"].get("TLBL", (0, 0, 0))[2]))
    e.load_state(base)
    check("load_state clears the crash", not e.health()["crashed"])
    e.run(100, [0] * 10 + [E.pad(E.Buttons.L | E.Buttons.R | E.Buttons.START)] * 90)
    h = e.health()
    check("spin without reading the pad is detected as a hang", h["input_stalled"] and not h["crashed"],
          "frames since poll %d" % h["frames_since_poll"])
    e.load_state(base)
    e.run(100)
    h = e.health()
    check("healthy run is reported healthy", not h["crashed"] and not h["input_stalled"] and h["emulator_alive"])
    e.close()

    with E.Emu(ROM) as e:                                 # the emulator above took two crashes in this process
        e.run(100)
        check("a new emulator does not inherit the crash of the one before", not e.health()["crashed"] and not e.health()["exceptions"])

    # ---- the console's reset button and power switch
    free = 0x80180000                                     # RAM the test ROM never touches
    seen = {}
    for kind in ("SoftReset", "HardReset"):
        with E.Emu(ROM) as e:
            e.run(100)
            e.write_u32(free, 0xCAFEBABE)
            e.reset(hard=kind == "HardReset")
            e.run(80)
            seen[kind] = (e.read_u32(free), e.read_u32(OUT), e.health()["crashed"], e.ram_hash())
    check("reset button: program starts again, RAM survives",
          seen["SoftReset"][0] == 0xCAFEBABE and seen["SoftReset"][1] < 80 and not seen["SoftReset"][2])
    check("power switch: program starts again, RAM is cleared",
          seen["HardReset"][0] == 0 and seen["HardReset"][1] < 80 and not seen["HardReset"][2])
    presses = T.make_inputs(260, 77)
    for kind in ("SoftReset", "HardReset"):               # a movie that contains a reset = the same done by hand
        with E.Emu(ROM) as e:
            e.run(120, presses[:120 * 16])
            e.reset(hard=kind == "HardReset")
            e.run(140, presses[120 * 16:])
            by_hand = e.ram_hash()
        mv = M.Movie([struct.unpack_from("=4I", presses, i * 16) for i in range(260)], controllers=(1, 0, 0, 0),
                     events=[(120, kind)])
        with E.Emu(ROM) as e:
            n = M.replay(e, mv)
            check("a %s inside a movie is replayed" % kind, n == 260 and e.ram_hash() == by_hand)

    # ---- memory pak and rumble pak in the ports
    words = []
    for pak in (E.PAD_PLAIN, E.PAD_MEMORY_PAK, E.PAD_RUMBLE_PAK):
        with E.Emu(ROM, controllers=(pak, 0, 0, 0)) as e:
            e.run(5, [E.pad(E.Buttons.A, 33, -44)])
            words.append(e.read_u32(OUT + 4))
            st = e.save_state()
            e.load_state(st)
    check("pads with each kind of pak are read the same", words == [game_word(E.pad(E.Buttons.A, 33, -44))] * 3)
    with E.Emu(ROM) as e:
        try:
            e.load_state(st)
            check("a state made with another pak is refused", False)
        except E.EmuError:
            check("a state made with another pak is refused", True)

    # ---- fleet
    import fleet as F
    with F.Fleet(ROM, workers=2, controllers=(1, 1, 1, 1)) as f:
        f.put_state("base", base)
        crash_inp = struct.pack("=4I", E.pad(E.Buttons.L | E.Buttons.R | E.Buttons.Z), 0, 0, 0) * 30
        jobs = [dict(state="base", inputs=inp, frames=400, ranges=[(OUT, 0x40)], ram_hash=True),
                dict(state="base", inputs=crash_inp, frames=30, ranges=[(OUT + 0x20, 12)]),
                dict(state="base", inputs=inp, frames=400, ranges=[(OUT, 0x40)], ram_hash=True, checkpoints=[100, 200]),
                dict(state="base", inputs=inp[:200 * 16], frames=200, save_as="mid"),
                dict(state="nonexistent", frames=5)]
        r = f.map(jobs)
        check("fleet job equals the direct run", r[0]["ok"] and r[0]["ram_hash"] == h_ref and r[2]["ram_hash"] == h_ref)
        check("fleet reports the crashed job", r[1]["ok"] and r[1]["crashed"] and r[1]["ranges"][0][:4] == b"\xde\xad\x00\x02")
        check("fleet checkpoints", len(r[2].get("checkpoints", [])) == 2 and r[2]["ranges"][0] == r[0]["ranges"][0])
        check("fleet bad job fails cleanly", not r[4]["ok"] and "error" in r[4])
        r2 = f.map([dict(state="mid", inputs=inp[200 * 16:], frames=200, ram_hash=True)])
        check("fleet chained job from a saved end state", r2[0]["ok"] and r2[0]["ram_hash"] == h_ref)
        r3 = f.map([dict(state="base", inputs=inp, frames=400, ram_hash=True) for _ in range(4)])
        check("fleet still healthy after crash and bad jobs", all(x["ok"] and x["ram_hash"] == h_ref for x in r3))
    import shutil
    shutil.rmtree(tmp, ignore_errors=True)
    print("PLUMBING TESTS:", "ALL PASS" if not fails else "FAILED: %s" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
