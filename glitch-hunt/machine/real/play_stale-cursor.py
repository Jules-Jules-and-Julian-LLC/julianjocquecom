#!/usr/bin/env python3
"""leads/stale-cursor.md in the real game, four of its sisters:

    kotake   an item of your choice becomes an empty bottle at Kotake's counter, and the mushroom she paid for stays   (stale-cursor-2)
    toilet   the toilet hand takes a title deed, the deed goes back on C, and a scrub still takes it                   (stale-cursor-4)
    keep     a mushroom put into an arrow slot is still there after the Song of Time                                  (stale-cursor-5)
    fairy    a fairy revives Link and no fairy is used up                                                            (stale-cursor-8)

    MM_ROM=/path/to/your/game.z64 python3 play_stale-cursor.py [kotake|toilet|keep|fairy] [--save]

Setting up writes memory (items, flags, time, place). After "start" there are only buttons, except the jumps marked "(written)" in the
printout, which stand in for walking to the next place. --save keeps the start states and button rows outside this repository."""
import subprocess
import sys

from more import EQUIPS, INFO, INV, SAVE, Lab2

NONE, BOTTLE, FAIRY, MUSHROOM = 0xFF, 0x12, 0x16, 0x23
BTN = {"CL": 1, "CD": 2, "CR": 3}
SAVING = "--save" in sys.argv


class Game(Lab2):
    def __init__(self):
        super().__init__(); self.pc = self.play_ptr + self.map.off("play.pauseCtx.state") - 0x1EC
    def slot(self, k): return self.u8(INV + k)
    def slots(self, a, b): return [self.slot(k) for k in range(a, b)]
    def c(self, b): return self.u8(EQUIPS + BTN[b]), self.u8(EQUIPS + 0x10 + BTN[b])                  # (item, slot) on a C button
    def rupees(self): return self.u16(INFO + 0x16) + self.s16(SAVE + 0x1018)
    def mode(self): return self.g("play.msgCtx.msgMode")
    def text(self): return self.g("play.msgCtx.currentTextId") if self.mode() else 0
    def taps(self, test, b="A", limit=600):
        for i in range(limit):
            if test(): return True
            self.play(b if i % 6 == 0 else "", 1)
        raise SystemExit("stuck at text %x, %s" % (self.text(), self.action()))
    def idle(self): return self.taps(lambda: self.action() == "Player_Action_Idle" and not self.mode(), limit=1500)

    # -- the pause menu
    def paused(self): return self.u16(self.pc + 0x1EC)                 # 6 = open, the cursor can move
    def open(self): self.play("START", 1); self.until(lambda: self.paused() == 6 and self.u16(self.pc + 0x200) == 0, 100); self.wait(3)
    def close(self): self.play("START", 1); self.until(lambda: self.paused() == 0, 100); self.wait(3)
    def cursor(self, slot):
        """Move the item cursor to a slot, one stick push at a time."""
        for _ in range(20):
            at, side = self.s16(self.pc + 0x238), self.s16(self.pc + 0x258)
            if side == 0 and at == slot: self.wait(3); return
            dx, dy = slot % 6 - at % 6, slot // 6 - at // 6
            if side: x, y = (-80 if side == 11 else 80), 0             # from a page arrow back on to the page
            else: x, y = ((80 if dx > 0 else -80), 0) if dx else (0, (-80 if dy > 0 else 80))
            self.play("", 1, x, y); self.wait(4)
    def park(self, slot): self.open(); self.cursor(slot); self.close()
    def equip(self, slot, b): self.open(); self.cursor(slot); self.play(b, 1); self.wait(15); self.close()
    def edge_push(self, b, n):
        """START, n updates later the stick straight up together with the C button."""
        self.play("START", 1); self.wait(n); self.play(b, 1, 0, 80); self.wait(14)
    def good_waits(self, b):
        """Which waits n put something on that C button (tried on a copy of the moment). The n differs from place to place."""
        s, log, good = self.save(), self.log, []
        for n in range(5, 16):
            self.load(s); old = self.c(b); self.edge_push(b, n)
            if self.c(b) != old: good.append(n)
        self.load(s); self.log = log
        return good


def sold_mushroom(L, b="CL"):
    """At Kotake's counter: talk, show the mushroom, up to her last text box."""
    L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(5); L.play(b, 1)
    L.taps(lambda: L.text() == 0x889 and L.mode() == 66); L.wait(8)


def kotake():
    L = Game()
    L.setup(day=1, clock="10:00", rupees=20, c=("MUSHROOM", "MASK_BUNNY", "BOMB"), flags={"53_08": 1, "12_08": 1},
            items={18: "MUSHROOM", 19: "NONE", 20: "NONE", 21: "NONE", 22: "NONE", 23: "NONE"})
    L.warp("MAGIC_HAGS_POTION_SHOP", 0)
    L.mark("stale-cursor-2" if SAVING else None)
    L.walk_to(-37, 20, near=10, limit=60); L.go(L.yaw_to(-37, -60), 5, mag=40); L.wait(3)
    sold_mushroom(L); last_box, log = L.save(), L.log
    print("kotake: last text box; the mushroom is in bottle slot 18, Moon's Tear in slot 5, rupees", L.rupees())

    def sale(press, at, hold="", n=60):                                # A closes the box, then one press `at` updates later
        L.load(last_box); L.play("A", 1)
        for i in range(1, n): L.play((hold + " " + press if i == at else hold).strip(), 1)
    out = {}
    sale("", 0); L.wait(20); out["control"] = L.slot(18), L.rupees()
    print("  control, nothing pressed          : slot 18 = %02X, rupees %d (the bottle is emptied, as it should be)" % out["control"])
    for hold in ("", "R"):
        good = []
        for at in range(1, 13):
            sale("START", at, hold, 25)
            if L.paused(): good.append(at)
        out["start " + hold] = good
        print("  START opens the menu on update    :", good, "after the A press", "(R held)" if hold else "")
    sale("CD", 6, n=80); out["mask"] = L.slot(18), L.c("CD"), L.g("player.currentMask"), L.rupees()
    print("  C-Down (Bunny Hood) on update 6   : slot 18 = %02X, C-Down now (item, slot) = %s, mask worn %d, rupees %d" % out["mask"])
    L.load(last_box); L.log = log; got = []
    for item_slot in (5, 10, 9):                                       # Moon's Tear, Magic Beans, Deku Nuts
        L.play("A", 1); L.wait(5); L.open(); L.cursor(item_slot); L.play("CL", 1); L.wait(15); L.close()
        L.idle(); L.wait(5); got.append((item_slot, L.slot(item_slot), L.slot(18), L.rupees()))
        print("  sale %d, slot %2d put on C-Left in the gap: slot %2d = %02X, slot 18 = %02X, rupees %d" % ((len(got), item_slot) + got[-1]))
        if len(got) < 3:
            L.equip(18, "CL"); L.wait(5); L.play("A", 1); sold_mushroom(L)
    out["sales"] = got
    if SAVING: L.export("stale-cursor-2")
    works = all(g[1] == BOTTLE and g[2] == MUSHROOM for g in got) and out["control"][0] == BOTTLE
    print("KOTAKE:", "WORKS" if works else "does not work", "- one mushroom sold %d times, %d items turned into bottles" % (len(got), sum(g[1] == BOTTLE for g in got)))
    return works, out


def toilet():
    import pathfind
    L = Game()
    L.setup(day=1, clock="00:30", rupees=20, c=("DEED_LAND", "OCARINA_OF_TIME", "MASK_BUNNY"), items={5: "DEED_LAND"},
            flags={"90_80": 0, "73_08": 0, "61_10": 0})
    L.warp("STOCK_POT_INN", 3); start = L.mark("stale-cursor-4" if SAVING else None); out = {}
    for trick in (True, False):
        L.load(start)
        if trick: L.park(5)
        pathfind.follow(L, pathfind.Floor("*YADOYA*").route(L.pos(), (80, 0, -90)))
        L.go(L.yaw_to(107, -90), 14, mag=50); L.wait(40)
        L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(3); L.play("CL", 1)               # "show me paper": the deed
        L.wait(100); L.idle(); L.wait(10)
        given = L.slot(5), L.c("CL"), L.u32(INV + 0x4C) >> 28
        if trick:
            good = L.good_waits("CL"); print("  waits after START that work:", good)
            if not good: break
            L.edge_push("CL", good[0]); L.close()
        else: L.open(); L.cursor(4); L.play("", 1, 80, 0); L.wait(4); L.play("CL", 1); L.wait(15); L.close()    # an ordinary try
        back = L.c("CL")
        if trick and SAVING: L.export("stale-cursor-4")
        L.clock(2, "10:00"); L.warp("SOUTHERN_SWAMP_POISONED", 1)                                     # (written): the walk to the swamp
        if trick: L.mark("stale-cursor-4-swamp" if SAVING else None)
        L.walk_to(150, 28, near=12, limit=80); L.wait(10)
        L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(3); L.play("CL", 1)
        L.taps(lambda: L.mode() == 0 or L.text() not in (0, 0xFF)); L.wait(60)
        shown = L.text() == 0x15E4 or L.g("play.msgCtx.currentTextId") == 0x15E4
        if shown: L.taps(lambda: L.slot(5) != NONE)
        L.taps(lambda: L.action() == "Player_Action_Idle" and not L.mode()) if shown else L.wait(1)
        if trick and SAVING: L.export("stale-cursor-4-swamp")
        out["trick" if trick else "control"] = given, back, shown, L.slot(5), L.c("CL")
        print("  toilet %-7s after the hand: slot 5 = %02X, C-Left = %s, pieces of heart %d; back on C-Left: %s; the scrub took it: %s; slot 5 now %02X, C-Left %s"
              % (("trick" if trick else "control",) + given + (back, shown, L.slot(5), L.c("CL"))))
    t, c = out.get("trick"), out.get("control")
    works = bool(t and c and t[0][0] == NONE and t[1] == (0x29, 5) and t[3] == 0x2A and c[1][0] == NONE and c[3] == NONE)
    print("TOILET:", "WORKS" if works else "does not work", "- one Land Title Deed gave the Piece of Heart and the Swamp Title Deed")
    return works, out


NOTES = {"D": "CD", "R": "CR", "A": "A"}


def song_of_time(L):
    L.play("CD", 1); L.wait(40)
    for n in "RADRAD": L.play(NOTES[n], 2); L.wait(3)
    L.wait(40); L.taps(lambda: L.u32(SAVE + 0x18) == 1 and L.scene() == "SCENE_CLOCKTOWER" and L.g("play.gameplayFrames") > 20, limit=1600)
    L.idle(); L.wait(20)


def keep():
    L = Game()
    L.setup(day=1, clock="10:00", c=("POTION_RED", "OCARINA_OF_TIME", "MASK_SCENTS"), flags={"53_08": 0},
            items={4: "NONE", 18: "POTION_RED", 19: "NONE", 20: "NONE", 21: "NONE", 22: "NONE", 23: "NONE"})
    L.w16(INFO + 6, 3)                                                 # not Link's very first Song of Time
    L.warp("GROTTOS", 4); start = L.mark("stale-cursor-5" if SAVING else None); out = {}
    for trick in (True, False):
        L.load(start)
        if trick: L.park(4)                                            # the empty Light Arrow slot
        L.play("CL", 1); L.wait(10); L.idle()                          # drink
        if trick:
            good = L.good_waits("CL"); print("  waits after START that work:", good)
            if not good: break
            L.edge_push("CL", good[0]); L.close()
        L.play("CR", 1); L.wait(20); L.idle()                          # Mask of Scents: the mushrooms show
        L.walk_to(2349, 79, near=14, limit=60, mag=40); L.wait(5); L.play("CL", 1); L.wait(30); L.idle(); L.wait(20)
        caught = L.slot(4), L.slot(18)
        L.play("CR", 1); L.wait(20); L.idle(); song_of_time(L)
        after = L.slot(4), L.slot(18), L.time()
        if trick and SAVING: L.export("stale-cursor-5")
        out["trick" if trick else "control"] = caught, after
        print("  keep %-7s caught: slot 4 = %02X, slot 18 = %02X; new cycle: slot 4 = %02X, slot 18 = %02X, %s" % (("trick" if trick else "control",) + caught + after))
        if trick:
            L.warp("MAGIC_HAGS_POTION_SHOP", 0); L.mark("stale-cursor-5-kotake" if SAVING else None)           # (written): the walk there
            L.equip(4, "CL"); L.walk_to(-37, 20, near=10, limit=60); L.go(L.yaw_to(-37, -60), 5, mag=40); L.wait(3)
            L.taps(lambda: L.text() == 0xFF and L.mode() == 66); L.wait(5); L.play("CL", 1); L.wait(40)
            L.taps(lambda: L.slot(4) != MUSHROOM); out["sold"] = L.flag("53_08"), L.slot(4)
            if SAVING: L.export("stale-cursor-5-kotake")
            print("  Kotake took last cycle's mushroom: %d, slot 4 is now %02X" % out["sold"])
    t, c = out.get("trick"), out.get("control")
    works = bool(t and c and t[1][0] == MUSHROOM and c[1][1] == BOTTLE and out["sold"] == (1, BOTTLE))
    print("KEEP:", "WORKS" if works else "does not work", "- the mushroom crossed the Song of Time in slot 4; in a bottle slot it was lost")
    return works, out


def warp_room(L, place, room, pos, yaw):
    """Set-up only: load an area with Link in a given room (the game's own 'come back here' record, no. 1)."""
    e, r = L.entr[place] << 9, SAVE + 0x3CB4 + 0x20
    for k in range(3): L.wf(r + 4 * k, pos[k])
    L.w16(r + 0xC, yaw & 0xFFFF); L.w16(r + 0xE, 0xDFF); L.w16(r + 0x10, e); L.w8(r + 0x12, room); L.w8(r + 0x13, 0xFF)
    L.w32(r + 0x14, 0); L.w32(r + 0x1C, 0)
    L.s("play.nextEntrance", e); L.w16(SAVE + 0x3F4A, 0xFFEF); L.w32(SAVE + 8, 0); L.w32(SAVE + 0x3CB0, 2)
    L.s("play.transitionType", 2); L.s("play.transitionTrigger", 20); old = L.g("play.gameplayFrames")
    L.until(lambda: L.u32(SAVE) == e and L.g("play.gameplayFrames") < old and L.g("play.transitionMode") == 0, 400); L.wait(40)


def fairy():
    L = Game()
    L.setup(day=1, clock="10:00", hearts=3, c=("BOTTLE", "OCARINA_OF_TIME", "BOMB"),
            items={4: "NONE", 18: "FAIRY", 19: "BOTTLE", 20: "NONE", 21: "NONE", 22: "NONE", 23: "NONE"})
    for f in range(4): L.w8(EQUIPS + 0x10 + 4 * f + 1, 19)
    warp_room(L, "BENEATH_THE_WELL", 11, (-150, 0, -2900), -0x8000)
    start = L.mark("stale-cursor-8" if SAVING else None); out = {}
    for trick in (True, False):
        L.load(start)
        if trick: L.park(4)
        L.walk_to(-150, -3790, near=15, limit=300); L.wait(10)
        def nearest():
            x, _, z = L.pos()
            return min((((p[0] - x) ** 2 + (p[2] - z) ** 2) ** .5, p) for _, a, n, p in L.actors("EN_ELF") if n == 6)
        for _ in range(15):                                            # the fairies of the pool
            d, p = nearest()
            if d < 45:
                L.play("CL", 1); L.wait(30); L.idle()
                if L.slot(19) == FAIRY: break
            L.go(L.yaw_to(p[0], p[2]), 2, mag=40); L.wait(2)
        if trick:
            good = L.good_waits("CL"); print("  waits after START that work:", good)
            if not good: break
            L.edge_push("CL", good[0]); L.close()
        L.wait(5); L.walk_to(-150, -3300, near=20, limit=300); L.wait(5); rows = [("start", L.slots(18, 20), L.slot(4), L.c("CL"))]
        for death in range(3 if trick else 2):                         # stand on bombs until the hearts are gone
            for _ in range(8):
                h = L.hearts(); L.play("CR", 1); L.wait(12); L.play("A", 1); L.wait(60)
                L.until(lambda: L.action() == "Player_Action_Idle" or L.hearts() > h, 260)
                if L.hearts() > h: break
            else: break
            L.wait(100); rows.append(("revived %d" % (death + 1), L.slots(18, 20), L.slot(4), L.c("CL")))
            if trick and death == 0 and SAVING: L.export("stale-cursor-8")
        out["trick" if trick else "control"] = rows
        for r in rows: print("  fairy %-7s %-9s bottles 18, 19 = %s, slot 4 = %02X, C-Left = %s" % ("trick" if trick else "control", r[0], ["%02X" % v for v in r[1]], r[2], r[3]))
    left = lambda r: r[1].count(FAIRY)
    t, c = out.get("trick"), out.get("control")
    works = bool(t and c and [left(r) for r in t] == [2, 2, 1, 0] and [left(r) for r in c] == [2, 1, 0])
    print("FAIRY:", "WORKS" if works else "does not work", "- two fairies gave %d revives with the trick, %d without" % (len(t or []) - 1, len(c or []) - 1))
    return works, out


if __name__ == "__main__":
    parts = {"kotake": kotake, "toilet": toilet, "keep": keep, "fairy": fairy}
    chosen = [p for p in parts if p in sys.argv[1:]]
    if chosen: parts[chosen[0]]()
    else:
        for p in parts: subprocess.run([sys.executable, __file__, p] + sys.argv[1:], check=True)          # one emulator per process
