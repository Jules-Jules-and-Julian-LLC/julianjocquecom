#!/usr/bin/env python3
"""c056-0 (leads/flipped-room.md) in the real game: leave Stone Tower Temple's block room right after shooting its sun switch, then come back.

    MM_ROM=/path/to/your/game.z64 python3 play_c056-0.py [--save]

Written to memory: items and Link's start inside room 5 of the inverted temple, near the door to room 6. The rest is buttons.
Control: the same shot without touching the door (the room turns), and the way back into the room after each."""
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)
SAVING = "--save" in sys.argv
FLAG, SWITCH, DOOR = 120, (-930, 995, -1260), (-210, 780, -1260)               # the sun switch over the far door; the door behind Link

L = SC.Game()
flag = lambda: (L.u32(L.play_ptr + L.map.off("play.actorCtx.sceneFlags.switches") + 4 * (FLAG // 32)) >> FLAG % 32) & 1
room = lambda: L.g("play.roomCtx.curRoom.num")


def turned():
    """How the block room stands now: degrees, or None if it is not loaded."""
    for _, a, params, p in L.actors("BG_IKANA_ROTARYROOM"):
        if p[0] < -400: return round(abs(L.s16(a + 0xBC)) * 180 / 0x8000)


def tilt(d, flip):
    s = int(math.acos(1 - min(abs(d), 1499) / 1500) * 0x8000 / math.pi / 200)
    return 0 if s == 0 else (min(s, 60) + 7) * (1 if (d > 0) != flip else -1)


def aim():
    """Hold C-Left (bow with light arrow) and steer the view on to the switch."""
    L.play("CL", 14); P = L.player
    for _ in range(60):
        dx, dy, dz = (SWITCH[k] - L.f32(P + 0x3C + 4 * k) for k in range(3))
        down = int(-math.atan2(dy, math.hypot(dx, dz)) * 0x8000 / math.pi) - L.s16(P + 0x48)
        side = (int(math.atan2(dx, dz) * 0x8000 / math.pi) - L.s16(P + 0x4A) + 0x8000) % 0x10000 - 0x8000
        if abs(down) < 150 and abs(side) < 150: return
        L.play("CL", 1, tilt(side, True), tilt(down, False))


def back_in():
    """From room 6 through the same door again."""
    L.walk_to(-178, -1260, near=5, limit=60); L.go(L.yaw_to(-210, -1260), 3, mag=30); L.wait(3); L.play("A", 1); L.wait(110)


L.setup(day=1, clock="12:00", c=("BOW_LIGHT", "BOMB", "OCARINA_OF_TIME"))
SC.warp_room(L, "STONE_TOWER_TEMPLE_INVERTED", 5, (-300, 780, -1260), -0x4000)
L.walk_to(-242, -1260, near=5, limit=60); L.go(-0x4000, 2, mag=30); L.wait(5)
L.mark("c056-0" if SAVING else None); aim(); ready, log = L.save(), L.log


def shot(r, a):
    """C let go; R on update r, A on update a; the stick back to the door after R."""
    L.load(ready); L.log = list(log)
    for i in range(1, a + 1):
        b = " ".join(n for n, k in (("R", r), ("A", a)) if i == k)
        if i > r: L.go(0x4000, 1, buttons=b)
        else: L.play(b, 1)
    hit = flag()
    for _ in range(26): L.play("", 1); hit |= flag()
    return hit, room()


table = {}
for r in (1, 2, 3, 4): table[r] = [a for a in range(2, 10) if shot(r, a) == (1, 6)]; print("R on update %d: door wins with A on %s" % (r, table[r]), flush=True)
hit, now = shot(1, 4); L.wait(60); print("trick  : arrow hit %d, Link in room %d, the switch's mark after the door has shut: %d" % (hit, now, flag()))
after = flag(); back_in(); t = room(), turned(), flag(); print("trick  : back in room %s, it stands at %s degrees, mark %d, Link at %s" % (*t, L.pos()))
if SAVING: L.export("c056-0")
L.load(ready); L.wait(200); c = room(), turned(), flag(); print("control: no door, room %s turned to %s degrees, mark %d" % c)
s = L.pos(); L.wait(60); L.walk_to(-250, -1260, near=10, limit=150); L.go(0x4000, 3, mag=30); L.wait(3); print("control: Link at", L.pos(), "doors", [d[3] for d in L.actors("DOOR_SHUTTER")])
print("C056-0:", "WORKS" if t[1] == 180 else "the door does win and the scene is skipped, but the room is NOT upside down on return")
