#!/usr/bin/env python3
"""c095-0 in the real game: throw a powder keg up to the hungry Goron in Mountain Village, change form, soar away: the keg is in Link's hands again.

    MM_ROM=/path/to/your/game.z64 python3 play_c095-0.py [--save]

Written to memory: items, one keg, day 1 at 10:00, two awake owls, Link at the entrance of Mountain Village. After that only buttons.
Controls: the same keg put down on the snow instead; and the same throw, but he has eaten already (flag 61_01), so he is not there."""
import importlib.util
import os
import sys

from more import EQUIPS, INFO

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)
SAVING = "--save" in sys.argv; L = SC.Game(); FORM = {0: "Fierce Deity", 1: "Goron", 2: "Zora", 3: "Deku", 4: "human"}
fuse = lambda: L.g("save.powderKegTimer")
parent = lambda a: L.map.name("actor", L.u16(L.u32(a[1] + 0x120)))[6:] if L.u32(a[1] + 0x120) else "nobody"
kegs = lambda: [([round(v) for v in a[3]], parent(a)) for a in L.actors("EN_BOM")]
holds = lambda: bool(L.u32(L.player + 0x34C)) and L.map.name("actor", L.u16(L.u32(L.player + 0x34C))) == "ACTOR_EN_BOM"
settle = lambda: L.taps(lambda: not L.mode() and L.action() == "Player_Action_Idle", limit=600)


def soar():
    L.play("CR", 1); L.wait(30)
    for n in ("CD", "CL", "CU") * 2: L.play(n, 2); L.wait(3)
    if L.until(lambda: L.paused() == 0x17, 250) is None: return "no map, text %x" % L.text()
    old = L.scene(); L.wait(5); L.play("A", 1); L.wait(15); L.play("A", 1)
    L.until(lambda: L.scene() != old and L.g("play.gameplayFrames") > 5, 600); return L.scene()


FRESH = L.save()


def ready(fed=0):
    L.load(FRESH)                                                              # no keg left over from the run before
    L.setup(day=1, clock="10:00", hearts=10, c=("POWDER_KEG", "MASK_GORON", "OCARINA_OF_TIME"), flags={"61_01": fed, "20_01": 0, "35_40": 0, "59_04": 1, "31_04": 1, "15_20": 1}, owls=1 << 4 | 1 << 2)
    L.w16(INFO + 6, 3); L.warp("MOUNTAIN_VILLAGE_WINTER", 0); settle()


def to_the_ledge():
    L.play("CD", 1); L.wait(100); settle()                                     # Goron Mask
    L.walk_to(-960, 430, near=12, limit=250); settle(); L.walk_to(-960, 430, near=12, limit=100); L.wait(5)     # his first talk starts by itself


def trick(throw, press):
    L.play("CL", 1); L.wait(12)                                                # keg over the head
    if throw: L.go(L.yaw_to(-1218, 427), 6); L.play("A", 1)
    else: L.wait(6); L.play("A", 1)
    L.wait(25); settle(); a = kegs(), fuse()
    if press: L.play(press, 1); L.wait(60); settle()
    f, b = FORM[L.g("player.transformation")], fuse(); to = soar(); L.wait(3); got = holds(), fuse()
    L.until(lambda: L.g("play.transitionMode") == 0, 100); p = L.pos(); moved = 0
    while moved < 20 and fuse() != 1 and L.g("play.gameplayFrames") < 150: L.go(0, 5); moved = max(abs(L.pos()[0] - p[0]), abs(L.pos()[2] - p[2]))
    print("  keg after the throw %s, fuse %d; %s soars, fuse %d; lands in %s: keg in hands %s, fuse %d; then walks %d units with it, still held %s" %
          (*a, f, b, to, *got, moved, holds()), flush=True)
    return got[0] and holds()


ok = {}
for name, throw, press, mask, fed in (("Goron", 1, None, 0, 0), ("human", 1, "CD", 0, 0), ("Deku", 1, "CD", "MASK_DEKU", 0), ("Zora", 1, "CD", "MASK_ZORA", 0),
                                      ("control: keg put down on the snow", 0, "CD", 0, 0), ("control: he has eaten", 1, "CD", 0, 1)):
    ready(fed); start = L.mark("c095-0" if SAVING and name == "human" else None); to_the_ledge()
    if mask:                                                                   # the other mask has to be on the button: written here, not in the saved run
        L.w8(EQUIPS + 2, L.items[mask])
        for k in range(4): L.w8(EQUIPS + 4 * k + 2, L.items[mask])
    print(name); ok[name] = trick(throw, press)
    if SAVING and name == "human": L.export("c095-0")
print("C095-0:", "WORKS" if ok["Goron"] and ok["human"] and not any(v for k, v in ok.items() if "control" in k) else "partly / no", ok)
