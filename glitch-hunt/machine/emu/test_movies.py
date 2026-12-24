#!/usr/bin/env python3
"""Tests of movies.py (no emulator needed): python3 test_movies.py

The .m64 and .bk2 fixtures are built here byte by byte from the format definitions (literal offsets and
literal text), not with movies.py's own writer, so reader and writer are not merely tested against each
other. The movies are made up; none is a real recording.
"""
import io
import os
import random
import struct
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import movies as M  # noqa: E402

fails = []


def check(name, cond, detail=""):
    print("%s  %s %s" % ("ok  " if cond else "FAIL", name, detail))
    if not cond:
        fails.append(name)


def raises(fn, *a):
    try:
        fn(*a)
        return False
    except M.MovieError:
        return True


def m64_fixture(body, samples, vis=123456, start=2, cflags=0x0101, ncont=1, ext=0):
    """1024-byte version-3 header, every field at its literal offset, junk in the bytes nobody documents."""
    h = bytearray(0x400)
    h[0x00:0x04] = bytes([0x4D, 0x36, 0x34, 0x1A])
    h[0x04:0x08] = bytes([3, 0, 0, 0])
    h[0x08:0x0C] = bytes([0x34, 0x12, 0x5A, 0x5A])              # uid 0x5A5A1234
    h[0x0C:0x10] = vis.to_bytes(4, "little")                    # length in vertical interrupts
    h[0x10:0x14] = (98765).to_bytes(4, "little")                # rerecords
    h[0x14], h[0x15], h[0x16], h[0x17] = 60, ncont, ext, 0
    h[0x18:0x1C] = samples.to_bytes(4, "little")
    h[0x1C:0x1E] = start.to_bytes(2, "little")
    h[0x20:0x24] = cflags.to_bytes(4, "little")
    if ext:
        h[0x24:0x28] = b"MUPN"
        h[0x2C:0x30] = (2).to_bytes(4, "little")                # rerecords, high word
        h[0x30:0x38] = struct.pack("<d", 1.0)
        h[0x38:0x40] = struct.pack("<d", 1.5)
    else:
        h[0x2C:0x30] = b"\x77\x77\x77\x77"                      # junk: means nothing in an old file
    h[0xC4:0xC4 + 20] = b"MADE UP TEST GAME   "
    h[0xE4:0xE8] = bytes([0x44, 0x33, 0x22, 0x11])
    h[0xE8:0xEA] = bytes([0x45, 0x00])
    h[0xEA:0xEE] = b"\x01\x02\x03\x04"                          # junk in the reserved area
    h[0x122:0x127] = b"video"; h[0x162:0x167] = b"sound"; h[0x1A2:0x1A7] = b"input"; h[0x1E2:0x1E5] = b"rsp"
    author = "Test Author \u00e9\u4e00".encode()
    h[0x222:0x222 + len(author)] = author
    h[0x300:0x300 + 9] = b"a comment"
    return bytes(h) + body


def test_m64():
    # five samples, single controller: byte 0 = A B Z S dU dD dL dR, byte 1 = - - L R cU cD cL cR, X, Y
    body = bytes([0, 0, 0, 0,  0x80, 0, 0, 0,  0x30, 0x22, 0x50, 0xB0,  0, 0, 0x80, 0x7F,  0x01, 0x18, 0xFF, 0x01])
    raw = m64_fixture(body, 5)
    m = M.read_m64(raw)
    a = m.meta
    check(".m64 frame count (vertical interrupts) and sample count", a["vi_count"] == 123456 and len(m) == 5
          and a["declared_samples"] == 5 and not a["truncated"])
    check(".m64 start type", a["start_type"] == 2 and a["start_type_name"] == "power-on" and m.why_not_from_power_on is None)
    check(".m64 controller flags", a["controller_flags"] == 0x0101 and m.controllers == (1, 0, 0, 0)
          and a["rumblepak"] == [1, 0, 0, 0] and a["mempak"] == [0, 0, 0, 0] and M.ports(m) == (3, 0, 0, 0))
    check(".m64 other header fields", (a["uid"], a["rerecords"], a["fps"], a["rom_crc32"], a["rom_country"]) ==
          (0x5A5A1234, 98765, 60, 0x11223344, 0x45) and a["rom_name"].strip() == "MADE UP TEST GAME"
          and (a["video_plugin"], a["sound_plugin"], a["input_plugin"], a["rsp_plugin"]) == ("video", "sound", "input", "rsp")
          and a["author"] == "Test Author \u00e9\u4e00" and a["description"] == "a comment")
    B = M.BTN
    want = [M.word(), M.word(B["A"]), M.word(B["Z"] | B["START"] | B["L"] | B["CL"], 80, -80), M.word(0, -128, 127),
            M.word(B["DR"] | B["R"] | B["CU"], -1, 1)]
    check(".m64 samples: buttons and stick", [s[0] for s in m.samples] == want and m.per_poll)
    check(".m64 read -> write is byte-identical, undocumented bytes included", M.write_m64(None, m) == raw)
    changed = M.write_m64(None, m, author="Someone", rerecords=7, vi_count=99, start_type=4, controller_flags=0x11)
    b = M.read_m64(changed).meta
    check(".m64 single fields can be changed, the rest stays", (b["author"], b["rerecords"], b["vi_count"], b["start_type"],
          b["controller_flags"], b["uid"], b["description"]) == ("Someone", 7, 99, 4, 0x11, 0x5A5A1234, "a comment")
          and changed[0xEA:0xEE] == b"\x01\x02\x03\x04")

    m = M.read_m64(m64_fixture(body, 5, start=1))
    check(".m64 that starts from a savestate is flagged", m.why_not_from_power_on is not None, m.why_not_from_power_on)
    m = M.read_m64(m64_fixture(body, 5, start=4))
    check(".m64 that keeps the save file (start type 4) is accepted", m.why_not_from_power_on is None and m.meta["start_type"] == 4)
    m = M.read_m64(m64_fixture(body[:8] + bytes([0x00, 0xC0, 0, 0]) + body[12:], 5))
    check(".m64 reset word is a console reset", m.events == [(2, "HardReset")])
    m = M.read_m64(m64_fixture(body, 9))
    check(".m64 shorter than its header claims", m.meta["truncated"] and len(m) == 5)
    m = M.read_m64(m64_fixture(body + b"\0" * 8, 5))
    check(".m64 with extra bytes at the end", len(m) == 5 and m.meta["extra_bytes_after_samples"] == 8)
    raw = m64_fixture(body, 5, ext=4)
    m = M.read_m64(raw)
    check(".m64 extended header (current Mupen64-rr)", m.meta["rerecords"] == (2 << 32) + 98765
          and m.meta["cpu_count_factor"] == 1.0 and m.meta["rcp_lag_factor"] == 1.5 and M.write_m64(None, m) == raw)
    two = body[:16]
    m1, m2 = M.read_m64(m64_fixture(two, 4, cflags=0x3, ncont=2)), M.read_m64(m64_fixture(two, 2, cflags=0x3, ncont=2))
    check(".m64 two controllers, both ways of counting samples", len(m1) == len(m2) == 2 and m1.samples == m2.samples
          and m1.samples[1][:2] == [want[2], want[3]] and M.write_m64(None, m1) == m64_fixture(two, 4, cflags=0x3, ncont=2)
          and M.write_m64(None, m2) == m64_fixture(two, 2, cflags=0x3, ncont=2))
    check(".m64 damaged files are refused", raises(M.read_m64, b"M64\x1b" + raw[4:]) and raises(M.read_m64, raw[:0x200])
          and raises(M.read_m64, raw[:0x10]) and raises(M.read_m64, raw[:4] + b"\x09\0\0\0" + raw[8:]))

    r = random.Random(5)
    ok = True
    for pads in ((1, 0, 0, 0), (1, 1, 0, 0), (1, 0, 1, 0), (1, 1, 1, 1)):
        rows = [[M.word(r.getrandbits(14), r.randint(-128, 127), r.randint(-128, 127)) if p else 0 for p in pads] for _ in range(5000)]
        back = M.read_m64(M.write_m64(None, M.Movie(rows, per_poll=True, controllers=pads), vi_count=6000))
        ok = ok and back.samples == rows and back.controllers == pads and back.meta["vi_count"] == 6000 \
            and back.meta["start_type"] == 2 and back.meta["controller_flags"] == sum(p << i for i, p in enumerate(pads))
    check(".m64 random round trips, 1 to 4 controllers, 5000 samples each", ok)


KEY = ("LogKey:#Reset|Power|#P1 X Axis|P1 Y Axis|P1 A Up|P1 A Down|P1 A Left|P1 A Right|P1 DPad U|P1 DPad D|P1 DPad L|"
       "P1 DPad R|P1 Start|P1 Z|P1 B|P1 A|P1 C Up|P1 C Down|P1 C Right|P1 C Left|P1 L|P1 R|")
LOG = "\r\n".join(["[Input]", KEY,
                   "|..|    0,    0,..................|",
                   "|..|  -37,  127,........SZ.A...l.r|",
                   "|..| -128, -128,....UDLRSZBAudrllr|",
                   "|r.|    5,   -5,..................|",
                   "|.P|    0,    0,..........B.......|",
                   "[/Input]"]) + "\r\n"
HEADER = [("MovieVersion", "BizHawk v2.0.0"), ("Author", "Test Author"), ("emuVersion", "Version 2.9.1"),
          ("OriginalEmuVersion", "Version 2.3.1"), ("Platform", "N64"), ("GameName", "Made up test game (U)"),
          ("SHA1", "00112233445566778899AABBCCDDEEFF00112233"), ("Core", "Mupen64Plus"), ("rerecordCount", "4321")]
SYNC = ('{"o":{"$type":"BizHawk.Emulation.Cores.Nintendo.N64.N64SyncSettings, BizHawk.Emulation.Cores","Core":1,'
        '"Controllers":[{"PakType":3,"IsConnected":true},{"PakType":1,"IsConnected":false}]}}')


def bk2_fixture(log=LOG, header=HEADER, extra=()):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("BizState 1.0", "3")
        z.writestr("BizVersion.txt", "Version 2.9.1\r\n")
        z.writestr("Header.txt", "".join("%s %s\r\n" % kv for kv in header) + "\r\n")
        z.writestr("Comments.txt", "\r\n")
        z.writestr("Subtitles.txt", "\r\n")
        z.writestr("SyncSettings.json", SYNC + "\r\n")
        z.writestr("Input Log.txt", log)
        for name, data in extra:
            z.writestr(name, data)
    buf.seek(0)
    return buf


def test_bk2():
    B = M.BTN
    m = M.read_bk2(bk2_fixture())
    everything = sum(B.values())
    check(".bk2 samples: buttons and stick", [s[0] for s in m.samples] ==
          [0, M.word(B["START"] | B["Z"] | B["A"] | B["CL"] | B["R"], -37, 127), M.word(everything, -128, -128),
           M.word(0, 5, -5), M.word(B["B"])], " ".join("%08X" % s[0] for s in m.samples))
    check(".bk2 frame count, per-frame meaning, controllers", len(m) == 5 and not m.per_poll and m.controllers == (1, 0, 0, 0))
    check(".bk2 console buttons", m.events == [(3, "SoftReset"), (4, "HardReset")])
    check(".bk2 header", list(m.meta["header"].items()) == HEADER and m.meta["rerecords"] == 4321
          and m.meta["emulator"] == "Version 2.3.1" and m.meta["rom_hash"].startswith("0011"))
    check(".bk2 rumble pak from the sync settings", M.ports(m) == (3, 0, 0, 0))
    out = io.BytesIO(M.write_bk2(None, m))
    back = M.read_bk2(out)
    with zipfile.ZipFile(out) as z:
        same_log = z.read("Input Log.txt").decode() == LOG
        same_sync = z.read("SyncSettings.json").decode().strip() == SYNC
    check(".bk2 read -> write keeps the input log text, header and sync settings identical", same_log and same_sync
          and back.samples == m.samples and back.events == m.events and back.meta["header"] == m.meta["header"])
    check(".bk2 that starts from a savestate is flagged",
          M.read_bk2(bk2_fixture(header=HEADER + [("StartsFromSavestate", "True")])).why_not_from_power_on is not None
          and M.read_bk2(bk2_fixture(extra=[("Core.bin.zst", b"x")])).why_not_from_power_on is not None
          and M.read_bk2(bk2_fixture(header=HEADER + [("StartsFromSaveRam", "True")])).why_not_from_power_on is not None
          and m.why_not_from_power_on is None)
    # other column orders, an empty group, unix line ends, a byte-order mark
    s, pres, ev = M.parse_bk2_input_log("\ufeff[Input]\nLogKey:##P2 A|P2 X Axis|P2 Y Axis|P2 B|\n||A   12,  -13,B|\n[/Input]\n")
    check(".bk2 follows the LogKey, whatever the order", s == [[0, M.word(B["A"] | B["B"], 12, -13), 0, 0]] and pres == [0, 1, 0, 0])
    s, _, _ = M.parse_bk2_input_log(KEY + "\n|..|   10,   10,U.LR..............|\n|..|   10,   10,UD.R..............|\n")
    check(".bk2 digital stick columns: full deflection, left and up win", [M.unword(x[0]) for x in s] == [(0, -128, 127), (0, 127, 127)])
    check(".bk2 damaged logs are refused", raises(M.parse_bk2_input_log, KEY + "\n|..|    0,    0,...|\n")
          and raises(M.parse_bk2_input_log, KEY + "\n|..|    0,    0,...................|\n")
          and raises(M.parse_bk2_input_log, "|..|    0,    0,..................|\n") and raises(M.parse_bk2_input_log, "[Input]\n"))
    r = random.Random(6)
    rows = [[M.word(r.getrandbits(14), r.randint(-128, 127), r.randint(-128, 127)) for _ in range(4)] for _ in range(5000)]
    back = M.read_bk2(io.BytesIO(M.write_bk2(None, M.Movie(rows, controllers=(1, 1, 1, 1), events=[(7, "SoftReset")]))))
    check(".bk2 random round trip, 4 controllers, 5000 frames", back.samples == rows and back.controllers == (1, 1, 1, 1)
          and back.events == [(7, "SoftReset")])


def test_files():
    with tempfile.TemporaryDirectory(prefix="ghmovie_") as tmp:
        a, b, c = (os.path.join(tmp, n) for n in ("a.m64", "b.bk2", "c.txt"))
        open(a, "wb").write(m64_fixture(b"\0" * 20, 5)); open(b, "wb").write(bk2_fixture().getvalue()); open(c, "wb").write(b"hello")
        check("file type is recognised by content", M.read_movie(a).per_poll and not M.read_movie(b).per_poll and raises(M.read_movie, c))
        out = subprocess.run([sys.executable, os.path.join(HERE, "movies.py"), "info", a], capture_output=True, text=True)
        check("movies.py info", out.returncode == 0 and "vi_count" in out.stdout and "power-on" in out.stdout)


if __name__ == "__main__":
    test_m64()
    test_bk2()
    test_files()
    print("MOVIE TESTS:", "ALL PASS" if not fails else "FAILED: %s" % fails)
    sys.exit(1 if fails else 0)
