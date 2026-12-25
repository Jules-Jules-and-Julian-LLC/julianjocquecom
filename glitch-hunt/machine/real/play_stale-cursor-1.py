#!/usr/bin/env python3
"""stale-cursor-1 (leads/stale-cursor.md, variant 2) in the real game: one Letter to Mama, Postman's Hat AND Chateau bottle in one cycle.

    MM_ROM=/path/to/your/game.z64 python3 play_stale-cursor-1.py [--save]

Written to memory: items, the third evening 21:15, a clean Kafei quest, Link standing inside the Post Office door. After "start" there
are only buttons, the walk through three parts of Clock Town included. Control: the same walk without parking the cursor on the letter."""
import importlib.util
import os
import sys

import pathfind
from more import INV, SAVE, INFO  # noqa: F401

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)

SAVING = "--save" in sys.argv
LETTER, HAT, CHATEAU = 0x2E, 0x3E, 0x25
FLAGS = "86_01 82_80 89_08 89_40 90_01 90_04 57_04 57_08 88_02 57_02"
BAR = 13


class Town(SC.Game):
    def quiet(self): return self.taps(lambda: not self.mode(), limit=900)
    def travel(self, floor, goal, leave=None):
        """Walk a route; tap away what Tatl says; done when the scene changes or the goal is reached."""
        old = self.scene(); F = pathfind.Floor(floor)
        for _ in range(12):
            if self.mode(): self.quiet()
            r = F.route(self.pos(), goal)
            if r is None: raise SystemExit("no way from %s to %s in %s" % (self.pos(), goal, old))
            for p in r[::2] + [r[-1]]:
                if self.scene() != old or self.g("play.transitionTrigger") or self.g("play.transitionMode"): break
                if self.mode(): self.quiet()
                if not self.walk_to(p[0], p[2], near=22, limit=40): break
            if self.scene() != old or self.g("play.transitionTrigger") or self.g("play.transitionMode"): break
            x, _, z = self.pos()
            if (x - goal[0]) ** 2 + (z - goal[2]) ** 2 < 30 ** 2: break
        if leave: self.arrive(old)
    def arrive(self, old):
        self.until(lambda: self.scene() != old and self.g("play.gameplayFrames") > 5, 300, x=0, y=0)
        self.until(lambda: self.g("play.transitionMode") == 0 and self.g("player.csAction") == 0, 300); self.wait(10)
    def door(self, x, z, yaw):
        old = self.scene(); self.walk_to(x, z, near=8, limit=80); self.go(yaw, 5, mag=35); self.wait(3); self.play("A", 1); self.arrive(old)


def letter_to_postman(L, park):
    L.quiet()
    if park:
        L.open(); L.cursor(11); L.play("Z", 1); L.wait(25); L.close()              # cursor on the letter, off to the mask page, close
    L.travel("*POSTHOUSE*", (-20, 0, -140)); L.walk_to(-20, -165, near=8, limit=60); L.go(L.yaw_to(32, -165), 4, mag=30); L.wait(3)
    L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(5); L.play("CR", 1); L.wait(20); L.idle(); L.wait(5)
    return L.slot(11), L.c("CR"), L.flag("86_01"), L.time()


def back_on_c(L):
    """Pause (mask page), R, and `n` updates later stick up-right with C-Right. The one good n is looked for on a copy."""
    def push(n):
        L.play("START", 1); L.until(lambda: L.paused() == 6 and L.u16(L.pc + 0x200) == 0, 100); L.wait(5)
        L.play("R", 1); L.wait(n); L.play("CR", 1, 60, 60); L.wait(15)
    s, log, good = L.save(), L.log, []
    for n in range(3, 16):
        L.load(s); push(n)
        if L.c("CR")[0] == LETTER: good.append(n)
    L.load(s); L.log = log; push(good[0] if good else 7); L.close()
    return good, L.c("CR")


def to_the_bar(L):
    L.travel("*POSTHOUSE*", (-10, 0, 255)); L.door(-10, 268, 0)
    L.travel("109_Z2_ICHIBA*", (-1134, 166, -1100), True)
    for p in ((-780, -1080), (-560, -1010), (-560, -790), (-500, -720), (-300, -650), (-100, -650), (0, -700)): L.walk_to(*p, near=20, limit=60)
    old = L.scene()
    for _ in range(80):
        if L.scene() != old or L.g("play.transitionTrigger"): break
        L.go(L.yaw_to(380, -775), 1)
    L.arrive(old)
    L.travel("108_Z2_TOWN*", (1038, 100, -870)); L.play("CL", 1); L.wait(20)        # Romani's Mask on
    L.until(lambda: L.u16(SAVE + 0xC) >= 22 * 60 * 0x10000 // 1440 + 60, 2000)     # the bar opens at 22:00
    L.go(L.yaw_to(1038, -931), 12, mag=50); L.play("A", 1); L.wait(20)
    L.taps(lambda: L.scene() == "SCENE_MILK_BAR" and L.g("play.gameplayFrames") > 20, limit=900); L.quiet(); L.wait(5)


def aroma(L):
    for p in ((-220, 190), (-220, -110), (-100, -110), (-20, 0), (35, 35)):
        L.walk_to(*p, near=20, limit=120)
        if L.mode(): L.quiet(); L.walk_to(*p, near=20, limit=120)
    L.play("CD", 1); L.wait(20); L.go(L.yaw_to(61, 35), 6, mag=40)                  # Kafei's Mask
    L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(10)
    before = L.slots(18, 24); L.play("CR", 1); L.wait(30); said = []
    for i in range(900):
        if L.text() and L.text() not in said: said.append(L.text())
        if L.text() in (0xFF, 0x2B20) or not L.mode() and i > 200: break
        L.play("A" if i % 6 == 0 else "", 1)
    for i in range(400):
        if not L.mode(): break
        L.play("B" if L.text() == 0xFF and i % 6 == 0 else "A" if i % 6 == 0 else "", 1)
    return before, L.slots(18, 24), [hex(t) for t in said], L.flag("57_04"), L.time()


def hat(L):
    """Wait in the bar until the Postman has made his own delivery and gone, then talk to him outside."""
    for i in range(3000):
        if L.flag("89_40") and not L.mode(): break
        L.play("A" if L.mode() and i % 6 == 0 else "", 1)
    for p in ((-20, 0), (-100, -110), (-220, -110), (-220, 190), (-200, 300)): L.walk_to(*p, near=20, limit=120)
    L.door(-200, 370, 0); L.quiet(); L.wait(20)
    for _ in range(40):
        pm = L.actors("EN_PM")
        if not pm or L.mode() or L.slot(24) == HAT: break
        x, _, z = pm[0][3]; L.walk_to(x, z, near=50, limit=100); L.go(L.yaw_to(x, z), 2, mag=30); L.wait(2); L.play("A", 1); L.wait(12)
    L.taps(lambda: L.slot(24) == HAT or not L.mode() and L.action() == "Player_Action_Idle", limit=600)
    L.wait(30); L.quiet(); L.wait(10)
    return L.slot(24), L.flag("90_01"), L.time()


if __name__ == "__main__":
    out = {}; L = Town()
    L.setup(day=3, clock="21:15", rupees=50, c=("MASK_ROMANI", "MASK_KAFEIS_MASK", "LETTER_MAMA"),
            items={11: "LETTER_MAMA", 18: "BOTTLE", 19: "NONE", 20: "NONE", 21: "NONE", 22: "NONE", 23: "NONE", 24: "NONE"},
            flags=dict({f: 0 for f in FLAGS.split()}, **{"59_04": 1, "31_04": 1, "15_20": 1}))
    L.warp("POST_OFFICE", 0); start = L.mark("stale-cursor-1" if SAVING else None)
    for trick in (True, False):
        L.load(start); name = "trick  " if trick else "control"
        r = letter_to_postman(L, trick); print(name, "the Postman took it: letter slot %02X, C-Right %s, flag %d, %s" % r, flush=True)
        g = back_on_c(L); print(name, "updates after R that work: %s, C-Right now (item, slot) %s" % g, flush=True)
        to_the_bar(L); L.line(name)
        a = aroma(L); print(name, "Madame Aroma: bottles %s -> %s, texts %s, delivered flag %d, %s" % a, flush=True)
        h = hat(L); print(name, "the Postman outside the bar: hat slot %02X, flag %d, %s" % h, flush=True)
        if trick and SAVING: L.export("stale-cursor-1")
        out[trick] = r, g, a, h
    t, c = out[True], out[False]
    works = t[1][1][0] == LETTER and CHATEAU in t[2][1] and t[3][0] == HAT and CHATEAU not in c[2][1] and c[3][0] == HAT
    print("STALE-CURSOR-1:", "WORKS" if works else "does not work", "- one letter gave: with the trick %s, without %s" % (
        [n for n, k in (("Chateau bottle", CHATEAU in t[2][1]), ("Postman's Hat", t[3][0] == HAT)) if k],
        [n for n, k in (("Chateau bottle", CHATEAU in c[2][1]), ("Postman's Hat", c[3][0] == HAT)) if k]))
