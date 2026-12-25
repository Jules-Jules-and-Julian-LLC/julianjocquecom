#!/usr/bin/env python3
"""damage-overwrite-2 in the real game: the knights of Igos du Ikana, and Igos himself, finished off with a plain arrow and a bottle of bugs.
No Mirror Shield, no light, no burning curtains.

    MM_ROM=/path/to/your/game.z64 python3 play_damage-overwrite-2.py [--save] [--search]

Written into memory: day 1, 20 hearts with double defence, Gilded Sword, Hero's Shield, bow, three bottles of bugs, and the arrival at the door of the
throne room. The whole fight is buttons. --search looks for new fights instead of repeating the ones noted in PLAN. --save keeps start state and rows
outside this repository."""
import math, random, sys, time
from lab import EQUIPS, INFO
from more import Lab2

PLAN = [(41, 110, 10, 2, 6), (137, 130, 10, 2, 6), (978, 90, 10, 2, 4)]   # per opponent: seed, distance, updates held, updates between, shots
RHYTHM = [(8, 3), (10, 2), (9, 3)]                # updates the bow is held, updates between
FIRE_ON = 3                                     # the bottle goes on the third update after letting go of the last arrow
MUSHI = 0x17B


class G(Lab2):
    def moment(self): return self.save(), list(self.log)
    def back(self, m): self.load(m[0]); self.log = list(m[1])
    def hp(self, k): return (self.u8(k[1] + 0xB7) + 128) % 256 - 128
    def dead(self, k): return self.s16(k[1] + 0x156) > 100          # "cannot be hit" is set to 1000 when he is really finished
    def people(self): return [a for a in self.actors() if 'KNIGHT' in a[0] and self.u16(a[1] + 0x1C) in (0, 35)]
    def count(self, code): return sum(self.u16(a[1]) == code for a in self.actors())
    def spot(self, k): return self.f32(k[1] + 0x24), self.f32(k[1] + 0x2C)
    def toward(self, k):
        p, (x, z) = self.pos(), self.spot(k)
        return int(math.atan2(x - p[0], z - p[2]) * 32768 / math.pi), math.hypot(x - p[0], z - p[2])

    def free(self):
        """Free gaps in the actors' memory, from the front."""
        n, out = self.u32(0x801F5100), []
        while n:
            if self.u16(n + 2) and self.u32(n + 4) >= 0x280: out.append((n, self.u32(n + 4)))
            n = self.u32(n + 8)
        return out

    def scene(self, most=1500):
        """Press A through a scene until Link can move."""
        for i in range(most):
            self.play("A" if i % 10 == 0 else "", 1)
            if i > 40 and self.g("play.csCtx.state") == 0 and "CsAction" not in self.action(): return

    def knock_down(self, who, most=2500):
        """Plain sword fight until one of these lies on the floor."""
        for _ in range(most // 4):
            for k in who:
                if self.hp(k) <= 0: return k
            if self.hearts() <= 0: return None
            k = min(who, key=lambda a: self.toward(a)[1]); yaw, d = self.toward(k)
            if d > 75: self.go(yaw, 2, "", 60)
            else: self.go(yaw, 1, "", 30); self.play("B", 1); self.wait(6)

    def step_back(self, k, far):
        for _ in range(20):
            yaw, d = self.toward(k)
            if d >= far: break
            self.go((yaw + 0x10000) % 0x10000 - 0x8000, 2, "", 60)
        self.go(self.toward(k)[0], 2, "", 60); self.wait(2)

    def salvo(self, k, hold, gap, shots, button="CR"):
        """Quick arrows from the hip of the first person view, then R and the bottle. Returns (where the hit points, what stands there after the bottle)."""
        for i in range(shots):
            self.play("CL", hold if i else hold + 6)
            if i < shots - 1: self.play("", gap)
        for i in range(1, 6): self.play("R" if i == 1 else button if i == FIRE_ON and button else "", 1)
        kept = [self.u32(k[1] + 0x5D8 + 0x40 * j) for j in (0, 1) if self.u8(k[1] + 0x5CA + 0x40 * j) & 2]
        self.wait(78); word = ["%08X" % self.u32(p) for p in kept]; self.wait(70)
        return ["%08X" % p for p in kept], word

    def bugs_on_c_right(self, slot=20):
        """Pause menu: put the bottle from this slot on C-right."""
        self.play("START", 1)
        cur = lambda: (self.s16(self.pc + 0x238), self.s16(self.pc + 0x258))
        self.until(lambda: self.u16(self.pc + 0x1EC) == 6 and self.u16(self.pc + 0x200) == 0, 100)
        for _ in range(20):
            point, special = cur()
            if special == 0 and point == slot: break
            dx, dy = (-1, 0) if special == 11 else (1, 0) if special == 10 else (slot % 6 - point % 6, slot // 6 - point // 6)
            self.play("", 1, 80 * ((dx > 0) - (dx < 0)), 0 if dx else -80 if dy > 0 else 80); self.wait(4)
        self.play("CR", 1); self.wait(20); self.play("START", 1)
        self.until(lambda: self.u16(self.pc + 0x1EC) == 0, 100); self.wait(5)

    @property
    def pc(self): return self.play_ptr + self.map.off("play.pauseCtx.state") - 0x1EC


def opponent(L, n, name, targets, button):
    """Knock one of them down and finish him. Tries the noted fight, or searches."""
    start = L.moment(); rnd = random.Random(n); t0 = time.time()
    while time.time() - t0 < (60 if SEARCH else 20):
        plan = PLAN[n]; seed, far, *beat = plan if plan and not SEARCH else (rnd.randrange(999), rnd.choice((90, 110, 130)), None)
        L.back(start); L.wait(seed % 40); k = L.knock_down(targets())
        if not k: continue
        L.step_back(k, far); m = L.moment()
        need = 1 + sum(s // 0x288 for _, s in L.free()[:-1])        # arrows that fill the small gaps, and the one that counts
        for r in ([tuple(beat)] if plan and not SEARCH else [(*x, need + more) for more in (0, 1, 2) for x in RHYTHM]):
            L.back(m); kept, word = L.salvo(k, *r, button)
            if L.dead(k):
                print("%s: dead. %d quick arrows, hit kept at %s, there after the bugs %s. Link has %.1f hearts   plan %r" % (name, r[2], kept[0], word[0], L.hearts(), (seed, far) + r)); return k, m, r
    raise SystemExit(name + ": no luck")


def main(save):
    L = G(); L.setup(day=1, clock="10:00", hearts=20, c=("BOW", "BOTTLE", "BOTTLE"), b="SWORD_GILDED", items={18: "BUG", 19: "BUG", 20: "BUG"})
    for f in range(4):
        for c, slot in ((2, 18), (3, 19)): L.w8(EQUIPS + 4 * f + c, L.items["BUG"]); L.w8(EQUIPS + 0x10 + 4 * f + c, slot)
    L.w8(INFO + 0x1E, 1); L.warp("IGOS_DU_IKANAS_LAIR", 0); L.wait(20); L.mark("damage-overwrite-2" if save else None)
    L.walk_to(400, 2865, near=10, limit=80); L.go(0x4000, 3, "", 60)
    for i in range(60): L.play("A" if i % 4 == 0 else "", 1)
    L.go(0x4000, 60); L.scene()
    print("free gaps in the throne room:", ["%x" % s for _, s in L.free()], "(an arrow needs 288, the bugs' program 37F0)")
    knights = lambda: [a for a in L.people() if L.u16(a[1] + 0x1C) == 35 and a[1] not in gone]; gone = []
    k, m, r = opponent(L, 0, "First knight", knights, "CR"); done = L.moment()
    for name, shots, button, content in (("no bottle", r[2], "", 0), ("one arrow + bugs", 1, "CR", 0), ("spring water instead of bugs", r[2], "CR", "SPRING_WATER")):
        L.back(m)
        if content: [L.w8(EQUIPS + 4 * f + 3, L.items[content]) for f in range(4)]
        kept, word = L.salvo(k, r[0], r[1], shots, button); print("  control, %s: %s" % (name, "DEAD" if L.dead(k) else "gets up again"), word)
    L.back(done); gone.append(k[1])
    L.until(lambda: not L.count(MUSHI), 900, 5); print("bugs gone, their program is out of memory again")
    k, m, r = opponent(L, 1, "Second knight", knights, "CD"); L.scene(); L.bugs_on_c_right()
    k, m, r = opponent(L, 2, "Igos du Ikana", lambda: [a for a in L.people() if L.u16(a[1] + 0x1C) == 0], "CR")
    if save: L.export("damage-overwrite-2")
    seen = set()
    for i in range(1500):
        L.play("A" if i % 10 == 0 else "", 1); seen.add(L.g("play.msgCtx.currentTextId"))
        if 0x152D in seen: break
    print("closing scene of the fight, texts:", "%X to %X" % (min(t for t in seen if t > 0x1500), max(seen))); print("KNIGHTS AND IGOS WITHOUT LIGHT: WORKS")


SEARCH = "--search" in sys.argv
if __name__ == "__main__": main("--save" in sys.argv)
