#!/usr/bin/env python3
"""c006-5 in the real game: Zora Link takes the Zora Mask off on the very update after a Deep Python's jaw has touched him, and is left stuck.

    MM_ROM=/path/to/your/game.z64 python3 play_c006-5.py [--save]

Written to memory: items, day 1 at 10:00, Pinnacle Rock, Link in the water in front of the first python's hole. The bite and the mask are buttons only.
Control: no press, and the press on every other update around the bite."""
import importlib.util
import math
import os
import struct
import sys

from more import INFO

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)
SAVING = "--save" in sys.argv; L = SC.Game(); FORM = {2: "Zora body", 4: "human body"}
L.setup(day=1, clock="10:00", hearts=10, c=("MASK_ZORA", "MASK_BUNNY", "OCARINA_OF_TIME")); L.w16(INFO + 6, 3); L.warp("PINNACLE_ROCK", 0)
L.play("CL", 1); L.wait(100)
D = [a[1] for a in L.actors("EN_DRAGON") if a[2] == 0][0]; f32 = lambda a: struct.unpack(">f", struct.pack(">I", L.u32(a)))[0]
B = [f32(D + 0x260 + 4 * k) for k in range(3)]; yaw = L.s16(D + 0x32) * math.pi / 0x8000
L.place(B[0] - math.sin(yaw) * 300, B[1], B[2] - math.cos(yaw) * 300, 0); start = L.mark("c006-5" if SAVING else None)
touch = L.until(lambda: L.s16(D + 0x2BA) == 2, 100); held = L.until(lambda: L.u32(L.player + 0x120) == D, 50)
print("the jaw touches him in update %d, he hangs in it %d updates later" % (touch, held))


def swims():
    """How far any stick direction gets him in 2 seconds."""
    s, far = L.save(), 0
    for y in (0, 0x4000, -0x8000, -0x4000):
        L.load(s); p = L.pos(); L.go(y, 40); far = max(far, math.dist(p, L.pos()))
    L.load(s); return round(far)


def end(): return "%s, mask value %d, best swim %d units, hearts %.2f" % (FORM.get(L.g("player.transformation")), L.g("player.currentMask"), swims(), L.hearts())


L.load(start); L.wait(360); print("control, no press            :", end(), flush=True); stuck = []
for t in range(touch - 2, touch + 6):
    L.load(start); L.wait(t); L.play("CL", 1); L.wait(360); far = swims(); print("mask pressed %+d from the touch:" % (t - touch), end(), flush=True)
    if far == 0: stuck.append(t - touch)
if stuck:
    L.load(start); L.wait(touch + stuck[0]); L.play("CL", 1); L.wait(360)
    if SAVING: L.export("c006-5")
    t = L.save(); a = L.time(); L.wait(1200); print("a minute later               :", end(), "| clock %s -> %s" % (a, L.time()), flush=True)
    for name, b in (("A", "A"), ("B", "B"), ("other mask", "CD"), ("ocarina", "CR"), ("Zora Mask", "CL")):
        L.load(t); L.play(b, 1); L.wait(150); print("way out? %-10s          :" % name, end(), flush=True)
    L.load(t); L.play("START", 1); L.wait(40); print("way out? START               : pause menu opens", L.paused() == 6)
print("C006-5:", "WORKS on update %s after the touch" % stuck if stuck else "does not work")
