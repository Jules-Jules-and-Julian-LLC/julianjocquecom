#!/usr/bin/env python3
"""A pretend Majora's Mask inside the real emulator, for testing the tools around it. NOT GAME DATA.

    import standin; standin.install(emu)      # emu: an Emu running ghtest.z64

Copies ../search/fakegame.py's made-up memory image (structures at the addresses of ramap.json: a save file, a
PlayState, a Player, two heaps, a one-room scene) into the RAM of the project's homebrew ROM and switches on the
ROM's per-frame rules: the pad arrives where the game keeps it, frame counters tick, the stick moves the player,
and pressing B in one corner writes an item from nowhere (a planted "glitch"). So the self-check, the replay log
and a lead test can be run through real emulated frames before there is a ROM.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SEARCH = os.path.join(os.path.dirname(HERE), "search")
if SEARCH not in sys.path:
    sys.path.insert(1, SEARCH)
from fakegame import FLOOR, FakeGame     # noqa: E402

RULES, RULES_MAGIC = 0x80202000, 0x47485255
# RAM the homebrew program itself uses: vectors and code, results, buffers, work area, stacks
OWN = ((0x80000000, 0x80041000), (0x80200000, 0x80218000), (0x80300000, 0x80310000), (0x803D8000, 0x80400000))


def _f(x):
    return struct.unpack(">I", struct.pack(">f", x))[0]


def install(emu):
    g = FakeGame()
    m = g.m
    for page, data in sorted(g.ram.pages.items()):
        a = 0x80000000 + page * g.ram.PAGE
        if any(data):
            assert not any(lo < a + len(data) and a < hi for lo, hi in OWN), "image overlaps the test ROM at %#x" % a
            emu.write(a, data)

    def play(k):
        return g.play + m.off("play." + k)

    def player(k):
        return g.player + m.off("player." + k)

    pos, prev = player("actor.world.pos"), player("actor.prevPos")
    lo, hi = _f(FLOOR[0] + 1.0), _f(FLOOR[1] - 1.0)
    items = m.static_addr("save") + m.off("save.save.saveInfo.inventory.items")
    rules = [(1, play("state.input[0].cur.button")), (2, play("state.frames"), 1), (2, play("gameplayFrames"), 1)]
    rules += [(3, prev + 4 * i, pos + 4 * i) for i in range(3)]
    rules += [(4, pos, 0, _f(0.1), lo, hi), (4, pos + 8, 1, _f(-0.1), lo, hi),
              (5, 0x4000, pos, _f(300.0), pos + 8, _f(300.0), items + 5, 5), (0,)]
    words = [RULES_MAGIC]
    for r in rules:
        words += list(r) + [0] * (8 - len(r))
    emu.write(RULES, struct.pack(">%dI" % len(words), *words))
    return g


if __name__ == "__main__":
    import emu as E
    from emu_adapter import MupenAdapter
    from selfcheck import format_report, selfcheck
    with E.Emu(os.path.join(E.LIBDIR, "ghtest.z64")) as e:
        e.run(60)
        install(e)
        e.run(3)
        print("STAND-IN, NOT THE GAME:")
        rows = selfcheck(MupenAdapter(e))
        print(format_report(rows))
        sys.exit(0 if all(r["ok"] for r in rows) else 1)
