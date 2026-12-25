#!/usr/bin/env python3
"""c103-0 in leads/epona-tricks.md in the real game: steer Epona from afar, then A puts Link on her back at any distance.

    MM_ROM=/path/to/your/game.z64 python3 play_c103-0.py [--save]

Written into memory: items, songs, time, and the arrival in Termina Field. From there on it is all buttons: calling Epona, riding into Milk Road,
the real owl save from her back, the title screen, the file menu, and then the trick. --save keeps the start state and rows outside this repository."""
import importlib.util
import math
import os
import sys

from horse import SEEN, Horse
from lab import INFO, SAVE

_spec = importlib.util.spec_from_file_location("files", os.path.join(os.path.dirname(os.path.abspath(__file__)), "play_new-file-rupees.py"))
files = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(files)
OWL = (-4021, 1689)
# Milk Road, seen from the owl. Both lines cross a loading plane and end on the ground behind it.
WAYS = {"past the exit to Termina Field": [(-3700, 1550), (-3300, 1300), (-2900, 1280), (-2620, 1560), (-2350, 1590)],
        "past the exit to the Gorman track": [(-3850, 1650), (-3700, 1850), (-3500, 2300)],
        "on to the exit to Termina Field": [(-3700, 1550), (-3300, 1300), (-2900, 1200), (-2500, 1100)]}


class Game(Horse, files.Files):
    def __init__(self):
        files.Files.__init__(self); names = {i: n for n, i in self.enum["actor"].items()}
        if names.get(79) == "ACTOR_BG_HEAVY_BLOCK": names = {(i - 1 if i >= 79 else i): n for i, n in names.items()}
        self.map._names["actor"] = names
    def away(self): return round(math.dist(self.pos(), self.hpos()[0]))
    def leave_saddle(self): self.play("CL", 1); self.wait(30); self.play("B", 1); self.wait(40)       # ocarina out, put it away
    def steer(self, way):
        """Stick only, relative to Epona. Link is not on her."""
        k = 0
        for _ in range(500):
            p = self.hpos()[0]
            while k < len(way) - 1 and math.dist((p[0], p[2]), way[k]) < 110: k += 1
            if k == len(way) - 1 and math.dist((p[0], p[2]), way[k]) < 40: break
            self.rein(*way[k])
        self.wait(60)


def main(save):
    L = Game(); L.open_slot(0); L.nav.wait(0)
    while L.nav.where()[0] != "cutscene": L.vi(10)
    L.setup(day=1, clock="10:00", c=("OCARINA_OF_TIME", "POTION_RED", "BOMB"), flags=SEEN); L.w16(INFO + 6, 3)
    L.warp("TERMINA_FIELD", 5); L.warp("TERMINA_FIELD", 5)
    L.call(); L.mount(); L.ride([(-3656, 4328), (-4300, 4440), (-5000, 4560)]); L.wait(80)
    L.ride([(-3511, 1082), (-3560, 1500), (-3700, 1600)], near=60, mag=60)
    for _ in range(80): L.rein(*OWL, mag=50)
    L.wait(60)
    mounted = L.save(); L.play("CL", 1); L.wait(60)
    print("control 1, ordinary ride: ocarina button pressed on her back ->", "ocarina" if L.action() != "Player_Action_52" else "nothing, C buttons are off")
    c1 = L.action() == "Player_Action_52"; L.load(mounted)
    files.Files.until(L, lambda: L.text() == 0xC01 and L.mode() == 66, 300, "A"); L.wait(3)
    L.play("", 3, 0, -80); L.wait(3); L.play("A", 1); L.vi(500); L.open_slot(0)                       # save and quit, title, file 1
    while L.nav.where()[0] != "ready?": L.vi(10)
    L.wait(40); print("owl save made and loaded: riding %s, in %s" % (L.riding(), L.scene()))
    start = L.mark("c103-0" if save else None); rows = []
    for name, way in WAYS.items():
        L.load(start); L.leave_saddle(); stood = L.pos(); L.steer(way); d, scene = L.away(), L.scene()
        still = math.dist(stood, L.pos()) < 1
        L.play("A", 1); one = L.away(); L.wait(120)
        r = dict(where=name, away_before_A=d, link_stayed=still, away_after_A=one, on_her_back=L.action() == "Player_Action_52",
                 area_before=scene[6:], area_after=L.scene()[6:], epona=L.hpos()[0])
        rows.append(r); print(" ", r)
        if save and len(rows) == 1: L.export("c103-0")
    # control 2: the same save, an ordinary dismount, then A from a distance
    L.load(start); L.ride([(-4048, 1665), (-3700, 1550), (-3400, 1400)]); L.wait(120); L.play("A", 1); L.wait(80)
    if L.riding(): raise SystemExit("control 2: he did not get off")
    L.walk_to(-3700, 1520, near=30); L.wait(10); d = L.away()
    L.play("A", 1); L.wait(60); c2 = L.action() != "Player_Action_52" and L.away() > 100
    print("control 2, normal dismount, A from %d units: %s" % (d, "nothing" if c2 else "mounted"))
    works = c1 and c2 and all(r["on_her_back"] and r["link_stayed"] and r["away_after_A"] < 60 for r in rows)
    print("FAR-AWAY MOUNT:", "WORKS" if works else "not as expected", "- farthest %d units" % max(r["away_before_A"] for r in rows))
    return works


if __name__ == "__main__": main("--save" in sys.argv)
