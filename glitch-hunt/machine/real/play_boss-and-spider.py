"""Two finds from leads/boss-and-spider.md in the real game: the staring guard (Igos du Ikana) and the throwing spider man.

    MM_ROM=/path/to/game.z64 python3 play_boss-and-spider.py [guards|spider]          both without an argument
"""
import math
import subprocess
import sys

from more import Lab2

A0 = 0x809B20F0                                                          # En_Knight in the game's own address list
KNIGHT = {0x809B4ED8: "Stunned", 0x809B5058: "Recoil", 0x809B5ED0: "Staring", 0x809B52E8: "FallOver", 0x809B331C: "swing", 0x809B33F0: "swing",
          0x809B3618: "swing", 0x809B3834: "swing", 0x809B3958: "swing", 0x809B3B94: "swing"}


class Room(Lab2):
    def func(self, actor, off):
        row = 0x801AEFD0 + 0x20 * self.u16(actor)
        return self.u32(actor + off) - self.u32(row + 0x10) + self.u32(row + 8)

    # -- guards
    def enter_throne_room(self):
        self.setup(day=1, clock="12:00", hearts=16, b="SWORD_GILDED", c=("DEKU_NUT", "BOW", "BOMB"), shield=2)
        self.warp("IGOS_DU_IKANAS_LAIR", 0)
        self.walk_to(400, 2865, limit=60); self.go(0x4000, 5); self.play("A", 1); self.wait(40); self.walk_to(885, 2865, limit=100)
        for i in range(400):
            self.play("A", 1); self.wait(4)
            if i > 60 and self.g("player.csAction") == 0: break
        self.guards = [a[1] for a in self.actors("EN_KNIGHT") if a[2] == 35]

    def does(self, k): return KNIGHT.get(self.func(k, 0x420), "other")
    def at(self, k): return self.f32(k + 0x24), self.f32(k + 0x2C)
    def dist(self, k, o=None):
        x, z = self.at(k); p = self.g("player.actor.world.pos"); q = self.at(o) if o else (p[0], p[2])
        return math.hypot(x - q[0], z - q[1])
    def face(self, k): return self.yaw_to(*self.at(k))

    def nut(self):
        """Run at the nearest guard. When he swings and the other one is more than 110 units off, throw a nut at him."""
        for _ in range(300):
            a, b = sorted(self.guards, key=self.dist); d = self.dist(a)
            if self.does(a) == "swing" and 45 < d < 130 and self.dist(a, b) > 125 and self.dist(b) > 110: break
            if d > 110: self.go(self.face(a))
            elif d < 60: self.go(self.face(a) + 0x8000)
            else: self.go(self.face(a) + 0x4000, mag=50)
        self.go(self.face(a)); x, y = self.stick(self.face(a)); self.play("CL", 1, x, y)
        for _ in range(25):
            self.wait(1)
            if self.does(a) == "Stunned": return a, b
        return None

    def slash_after(self, a, press):
        """Step up to the blue guard and press B once, `press` updates after he turned blue."""
        for i in range(1, press):
            self.go(self.face(a), mag=80 if self.dist(a) > 62 else 20)
        x, y = self.stick(self.face(a), 30); self.play("B", 1, x, y)
        for i in range(12):
            if self.does(a) != "Stunned": return press + i
            self.wait(1)

    def cut_down(self, k, limit=700):
        t = 0
        while t < limit and self.does(k) != "FallOver":
            if self.dist(k) > 58: self.go(self.face(k)); t += 1
            else: x, y = self.stick(self.face(k), 40); self.play("B", 1, x, y); self.wait(7); t += 8
        return t

    def count(self, k, what, n):
        c = 0
        for _ in range(n): self.wait(1); c += self.does(k) == what
        return c


    # -- spider man
    def enter_spider_house(self):
        self.setup(day=1, clock="12:00", form="goron", hearts=16, c=("MASK_GORON", "BOW", "BOMB"))
        self.warp("SWAMP_SPIDER_HOUSE", 0); self.man = self.actors("EN_SSH")[0][1]

    def pounds(self, n):
        """Hold A to curl up, press B to pound, wait until he is stunned, wakes up and has finished spinning, pound again."""
        busy = lambda: self.s16(self.man + 0x52A) or self.s16(self.man + 0x522)                 # stun, spin
        for _ in range(n):
            self.play("A", 12); self.play("A B", 1)
            self.until(busy, 80, buttons="A"); self.until(lambda: not busy(), 400, buttons="A"); self.play("A", 2)
        self.wait(10)

    def push_size(self): return self.s16(self.man + 0x2F4 + 3 * 0x4C + 0x40)

    def mask_off(self):
        self.play("CL", 1)
        self.until(lambda: self.g("player.transformation") == 4 and self.action() == "Player_Action_Idle", 150); self.wait(5)

    def walk_up(self):
        """From the middle of the room straight at the cursed man; the biggest move in one update, and where it ended."""
        self.walk_to(0, 90, limit=60); best = (0, None, None)
        for _ in range(120):
            p = self.pos()
            if math.hypot(p[0] + 81, p[2] + 20) > 12: self.go(self.yaw_to(-81, -20))
            else: self.wait(1)
            if self.scene() != "SCENE_KINSTA1": break
            q = self.pos(); d = math.dist(p, q)
            if d > best[0]: best = (d, p, q)
        self.wait(60)
        return best


def spider():
    L = Room(); L.enter_spider_house(); start = L.mark("boss-and-spider-2"); out = {}
    for name, n in (("control, no pounds", 0), ("5 pounds", 5), ("20 pounds", 20), ("25 pounds", 25)):
        L.load(start); L.walk_to(110, 170, limit=100); L.pounds(n); size = L.push_size(); L.mask_off(); used = sum(r[3] for r in L.log)
        if n == 25: late = L.mark("boss-and-spider-2-end")
        d, p, q = L.walk_up(); out[n] = (d, L.scene())
        print("%-20s push size %3d after %3.0f s. Biggest move in one frame %3.0f units, %s to %s. Link ends in %s" % (name, size, used / 20, d, p, q, L.scene()))
    end = L.export("boss-and-spider-2-end")
    L.load(start); L.walk_to(110, 170, limit=100); L.pounds(25); L.mask_off(); L.walk_up(); L.export("boss-and-spider-2")
    ok = out[0][0] < 20 and out[5][0] < 20 and out[25][0] > 300 and out[25][1] != "SCENE_KINSTA1"
    print("VERDICT spider man:", "works. He throws Link out of the front door." if ok else "not as expected %s" % out)
    return ok


def guards():
    L = Room(); L.enter_throne_room(); L.wait(12); start = L.mark("boss-and-spider"); out = {}
    for name, press in (("glitch", 12), ("control, no slash", None), ("control, slash too late", 26)):
        L.load(start); r = L.nut()
        if not r: print(name, "nut missed"); continue
        a, b = r; hit = L.slash_after(a, press) if press else None
        if not press: L.wait(20)
        L.wait(40); stare = L.count(b, "Staring", 400); t = L.cut_down(b)
        out[name] = (stare, t)
        print("%-26s slash landed: %-5s other guard stares %5.1f of 20 s, then falls after %4.1f s of slashing. Hearts %.1f" % (name, hit, stare / 20, t / 20, L.hearts()))
        if name == "glitch": L.export("boss-and-spider")
    ok = out["glitch"][0] == 400 and all(v[0] < 40 for k, v in out.items() if k != "glitch")
    print("VERDICT guards:", "works" if ok else "not as expected %s" % out)
    return ok


if __name__ == "__main__":
    which = sys.argv[1:]
    if len(which) != 1:                                                  # one emulator per process
        sys.exit(max(subprocess.call([sys.executable, __file__, w]) for w in ("guards", "spider")))
    sys.exit(0 if {"guards": guards, "spider": spider}[which[0]]() else 1)
