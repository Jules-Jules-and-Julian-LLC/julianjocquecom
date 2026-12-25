#!/usr/bin/env python3
"""Great Bay Coast: skip Mikau's walk up the beach by soaring away.

Mikau's walking scene starts when he touches the ground. Push him to the edge of the shore, let go, pull the ocarina and play the Song of
Soaring. He touches the ground while Link is flying off: the game notes "he is on the beach" but the scene has no room to start. At the next
visit he lies on the beach and the Song of Healing gives the Zora Mask at once. No day or night needed, no exact timing.

    MM_ROM=/path/to/your/game.z64 python3 play_mikau-soar-away.py [--save]

Setting up writes memory: items, hearts, day, the hidden owl statue, and Link's place in the water behind Mikau. After that only buttons.
Control 1: the same push, no song (the scene plays). Control 2: Song of Double Time, which the route uses."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(HERE))
from more import INV, RUNS, SAVE, Lab2
from lab import ITEM_SLOTS
NAME, SAVING = "nmg-mikau-soar-away", "--save" in sys.argv
OWLS, SCENE_NOW, BEACH = SAVE + 0x46, 0x801BD8B0, "88_10"     # owl statues hit; scene that runs (-1 none); "Mikau is on the beach"
C = {"D": "CD", "L": "CL", "U": "CU", "R": "CR", "A": "A"}
L = Lab2()


def text(): return L.g("play.msgCtx.msgMode")
def here(): return L.scene() == "SCENE_30GYOSON"
def mikau(): return [a[3] for a in L.actors() if a[0] == "EN_ZOG"][0]
def mask(): return L.u8(INV + ITEM_SLOTS.index("MASK_ZORA")) == L.item("MASK_ZORA")


def setup():
    L.setup(day=1, clock="13:00", hearts=3, magic=False, c=("OCARINA_OF_TIME", "BOMB", "BOMBCHU"), b="SWORD_KOKIRI")
    L.w8(INV + ITEM_SLOTS.index("MASK_ZORA"), 0xFF); L.w16(OWLS, 0x8000); L.flag(BEACH, 0)
    L.warp("GREAT_BAY_COAST", 11, settle=60); L.place(-1700, -20, 4671, 16384, settle=2)


def push():
    """His first words, then hold A and swim east until he is 7 units short of where he stops; let go and run on to the sand."""
    for i in range(300):
        L.play("A" if i % 4 == 0 and text() else "", 1)
        if i > 30 and not text() and "Talk" not in L.action() and L.s16(SCENE_NOW) == -1 and L.pos()[1] > -40: break
    hold = False
    for _ in range(700):
        m, p = mikau(), L.pos(); hold = hold or m[0] - p[0] < 60
        if m[0] > -741: break
        L.go(0x4000 if hold else L.yaw_to(m[0], m[2]), 1, "A" if hold else "")
    L.go(0x4000, 14); L.wait(30)


def song(notes):
    L.play("CL", 1); L.until(lambda: text() == 13, 60); L.wait(4)
    for k in notes: L.play(C[k], 2); L.wait(3)


def settle(limit=1500, first=0):
    """Mash A in texts and menus until Link can move. Counts updates over loads."""
    for i in range(limit):
        try: free = i > first and L.scene().startswith("SCENE") and "Idle" in L.action() and not text() and L.s16(SCENE_NOW) == -1 and L.g("play.transitionMode") == 0
        except Exception: free = False
        if free: return i
        try: a = text() or L.g("play.pauseCtx.state") or L.action() == "Player_Action_CsAction"
        except Exception: a = False
        L.play("A" if a and i % 4 == 0 else "", 1)
    return limit


def to_mikau():
    n = 0
    while n < 900:
        m, p = mikau(), L.pos()
        if ((m[0] - p[0]) ** 2 + (m[2] - p[2]) ** 2) ** .5 < 60: break
        L.go(L.yaw_to(m[0], m[2]), 1); n += 1
    L.wait(6); return n


def main():
    setup(); L.mark(NAME if SAVING else None); push(); s = L.save(); rows = list(L.log)
    assert not L.flag(BEACH) and L.s16(SCENE_NOW) == -1
    print("let go:", "Mikau", [round(v) for v in mikau()], "Link", L.pos(), L.time())
    n0 = 0
    while L.s16(SCENE_NOW) == -1 and n0 < 200: L.wait(1); n0 += 1
    walk = settle(first=30); print("control, no song: scene starts after %d updates, Link free %d updates later (%.1f s)" % (n0, walk, walk / 20))
    L.load(s); song("RRAADD"); sodt = settle(first=250) + 1; print("control, Double Time: %d updates from the last note, %s, on the beach: %s" % (sodt, L.time(), L.flag(BEACH)))
    late = []
    for w in range(0, 60, 10):
        L.load(s); L.wait(w)
        if L.s16(SCENE_NOW) != -1: late.append("%d no" % w); continue
        song("DLUDLU"); settle(first=250); late.append("%d %s" % (w, "yes" if L.flag(BEACH) and here() else "no"))
    print("ocarina n updates after letting go:", ", ".join(late))
    L.load(s); L.log = rows; song("DLUDLU"); fly = settle(first=250) + 1; a = L.pos(); t = L.time()
    print("SOARING: %d updates from the last note, now at the owl statue %s %s, on the beach: %s" % (fly, a, t, L.flag(BEACH)))
    back = to_mikau(); print("plain swim and run back: %d updates, Mikau %s" % (back, [round(v) for v in mikau()]))
    before = mask(); song("LRDLRD"); L.wait(300); settle(3000); got = mask()
    if SAVING: L.export(NAME)
    print("Song of Healing: Zora Mask %s -> %s, Link %s, %s" % (before, got, L.pos(), L.time()))
    works = bool(got and not before)
    print("SOAR AWAY FROM MIKAU:", "WORKS" if works else "does not work", "- walking scene %.1f s never plays; as a detour (fly + plain swim) it costs %.1f s, Double Time %.1f s" % (walk / 20, (fly + back) / 20, sodt / 20))
    return works


if __name__ == "__main__": main()
