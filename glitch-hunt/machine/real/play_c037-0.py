#!/usr/bin/env python3
"""c037-0 in the real game: opening the Bombers' Notebook uses up memory until Link leaves the area. How much, and is it ever enough to matter?

    MM_ROM=/path/to/your/game.z64 python3 play_c037-0.py [--areas]     (--areas also measures the free memory at every entrance, about a minute)

Written to memory: items and the place. Opening the notebook is buttons. The memory blocks are only read."""
import importlib.util
import os
import sys

from more import INFO

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)
L = SC.Game(); pc = L.play_ptr + L.map.off("play.pauseCtx.state") - 0x1EC


def free():
    """(all free bytes, largest free piece) of the memory actors live in, by walking the game's own list of blocks."""
    n = next(L.player - o for o in (0x10, 0x30) if L.u16(L.player - o) == 0x7373); out = []
    while L.u32(n + 0xC): n = L.u32(n + 0xC)
    while n: out += [L.u32(n + 4)] if L.u16(n + 2) else []; n = L.u32(n + 8)
    return sum(out), max(out)


def menu(book):
    for _ in range(12):                                                        # START does nothing until Link is free to move
        L.play("START", 1)
        if L.until(lambda: L.paused() == 6, 40) is not None: break
        L.play("A", 1); L.wait(20)
    L.wait(8)
    for _ in range(4):
        if L.u16(pc + 0x204) != 2: L.play("R", 1); L.wait(30)
    if L.s16(pc + 0x258): L.play("", 2, 80, 0); L.wait(8)
    if book: L.play("A", 1); L.wait(60)
    seen = L.u8(pc + 0x1F0)
    if book: L.play("B", 1); L.wait(30)
    L.play("START", 1); L.wait(40); return seen


L.setup(day=1, clock="10:00", flags={"59_04": 1, "31_04": 1, "15_20": 1}); L.w16(INFO + 6, 3); lost = []
for place in ("SOUTH_CLOCK_TOWN", "TERMINA_FIELD"):
    L.warp(place, 0); a = free(); menu(False); b = free(); seen = menu(True); c = free(); menu(True); d = free(); L.warp("WEST_CLOCK_TOWN", 0); L.warp(place, 0); e = free()
    lost.append(b[0] - c[0])
    print("%-16s free %d | after only looking at the page %d | notebook open (%d), closed: %d | opened again: %d | left and came back: %d" % (place, a[0], b[0], seen, c[0], d[0], e[0]), flush=True)
if "--areas" in sys.argv:
    s, low = L.save(), []
    for k in L.entr:
        try: L.load(s); L.warp(k, 0, settle=20); low.append((free()[1], k))
        except Exception as x: print(k, x)
    print("least room:", sorted(low)[:5])
print("C037-0: true, %d bytes are gone until the area is left, but there is far more free than that" % lost[0] if lost[0] > 0 else "C037-0: not seen", lost)
