#!/usr/bin/env python3
"""Proof of replay.py as far as it goes without the game (python3 test_replay.py).

Movies made of made-up input run through real emulated frames of the homebrew ROM, with the made-up game memory of
standin.py in place, so that scene, entrance, position and health have something to read. The positions in the log
are compared with ones computed here from the movie file alone. STAND-IN, NOT THE GAME: no published movie and no
Majora's Mask frame has been replayed.
"""
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile

import emu as E
import movies as M
import replay as R
import standin

ROM = os.path.join(E.LIBDIR, "ghtest.z64")
WARM, N = 60, 3000                       # the stand-in is put in place after 60 frames
fails = []


def check(name, ok, detail=""):
    print("%s  %s %s" % ("ok  " if ok else "FAIL", name, detail))
    if not ok:
        fails.append(name)


def made_up_inputs():
    rnd, out = random.Random(3), [(0, 0, 0, 0)] * WARM
    while len(out) < N + WARM:
        w = E.pad(rnd.choice((0, 0, E.Buttons.A, E.Buttons.B, E.Buttons.Z)), rnd.randint(-80, 80), rnd.randint(-80, 80))
        out += [(w, 0, 0, 0)] * rnd.randint(1, 40)
    return out[:N + WARM]


def expected_positions(samples):
    """What the ROM's rule does (x += stick_x / 10, z -= stick_y / 10, kept on the floor), in single precision."""
    f = lambda v: struct.unpack(">f", struct.pack(">f", v))[0]
    x = z = 0.0
    out = [(x, z)]
    for w, *_ in samples:
        _, sx, sy = E.unpad(w)
        x = min(max(f(x + f(sx * f(0.1))), -399.0), 399.0)
        z = min(max(f(z + f(sy * f(-0.1))), -399.0), 399.0)
        out.append((x, z))
    return out


def run(movie, change_scene_at=None):
    lines = []
    with E.Emu(ROM, controllers=M.ports(movie)) as e:
        e.run(WARM, movie.to_bytes()[:WARM * 16])
        g = standin.install(e)
        if change_scene_at:                      # let the made-up game walk into another scene
            m, take = g.m, R.Log.look

            def look(self, emu, done, final=False):
                if done == change_scene_at:
                    emu.write_u16(g.play + m.off("play.sceneId"), 0x2D)
                    emu.write_u32(m.static_addr("save"), 0x5410)
                return take(self, emu, done, final)
            R.Log.look = look
        try:
            rows, frames = R.replay_log(e, movie, lines.append, first_sample=WARM)
        finally:
            if change_scene_at:
                R.Log.look = take
        return rows, frames, e.ram_hash(), lines


def main():
    tmp = tempfile.mkdtemp(prefix="ghreplay_")
    samples = made_up_inputs()
    src = M.Movie(samples, controllers=(1, 0, 0, 0))
    m64, bk2 = os.path.join(tmp, "t.m64"), os.path.join(tmp, "t.bk2")
    with E.Emu(ROM) as e:
        name, crc, country = e.rom_name, e.rom_crc[0], e.rom_country
    M.write_m64(m64, src, rom_name=name, rom_crc32=crc, rom_country=country)
    M.write_bk2(bk2, src, game_name=name)

    want = expected_positions(samples[WARM:])
    res = {}
    for path in (m64, bk2):
        rows, frames, h, lines = res[path] = run(M.read_movie(path))
        kind = path.rsplit(".", 1)[1]
        regular = [r["frame"] for r in rows if not r["change"]]
        check(".%s: a line every 600 frames" % kind, frames == N and regular == list(range(600, N + 1, 600)), str(regular))
        off = max(abs(r["pos"][0] - want[r["frame"]][0]) + abs(r["pos"][2] - want[r["frame"]][1]) for r in rows)
        check(".%s: positions in the log are the ones the movie's stick leads to" % kind, off < 0.01, "largest difference %.4f units" % off)
        check(".%s: scene, entrance and health are the ones in memory" % kind,
              all((r["scene"], r["entrance"], r["health"], r["max"]) == (0x6F, 0xD800, 48, 48) for r in rows))
    check("both formats end in the same memory", res[m64][2] == res[bk2][2], res[m64][2][:16])
    print("\n".join("      " + x for x in res[m64][3][:3]))

    # leave one sample out at frame 1300 (and add a neutral one at the end, so both movies have the same length)
    late = M.Movie(samples[:WARM + 1300] + samples[WARM + 1301:] + [(0, 0, 0, 0)], controllers=(1, 0, 0, 0))
    rows = run(late)[0]
    pairs = list(zip(rows, res[m64][0]))
    same = [x["pos"] == y["pos"] for x, y in pairs]
    want_late = expected_positions(late.samples[WARM:])
    check("the changed movie's log is exactly what that movie leads to",
          all(abs(r["pos"][0] - want_late[r["frame"]][0]) + abs(r["pos"][2] - want_late[r["frame"]][1]) < 0.01 for r in rows))
    # (the calculation, not the log, says that the pretend room's walls bring both paths together again at the end)
    calc = [want_late[y["frame"]] == want[y["frame"]] for _, y in pairs]
    check("one missing sample at frame 1300: lines 600 and 1200 agree, 1800 differs, later ones as calculated",
          all(x["frame"] == y["frame"] for x, y in pairs) and same[:3] == [True, True, False] and same == calc, "%s / calculated %s" % (same, calc))
    rows = run(M.read_movie(m64), change_scene_at=1620)[0]
    ch = [(r["frame"], hex(r["scene"]), hex(r["entrance"])) for r in rows if r["change"]]
    check("a change of scene gets its own line at once", ch == [(1620, "0x2d", "0x5410")], str(ch))

    # the command itself
    def cli(*args):
        r = subprocess.run([sys.executable, os.path.join(R.HERE, "replay.py"), "--rom", ROM] + list(args), capture_output=True, text=True, timeout=120)
        return r.returncode, r.stdout + r.stderr
    code, text = cli("--movie", m64, "--log", os.path.join(tmp, "log.txt"))
    code2, text2 = cli("--movie", m64)
    last = [t.strip().splitlines()[-1] for t in (text, text2)]
    check("command line: runs from power-on, uses the whole movie, twice the same RAM",
          code == code2 == 0 and last[0] == last[1] and "%d of %d movie samples used" % (N + WARM, N + WARM) in text, last[0][-20:])
    raw = bytearray(open(m64, "rb").read())
    raw[0x1C:0x1E] = struct.pack("<H", 1)
    open(os.path.join(tmp, "state.m64"), "wb").write(raw)
    code, text = cli("--movie", os.path.join(tmp, "state.m64"))
    check("a movie that starts from a savestate is refused with the reason", code == 3 and "cannot be replayed from power-on" in text, text.strip().splitlines()[-1][:110])
    raw = bytearray(open(m64, "rb").read())
    raw[0xE4:0xE8] = b"\x12\x34\x56\x78"
    open(os.path.join(tmp, "other.m64"), "wb").write(raw)
    code, text = cli("--movie", os.path.join(tmp, "other.m64"), "--max-frames", "600")
    check("a movie for another ROM gets a warning", "It will not stay in sync" in text)
    code, text = cli("--movie", ROM)
    check("a file that is no movie is refused", code == 3 and "cannot read this movie" in text)
    shutil.rmtree(tmp, ignore_errors=True)
    print("REPLAY TESTS (stand-in):", "ALL PASS" if not fails else "FAILED: %s" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
