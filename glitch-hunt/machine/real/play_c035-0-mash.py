#!/usr/bin/env python3
"""c035-0-mash (leads/shop-gap-bugs.md) in the real game: sell the same bottle of Gold Dust at the Curiosity Shop again and again, no fish:
hold R and mash the C button of an empty bottle while the shop's text closes.

    MM_ROM=/path/to/your/game.z64 python3 play_c035-0-mash.py [--save]

Written to memory: items, night 1 at 22:30, Link inside the shop's door. The rest is buttons. Control: the same sale, R held, nothing mashed."""
import importlib.util
import os
import sys

from more import EQUIPS

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)
SAVING = "--save" in sys.argv
DUST, BOTTLE = 0x22, 0x12
OFFER = lambda L: L.mode() == 66 and L.text() not in (0xFF, 0x29CC, 0x29CD, 0x29CE)

L = SC.Game()
L.setup(day=1, clock="22:30", rupees=0, c=("GOLD_DUST", "MASK_BUNNY", "BOTTLE"),
        items={18: "GOLD_DUST", 19: "BOTTLE", 20: "NONE", 21: "NONE", 22: "NONE", 23: "NONE"})
L.warp("CURIOSITY_SHOP", 0); L.mark("c035-0-mash" if SAVING else None)


def to_offer():
    """Talk if needed, show the Gold Dust, up to 'I will give you 200 rupees'."""
    L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(5); L.play("CL", 1); L.wait(10); L.taps(lambda: OFFER(L), b=""); L.wait(8)


def sell(press=(), hold="", n=40):
    """A = yes, then C-Right on the updates in `press` (1 = the first after A)."""
    L.play("A", 1)
    for i in range(1, n): L.play((hold + (" CR" if i in press else "")).strip(), 1)
    L.wait(10)


L.taps(lambda: not L.mode()); L.walk_to(-20, -5, near=8, limit=80); L.go(-0x8000, 20, mag=60); L.wait(4)
to_offer(); offer, log = L.save(), list(L.log)
left = lambda: (L.slot(18), L.slot(19), L.rupees())
sell(hold="R"); control = left(); print("control, R held, no mashing: dust slot %02X, second bottle %02X, rupees %d" % control)
one = {}
for hold in ("", "R"):
    one[hold] = []
    for at in range(1, 14):
        L.load(offer); sell((at,), hold)
        if left() == (DUST, BOTTLE, 200): one[hold].append(at)
    print("one press%-7s: dust kept and 200 rupees paid with the press on update" % (" (R)" if hold else ""), one[hold], flush=True)
mash = {}
for hold in ("", "R"):
    for step in (2, 3):
        ok = 0
        for first in range(1, step + 1): L.load(offer); sell(range(first, 16, step), hold); ok += left() == (DUST, BOTTLE, 200)
        mash[hold, step] = ok; print("mash every %d updates%-5s: %d of %d starting points" % (step, ", R" if hold else "", ok, step), flush=True)
L.load(offer); L.log = log; got = []
for k in range(2):                                                                  # the giant's wallet holds 500
    sell(range(1, 16, 2), "R"); L.taps(lambda: L.rupees() % 200 == 0 and L.action() == "Player_Action_Idle" or L.text() == 0xFF, limit=400)
    got.append(left()); print("sale %d with R and mashing: dust slot %02X, second bottle %02X, rupees %d" % (k + 1, *got[-1]), flush=True)
    if k == 0: L.wait(10); to_offer()
if SAVING: L.export("c035-0-mash")
works = control[0] == BOTTLE and mash["R", 2] == 2 and got[1] == (DUST, BOTTLE, 400)
print("C035-0-MASH:", "WORKS" if works else "partly / does not work", "- one bottle of Gold Dust sold %d times" % sum(g[0] == DUST for g in got))
