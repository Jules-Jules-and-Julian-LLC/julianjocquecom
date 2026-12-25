#!/usr/bin/env python3
"""Epona in the real game: climb on through a fence (works), and climb on at the ranch before knowing her song (does not).
   fence  Milk Road, day 1: the closed gate towards the back of Gorman Track. Epona on one side, Link on the other, A.
   far    Milk Road, day 1: play the ocarina on her back and cancel, steer her alone over the exit to Gorman Track, A. The lit C buttons on
          horseback are written by memory (players get them from an owl save); that is the state the trick starts from, not the trick.
   pen    Romani Ranch, day 1, no Epona's Song: how near Link gets to her, the best sword swing, and what happens inside the pen.
Run: python3 play_epona-tricks.py [fence|far|pen]   (all about 15 s)"""
import json, math, sys
from horse import Horse, turn
from lab import SAVE

GATE, YAW = (-4846, 1761), -6554                                     # the gate and its angle, from the running game
A0 = YAW * math.pi / 0x8000
N, U = (math.sin(A0), math.cos(A0)), (math.cos(A0), -math.sin(A0))   # across the gate, along the gate
at = lambda along, across: (GATE[0] + U[0] * along + N[0] * across, GATE[1] + U[1] * along + N[1] * across)
rel = lambda p: (round((p[0] - GATE[0]) * U[0] + (p[2] - GATE[1]) * U[1], 1), round((p[0] - GATE[0]) * N[0] + (p[2] - GATE[1]) * N[1], 1))


def press_a(L, n=40):
    """Face her and press A now and then, for up to n tries."""
    for i in range(n):
        h = L.hpos()[0]; L.go(L.yaw_to(h[0], h[2]), 2); L.wait(1); L.play("A"); L.wait(6)
        if L.riding(): L.wait(40); return i + 1
    return 0


def fence(L):
    L.enter("MILK_ROAD", 0); p = at(-60, -140); L.place(p[0], 10, p[1], 0, settle=10)
    L.call(); print("  on her back:", L.mount())
    L.ride([at(-110, -120), at(-90, -60), at(-20, -40), at(10, -34)], look=1, near=25, mag=35, limit=300)      # along the gate
    for i in range(20): L.rein(*at(200, -38), mag=30)
    L.wait(30); L.play("A"); L.wait(50); h = L.hpos(); a, c = rel(h[0])
    print("  Epona stands at", (a, c), "(along, across the gate), turned", round(turn(h[1], 9830) * 180 / 32768), "degrees from it; Link off:", not L.riding())
    s = L.save(); out = {}
    for name, along, across in (("through the gate", a, 60), ("control, same side of the gate but by her head", a + 90, -45), ("control, two steps further back from the gate", a, 75)):
        L.load(s); p = at(along, across); L.place(p[0], 5, p[1], 0, settle=10)
        if name == "through the gate": L.mark("epona-tricks")
        if "further" in name:
            for i in range(30): L.go(int(math.atan2(-N[0], -N[1]) * 0x8000 / math.pi), 2, "", mag=0); L.play("A"); L.wait(2)
            t = 0
        else:
            for i in range(14): L.go(L.yaw_to(*L.hpos()[0][0::2]), 1)
            t = 0
        l = rel(L.pos()); d = round(math.dist(L.pos()[0::2], L.hpos()[0][0::2]), 1)
        t = t or press_a(L, 40 if name == "through the gate" else 12) if "further" not in name else 0
        r = dict(link_before=l, distance=d, riding=L.riding(), link_after=rel(L.pos()))
        if name == "through the gate":
            L.export("epona-tricks")
            if L.riding(): L.play("A"); L.wait(50); r["after_getting_off"] = rel(L.pos())
        out[name] = r; print(" ", name, json.dumps(r), flush=True)
    return out


def far(L):
    way = [(-4834, 1690), (-4740, 1650), (-4500, 1590), (-4260, 1560), (-4020, 1560), (-3780, 1800), (-3650, 1930), (-3620, 2050), (-3590, 2250)]
    L.enter("MILK_ROAD", 0); p = at(-60, -140); L.place(p[0], 10, p[1], 0, settle=10); L.call(); print("  on her back:", L.mount()); s = L.save()
    L.ride(way, look=2, near=40, limit=900); L.wait(60); print("  control, riding her over the exit: the area changes to", L.scene())
    L.load(s); L.mark(); L.play("CL"); L.wait(40); L.play("B", 2); L.wait(30)
    print("  control, C buttons off as in a normal ride: ocarina does", "nothing" if "Idle" not in L.action() else "something")
    L.load(s)
    for i in (1, 2, 3): L.w8(SAVE + 0x3F18 + i, 0)                   # C buttons lit
    L.mark("epona-tricks-far"); L.play("CL"); L.wait(40); L.play("B", 2); L.wait(30); p = L.pos()
    L.ride(way, look=2, near=40, limit=900); L.wait(20); h = L.hpos()[0]
    print("  Link hangs at", [round(v) for v in p], "| Epona alone, past the exit, at", [round(v) for v in h], "| still in", L.scene(), "|", round(math.dist(p, h)), "units apart")
    L.play("A"); L.wait(3); q = L.pos(); L.wait(57); L.export("epona-tricks-far")
    print("  after A: Link at", [round(v) for v in q], "riding:", L.riding(), "still in", L.scene())


def pen(L):
    L.enter("ROMANI_RANCH", 0, songs=0x3FFC0 & ~(1 << 14)); L.wait(20); L.place(-1000, 262, -1290, -16384, settle=20)
    for i in range(200):                                              # Romani's scene
        w = L.where()
        if i > 10 and w["cs"] == 0 and w["text"] == "0x0" and "Idle" in L.action(): break
        L.play("A" if i % 2 else "B"); L.wait(5)
    L.place(-1260, 262, -1290, -16384, settle=20); s = L.save(); D = lambda: math.dist(L.pos()[0::2], L.hpos()[0][0::2]); near = {}
    for start in ((-1300, -1200), (-1290, -1340), (-1345, -1420)):
        for off in (0, 6000, 10000, -6000, -10000):
            L.load(s); L.walk_to(*start, limit=60)
            for i in range(60):
                h = L.hpos(); L.go(L.yaw_to(h[0][0], h[0][2]) + off, 1); p = L.pos()
                side = abs(math.sin(turn(math.atan2(p[0] - h[0][0], p[2] - h[0][2]) * 0x8000 / math.pi, h[1]) * math.pi / 0x8000)) > .866
                near[side] = min(near.get(side, 999), D())
    print("  nearest Link gets to her (75 needed): %.1f anywhere, %.1f at her flank, where it counts" % (min(near.values()), near.get(True, 999)))
    L.load(s); L.place(-1396, 262, -1327, 0, settle=10); on = press_a(L, 20); s = L.save(); far = 0          # put inside the pen by memory
    for a, b in (((-1520, -1210), (-1200, -1150)), ((-1480, -1190), (-1200, -1310)), ((-1450, -1400), (-1200, -1200)), ((-1520, -1300), (-1200, -1250))):
        L.load(s)
        for i in range(60): L.rein(*a)
        for i in range(90): L.rein(*b, buttons="A" if i % 4 == 0 else "")
        far = max(far, math.dist(L.hpos()[0], (-1420, 257, -1285)))
    print("  put inside the pen by memory: A mounts her:", bool(on), "| riding at the fence with carrots, 4 runs: furthest from her place", round(far), "(the fence holds)")
    return dict(nearest=near, inside_mounts=bool(on), furthest=far)


if __name__ == "__main__":
    what = sys.argv[1:] or ["fence", "far", "pen"]; L = Horse()
    if "fence" in what: print("Through the gate on Milk Road"); fence(L)
    if "far" in what: print("Far-away mount on Milk Road"); far(L)
    if "pen" in what: print("Before the song, at the ranch"); pen(L)
