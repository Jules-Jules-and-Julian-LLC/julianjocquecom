#!/usr/bin/env python3
"""c013-2 in the real game: the floor Link last stood on goes stale while the hookshot pulls him, and scenery that vanishes meanwhile makes
the game read an exit that is not there. Best place found: two ice floes in Great Bay after the temple is cleared.

    MM_ROM=/path/to/your/game.z64 python3 play_c013-2.py

Written to memory: items, the temple-cleared flag, three barrels on the sea floor removed, Link's start on the palm island. Shooting, jumping and
the hookshot are buttons. Last part, marked: the 'keep the old floor' state is held on by memory, to see what a stale floor would do."""
import importlib.util
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)

L = SC.Game()
DYNA = lambda: L.play_ptr + 0x830 + 0x50                                             # the list of moving scenery
owner = lambda slot: L.u32(DYNA() + 4 + 0x64 * slot)
first = lambda slot: L.s16(DYNA() + 4 + 0x64 * slot + 8)                             # its first polygon in the common list
floor = lambda: ((L.u32(L.player + 0x80) - L.u32(DYNA() + 0x13F0)) // 16, L.u8(L.player + 0x85))
leaving = lambda: L.u8(L.play_ptr + 0x18875)
floes = lambda: [a[3] for a in L.actors("BG_ICEFLOE")]


def tilt(d, flip):
    s = int(math.acos(1 - min(abs(d), 1499) / 1500) * 0x8000 / math.pi / 200)
    return 0 if s == 0 else (min(s, 60) + 7) * (1 if (d > 0) != flip else -1)


def aim(t, b):
    L.play(b, 14); P = L.player
    for _ in range(80):
        dx, dy, dz = (t[k] - L.f32(P + 0x3C + 4 * k) for k in range(3))
        down = int(-math.atan2(dy, math.hypot(dx, dz)) * 0x8000 / math.pi) - L.s16(P + 0x48)
        side = (int(math.atan2(dx, dz) * 0x8000 / math.pi) - L.s16(P + 0x4A) + 0x8000) % 0x10000 - 0x8000
        if abs(down) < 150 and abs(side) < 150: return
        L.play(b, 1, tilt(side, True), tilt(down, False))


def floe(t): aim(t, "CL"); L.play("", 1); L.play("R", 2); L.wait(8)


L.setup(day=1, clock="10:00", c=("BOW_ICE", "HOOKSHOT", "BOMB"), flags={"55_80": 1})
L.warp("GREAT_BAY_COAST", 0); L.taps(lambda: not L.mode())
for slot in (3, 4, 5): L.w32(owner(slot) + 0x138, 0); L.w32(owner(slot) + 0x13C, 0)     # barrels 1 to 3 of 4
L.wait(3); L.place(-600, 125, -660, 0x4000); L.wait(20)
L.walk_to(-590, -628, near=5, limit=100); L.go(0, 2, mag=30); L.wait(4)
floe((-440, 3, -300)); L.wait(10); floe((-590, 3, -380)); L.wait(24)
f = floes()[1]; L.go(L.yaw_to(f[0], f[2]), 14, mag=80); L.wait(25); on = L.save()
print("Link stands on floe 2 (slot %d, polygon %d of it); floe 1 is in slot 3, the boat's list starts at %d" % (floor()[1], floor()[0] - first(4), first(7)))

aim((-570, 260, -707), "CD"); ready = L.save(); n = 0
while owner(3): L.play("CD", 1); n += 1
exits, frozen = [], 0
for rel in range(n - 30, n + 2):                                                     # let go of the hookshot this long before floe 1 is gone
    L.load(ready); L.play("CD", rel); there = 0
    for _ in range(45):
        L.play("", 1)
        if "Hookshot" in L.action(): there += bool(owner(3)); gone = not owner(3)
        if leaving(): exits.append(rel)
    frozen += there > 8
print("hookshot to the palm tree, 32 timings: exits taken %s; in %d of them floe 1 was still there when the flight ended" % (exits, frozen), flush=True)
L.load(on); L.wait(n + 90); print("control, only waiting on the floe: left the area:", bool(leaving()), "crashed:", L.crashed())

print("\nHELD ON BY MEMORY from here: 'do not look at the floor again', while floe 1 melts")
L.load(on)
for i in range(n + 120):
    if not leaving(): L.w8(L.player + 0x275, L.u8(L.player + 0x275) | 0x80)
    L.play("", 1)
    if leaving(): break
print("left the area on update %d, to entrance %04X" % (i, L.u16(L.play_ptr + 0x1887A)) if leaving() else "nothing"); L.wait(40)
print("crashed:", L.crashed()); print("C013-2:", "WORKS" if exits else "not with buttons: the ice stops melting while the hookshot pulls Link. The stale floor itself is real and crashes the game")
