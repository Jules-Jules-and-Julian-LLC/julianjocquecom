#!/usr/bin/env python3
"""stale-cursor-7 (leads/stale-cursor.md, variant 8) in the real game: the toilet hand takes the Letter to Kafei, the letter goes back on C, and the
post box takes it as well.

    MM_ROM=/path/to/your/game.z64 python3 play_stale-cursor-7.py [--save]

Written to memory: items, night 1 at 00:30 with the letter in hand, Link inside the inn. After "start" there are only buttons, the walk out of the
inn to the post box in East Clock Town included. Control: the same without parking the cursor on the letter."""
import importlib.util
import os
import sys

import pathfind
from more import INV

HERE = os.path.dirname(os.path.abspath(__file__))


def load(name):
    spec = importlib.util.spec_from_file_location(name.replace("-", "_"), os.path.join(HERE, name + ".py"))
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m


ONE = load("play_stale-cursor-1"); SAVING = "--save" in sys.argv
LETTER, SLOT, POSTED = 0x2F, 17, "27_02 27_04 27_08 27_10 27_20"
L = ONE.Town()
posted = lambda: [f for f in POSTED.split() if L.flag(f)]
hearts = lambda: L.u32(INV + 0x4C) >> 28


def back_on_c():
    """Pause (mask page), R, `n` updates later stick up-right with C-Right; the good n is looked for on a copy."""
    def push(n, x, y):
        L.play("START", 1); L.until(lambda: L.paused() == 6 and L.u16(L.pc + 0x200) == 0, 100); L.wait(5)
        L.play("R", 1); L.wait(n); L.play("CR", 1, x, y); L.wait(15)
    s, log, good = L.save(), L.log, []
    for x, y in ((60, 60), (60, -60)):
        for n in range(3, 16):
            L.load(s); push(n, x, y)
            if L.c("CR")[0] == LETTER: good.append((n, x, y))
    L.load(s); L.log = log
    push(*(good[0] if good else (7, 60, 60))); L.close()
    return good


L.setup(day=1, clock="00:30", c=("OCARINA_OF_TIME", "MASK_BUNNY", "LETTER_TO_KAFEI"), items={SLOT: "LETTER_TO_KAFEI"},
        flags=dict({"90_80": 0, "73_08": 0, "61_10": 0}, **{f: 0 for f in POSTED.split()}))
L.warp("STOCK_POT_INN", 3); L.wait(5); L.quiet(); start = L.mark("stale-cursor-7" if SAVING else None); out = {}
for trick in (False, True):
    tag = "trick  " if trick else "control"; L.load(start); h = hearts()
    if trick: L.open(); L.cursor(SLOT); L.play("Z", 1); L.wait(25); L.close()                 # cursor on the letter, off to the mask page
    pathfind.follow(L, pathfind.Floor("*YADOYA*").route(L.pos(), (80, 0, -90))); L.go(L.yaw_to(107, -90), 14, mag=50); L.wait(40)
    L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(3); L.play("CR", 1); L.wait(100); L.idle(); L.wait(10)
    print("%s after the hand: slot %02X, C-Right %02X, pieces of heart +%d, %s" % (tag, L.slot(SLOT), L.c("CR")[0], hearts() - h, L.time()), flush=True)
    print("%s updates after R that put it back: %s; C-Right now %02X" % (tag, back_on_c(), L.c("CR")[0]), flush=True)
    L.travel("*YADOYA*", (180, 0, 330)); L.door(180, 345, 0); L.line()
    L.travel("108_Z2_TOWN*", (1243, 100, -115)); L.walk_to(1243, -105, near=6, limit=60); L.go(0, 5, mag=30); L.wait(3); L.line()
    if L.c("CR")[0] == LETTER or not trick:
        L.taps(lambda: L.text() == 0xFF and L.mode() == 66, limit=300); L.wait(3); L.play("CR", 1); L.wait(40); L.quiet(); L.wait(10)
    out[trick] = posted(), hearts() - h; print("%s letter in the box (flags): %s, slot %02X, C-Right %02X, %s" % (tag, posted(), L.slot(SLOT), L.c("CR")[0], L.time()), flush=True)
if SAVING: L.export("stale-cursor-7")
print("STALE-CURSOR-7:", "WORKS: Piece of Heart, and the letter is in the box" if out[True][0] and out[True][1] == 1 and not out[False][0] else "does not work")
