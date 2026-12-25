#!/usr/bin/env python3
"""c116-0 in the real game: Deku Playground, all six rupees taken before the game is paid for, so it is won the moment it starts.

    MM_ROM=/path/to/your/game.z64 python3 play_c116-0.py [--save] [--solve]

Written into memory: day 2, 10:00, Deku Link, 50 rupees, and the arrival in the playground. From there on it is all buttons.
The way in: the scrub stands on the launch flower and pushes Link off it. Walking backwards with Z held (9 units per update instead of 6)
gets him one step on to the corner of the flower, and an A press with the stick let go on that update makes him dive in.
HOPS are launches found with --solve (which works them out again from the lifts' own movement; takes minutes): updates in the flower, updates in the
air until A is pressed, direction. --save keeps the start state and rows outside this repository."""
import math
import sys

from lab import INFO, SAVE
from more import Lab2

FLOWER = (-90, 901)
HOPS = [(48, 107, 32005), (66, 73, -27780), (110, 94, 29474), (163, 70, 30793), (122, 93, -25491), (56, 82, 13819)]
RUPEE, LIFT = 0x1D2, 0x1CD
IN = "Player_Action_93"


class G(Lab2):
    def text(self): return self.g("play.msgCtx.currentTextId") if self.mode() else 0
    def mode(self): return self.g("play.msgCtx.msgMode")
    def rupees(self): return self.u16(INFO + 0x16) + self.s16(SAVE + 0x1018)
    def timer(self): return self.u32(SAVE + 0x3DE0 + 8 * 4 + 4) / 100
    def record(self, day): return self.u32(INFO + 0xE48 + 4 * (day - 1)) / 100
    def lifts(self): return {a[1]: tuple(self.f32(a[1] + 0x24 + 4 * i) for i in range(3)) for a in self.actors() if self.u16(a[1]) == LIFT}
    def left(self):
        """Lifts that still carry their rupee."""
        r = [a[3] for a in self.actors() if self.u16(a[1]) == RUPEE]
        return [k for k, p in self.lifts().items() if any(math.hypot(p[0] - q[0], p[2] - q[2]) < 25 and -10 < q[1] - p[1] < 40 for q in r)]
    def back(self, s): self.load(s[0]); self.log[:] = s[1]
    def moment(self): return self.save(), list(self.log)


def dive(L):
    """Backwards on to the corner of the flower under the scrub, stick let go + A on the one update that counts."""
    L.walk_to(20, 1000, near=3); aim = (FLOWER[0] + 10, FLOWER[1] + 10)
    L.go(L.yaw_to(*aim) + 0x8000, 3, "", 40); L.play("Z", 4)
    for i in range(30):
        s = L.moment(); L.go(L.yaw_to(*aim), 1, "Z A", 0)
        if L.action() == IN: return i
        L.back(s); L.go(L.yaw_to(*aim), 1, "Z", 80)
    return None


def hop(L, wait, air, yaw):
    L.play("A", wait); L.go(yaw, air)
    for _ in range(60):
        L.play("A", 1)
        if L.action() == IN: L.play("A", 3); return True
        if L.action() not in ("Player_Action_25", "Player_Action_94"): return False
    return False


def solve(L, memo):
    """One more hop to a lift that still has its rupee. The lifts' way is read by letting the game run on a copy of the moment."""
    s = L.moment(); tab = [L.lifts()]
    for _ in range(420): L.wait(1); tab.append(L.lifts())
    L.back(s); x, y, z = L.pos(); cur = next((k for k, p in tab[0].items() if math.hypot(p[0] - x, p[2] - z) < 30 and abs(p[1] + 13 - y) < 25), None)
    if bool(cur) not in memo:                                      # how far does he come, by the update of the A press
        yaw = L.yaw_to(0, 50 if cur else 450); L.play("A", 45); L.go(yaw, 1); x0, _, z0 = L.pos(); keep = {}; res = []
        for i in range(1, 130):
            if i >= 24: keep[i] = L.save()
            L.go(yaw, 1)
        for k, q in keep.items():
            L.load(q); u = k
            while u < k + 60 and L.pos()[1] > -37: L.play("A", 1); u += 1
            dx, dz = L.pos()[0] - x0, L.pos()[2] - z0; res.append((k, u, math.hypot(dx, dz), math.atan2(dx, dz) - yaw * math.pi / 0x8000))
        memo[bool(cur)] = res; L.back(s)
    if not cur: L.play("A", 45); x, _, z = L.pos(); L.back(s)
    out = []; todo = L.left()
    for w in range(45, 250):
        x0, z0 = (tab[w][cur][0], tab[w][cur][2]) if cur else (x, z)
        for k, u, d, a in memo[bool(cur)]:
            if w + u >= len(tab): continue
            for lift in todo:
                p = tab[w + u][lift]; e = abs(math.hypot(p[0] - x0, p[2] - z0) - d)
                if lift != cur and e < 9: out.append((w + u + 3 * e, w, k, int((math.atan2(p[0] - x0, p[2] - z0) - a) * 0x8000 / math.pi), lift))
    pick, seen = [], {}
    for q in sorted(out):                                         # not forty times nearly the same throw
        g = (q[4], q[1] // 6); seen[g] = seen.get(g, 0) + 1
        if seen[g] <= 3: pick.append(q[1:4])
    return s, pick


def talk(L, stop, limit=1200):
    for i in range(limit):
        if stop(): return True
        L.play("A" if L.mode() and i % 6 == 0 else "", 1)
    return False


def pay_and_start(L, side=1):
    """Talk to the scrub, pay 10, listen, and launch from his flower."""
    L.walk_to(side * 50, 965, near=10); L.wait(80); L.walk_to(side * 85, 940, near=8, limit=20); L.play("A", 2); L.wait(3)
    if not talk(L, lambda: L.text() == 0x27FA): raise SystemExit("no game started: text %x" % L.text())
    talk(L, lambda: not L.mode()); L.wait(20); L.play("A", 40); L.wait(4)


def main(save, find):
    L = G(); L.setup(day=2, clock="10:00", form="deku", rupees=50); L.warp("DEKU_SCRUB_PLAYGROUND", 1); start = L.mark("c116-0" if save else None)
    # control 1: walk up forwards and press A at every moment of the way
    L.walk_to(-20, 1000, near=3); got = 0
    for i in range(40):
        s = L.moment(); L.play("A", 1); got += L.action() == IN; L.back(s); L.go(L.yaw_to(FLOWER[0] + 10, FLOWER[1] + 10), 1)
    print("control 1, walking on to the scrub's flower forwards: A pressed at 40 moments, dived in %d times" % got)
    # control 2: pay and launch with nothing taken before
    L.load(start); pay_and_start(L); L.wait(100); c2 = L.mode() == 0 and L.timer() > 0
    print("control 2, paid and launched normally: rupees left on the lifts %d, clock %.2f s, %s" % (len(L.left()), L.timer(), "game runs on" if c2 else "?"))

    L.load(start); i = dive(L); print("backwards with Z, A on update %s: %s at %s, before paying" % (i, L.action(), L.pos()))
    if i is None: raise SystemExit("he did not get into the flower")
    hops = [] if find else HOPS
    for h in hops:
        if not hop(L, *h): raise SystemExit("a hop missed: %s" % (h,))
        print("  on a lift at", L.pos(), "- rupees in the purse", L.rupees(), "- left on the lifts", len(L.left()))
    memo = {}
    while find and L.left():
        s, sols = solve(L, memo)
        for q in sols:
            if hop(L, *q): print("  hop", q, "left", len(L.left()), flush=True); hops.append(q); break
            L.back(s)
        else: raise SystemExit("no hop found")
    if find: print("HOPS =", hops)
    L.play("A", 45); L.wait(140); L.walk_to(-210, 600, near=20, limit=400); L.walk_to(-210, 1000, near=20, limit=200)      # down, and up the ramp
    L.walk_to(-20, 1000, near=10); purse = L.rupees(); print("back on the ledge at %s with %d rupees, nothing paid yet" % (L.pos(), purse))
    pay_and_start(L); u = 0
    while not L.mode() and u < 200: L.wait(1); u += 1
    print("paid, launched: the game ends after %d updates, text %x" % (u, L.text()))
    talk(L, lambda: L.text() == 0x27F3); prize = L.rupees() - purse + 10; talk(L, lambda: not L.mode()); L.wait(20)
    print("prize %d rupees; record of the day now %.2f s" % (prize, L.record(2)))
    ok = got == 0 and c2 and u < 30 and prize == 50
    print("PLAYGROUND WON BEFORE IT STARTS:", "WORKS" if ok else "does not work")
    if save: L.export("c116-0")


if __name__ == "__main__": main("--save" in sys.argv, "--solve" in sys.argv)
