#!/usr/bin/env python3
"""Epona's head shoves Link through things that only push: opening the menu many times stores up the pushes.
   1. boulder  Milk Road, day 1: past the boulder and into Romani Ranch.
   2. ice      Termina Field: past the ice in the north, into Path to Mountain Village, without bow or arrows.
Run: python3 play_c022-2.py [boulder|ice]   (both together about 50 s)
Set up by memory: day, time, Epona's Song and ocarina, the starting place. Everything after "buttons only" is buttons."""
import json, math, sys
from horse import Horse
from more import RUNS


def boulder(L, visits, late=0, keep=None):
    L.enter("MILK_ROAD", 0); L.clear() if hasattr(L, "clear") else None
    L.place(-5650, 80, 1400, -16384, settle=10)
    L.mark(keep)                                                      # buttons only from here
    L.song(); L.wait(460)                                             # she runs up and stops behind him
    r = L.shove(16384, visits, late=late)
    ok = L.walk_to(-6190, 1150, limit=60) if r["path"][-1][0] < -5940 else False
    L.wait(80); r.update(late=late, ended=L.where()["scene"], at=L.where()["pos"])
    if keep: L.export(keep)
    return r


TO_ICE = [(-310, -2820), (-400, -3200), (-500, -3460), (-646, -3462), (-1136, -3325), (-1250, -3330), (-1300, -3700), (-1140, -3960),
          (-1420, -4300), (-1450, -4660), (-1300, -4690), (-800, -4560), (-450, -4560), (-240, -4620)]
RAMP = [(-240, -4620), (-240, -4710), (-420, -4770), (-480, -4790)]


def ride_to_ice(L):
    L.enter("TERMINA_FIELD", 8); L.walk_to(-400, -2800); L.wait(5)
    L.call(); print("  on her back:", L.mount())
    print("  through the hollow:", L.ride(TO_ICE)); print("  up the ramp:", L.ride(RAMP, look=1, near=40)); L.wait(30)
    turns = [(-600, -4880), (-752, -4970), (-752, -5600)]; k = 0                       # the last stretch at a walk
    for i in range(600):
        (x, y, z), _ = L.hpos()
        if z < -5090: break
        if k < 2 and math.dist((x, z), turns[k]) < 50: k += 1
        L.rein(*turns[k], mag=35)
    L.wait(40); L.play("A"); L.wait(40)
    hx, hy, hz = L.head(); p = L.pos()
    L.walk_to(p[0] + 20, hz - 20, near=12); L.walk_to(hx - 6, max(hz - 36, -5184), near=6)
    L.until(lambda: "Idle" in L.action()); L.go(0, 1); L.wait(10)        # (a touch of the ice freezes him for two seconds)
    print("  Epona", L.hpos(), "her head", L.head(), "Link", [round(v) for v in L.pos()])


def ice(L, visits, late=0):
    L.wait(6); L.until(lambda: L.head()[1] <= L.pos()[1] + 40 and "Idle" in L.action())        # wait until she lowers her head to Link's chest
    r = L.shove(0, visits, late=late); L.wait(60)
    for i in range(9): L.go(-0x8000, 20)
    L.wait(60); r.update(late=late, ended=L.where()["scene"], at=L.where()["pos"]); return r


if __name__ == "__main__":
    what = sys.argv[1:] or ["boulder", "ice"]; L = Horse()
    show = lambda t, r: print(t, json.dumps({k: v for k, v in r.items() if k != "path"}), flush=True)
    if "boulder" in what:
        show("boulder, 16 menu visits:", boulder(L, 16, keep="c022-2"))
        show("control, game runs between visits:", boulder(L, 16, late=2))
    if "ice" in what:
        ride_to_ice(L); s = L.mark("c022-2-ice")
        show("ice, 10 menu visits:", ice(L, 10)); L.export("c022-2-ice")
        L.load(s); show("control, game runs between visits:", ice(L, 10, late=2))
