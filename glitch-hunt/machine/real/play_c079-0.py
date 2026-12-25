#!/usr/bin/env python3
"""c079-0 (leads/fairy-bombchu.md) in the real game: a Bombchu goes off in Link's hands while the Clock Town fairy's text is open, next to a crate.

    MM_ROM=/path/to/your/game.z64 python3 play_c079-0.py [--save]

Written to memory: items (Bombchus, Great Fairy Mask), 5 hearts, day 1 at 10:00, Link at the way into the Laundry Pool. The rest is buttons, the
crate he carries over the bridge included. Controls: no fairy; text closed before the blast."""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)
SAVING = "--save" in sys.argv

L = SC.Game()
L.setup(day=1, clock="10:00", hearts=5, rupees=50, c=("BOMBCHU", "MASK_GREAT_FAIRY", "OCARINA_OF_TIME"), flags={"08_80": 0, "59_04": 1, "31_04": 1, "15_20": 1})
L.warp("LAUNDRY_POOL", 0); L.taps(lambda: not L.mode()); L.mark("c079-0" if SAVING else None)


def held():
    """What Link's 'I am holding this' points at: (address, name, still running?)."""
    h = L.u32(L.player + 0x34C)
    return (h, L.map.name("actor", L.u16(h)).replace("ACTOR_", ""), L.u32(h + 0x138) != 0) if h else None


def close():
    for k in range(80):
        if not L.text(): return
        L.play("A" if k % 4 == 0 else "", 1)


def fairy(mask=True):
    """Bombchu in hand, and with the mask on the fairy comes to him by herself."""
    if mask: L.play("CD", 1); L.wait(8)
    L.play("CL", 1); L.wait(6)
    if mask: L.taps(L.text, b="", limit=100)


def blast():
    for i in range(160):
        h = held()
        if not h or not h[2]: return i
        L.play("", 1)


def after(n=100):
    """Free updates on which he still holds a living thing."""
    c = 0
    for k in range(n):
        h = held()
        if h and h[2]: c += 1
        L.go(0x4000 if k < 8 else -0x4000, 1) if 0 < k < 30 else L.play("", 1)
    return c


for p in ((-1540, 370), (-1600, 330), (-1720, 325), (-1720, 480), (-1690, 540)): L.walk_to(*p, near=12, limit=150)
L.go(L.yaw_to(-1668, 615), 25, mag=70); L.wait(4); L.play("A", 1); L.wait(30); print("in his hands:", held()[1])
for p in ((-1700, 560), (-1860, 590), (-1960, 580), (-2060, 575)): L.walk_to(*p, near=12, limit=150)
L.wait(10); L.go(-0x8000, 3, mag=30); L.wait(10); L.play("A", 1); L.wait(25); print("crate put down at", [a[3] for a in L.actors("OBJ_KIBAKO")])
L.walk_to(-2110, 590, near=6, limit=100); L.go(-0x8000, 2, mag=30); L.wait(3); ready, log = L.save(), list(L.log)

fairy(False); L.wait(130); print("control, no fairy           : hearts %+.1f, holds %s" % (L.hearts() - 5, held())); c1 = L.hearts()
L.load(ready); fairy(); early = L.save(); close(); L.wait(130); print("control, text closed at once: hearts %+.1f, holds %s" % (L.hearts() - 5, held())); c2 = L.hearts()
L.load(early); blast(); spot = held()[0]; crashed = L.save(); L.wait(3); h = held()
print("text left open, blast       : hearts %+.1f, the Bombchu's own spot %08X now holds %s" % (L.hearts() - 5, spot, h[1:]))
same = h[0] == spot and h[1] == "EN_ITEM00" and h[2]
for wait in (150, 0):
    L.load(crashed); L.log = list(log); L.wait(wait); r = L.rupees(); close(); n = after()
    print("  text closed %3d updates later: holds it for %d updates after that, hearts %+.1f, rupees %d, then %s" % (wait, n, L.hearts() - 5, L.rupees(), L.action()))
if SAVING:
    L.load(ready); L.log = list(log); fairy(); blast(); close(); L.play("", 3); L.export("c079-0")
print("C079-0:", "WORKS: no damage, and the crate's rupee sits in his hands" if same and n and c1 < 5 and c2 < 5 and L.hearts() == 5 else "partly / no")
