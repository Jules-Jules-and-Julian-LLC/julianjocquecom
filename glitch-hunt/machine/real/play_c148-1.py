"""leads/c148-1.md in the real game: lift Mikau in the shallows of Great Bay and put him down somewhere else.

    MM_ROM=/path/to/game.z64 python3 play_c148-1.py
"""
import math
import sys

from lab import INV, ITEM_SLOTS
from more import Lab2

STEP = {0x80B95128: "adrift", 0x80B94E34: "adrift", 0x80B94D0C: "talk", 0x80B94C5C: "stands up", 0x80B94A00: "staggers", 0x80B948A8: "end of walk"}


class Bay(Lab2):
    def begin(self, day=1):
        """Written: items without the Zora Mask, the warp, and Link's place in the water beside Mikau. Then buttons: first talk, swim behind him."""
        self.setup(day=day, clock="09:00", hearts=8, c=("BOW", "BOMB", "DEKU_NUT")); self.w8(INV + ITEM_SLOTS.index("MASK_ZORA"), 0xFF)
        self.warp("GREAT_BAY_COAST", 0); self.zora = self.actors("EN_ZOG")[0][1]
        self.until(lambda: self.g("player.csAction") == 0, 400)
        x, z = self.at(); self.place(x + 90, -20, z, -0x4000, 20)
        for _ in range(80):
            self.play("A", 1); self.wait(3)
            if self.func(self.zora, 0x328) == "func_80B94E34" or self.code() == 0x80B94E34: break
        self.wait(30)
        for back, side in ((-60, -110), (60, -110), (150, -40), (150, 0)): self.walk_to(*self.round(back, side), limit=150, near=20)

    def code(self):
        row = 0x801AEFD0 + 0x20 * self.u16(self.zora)
        return self.u32(self.zora + 0x328) - self.u32(row + 0x10) + self.u32(row + 8)
    def does(self): return STEP.get(self.code(), "?")
    def at(self): return self.f32(self.zora + 0x24), self.f32(self.zora + 0x2C)
    def height(self): return self.f32(self.zora + 0x28)
    def frozen(self): return self.g("player.csAction") != 0
    def yaw(self): return self.s16(self.zora + 0x32) * math.pi / 32768
    def far(self): p = self.pos(); x, z = self.at(); return math.hypot(p[0] - x, p[2] - z)
    def round(self, back, side):
        x, z = self.at(); y = self.yaw()
        return x - math.sin(y) * back + math.cos(y) * side, z - math.cos(y) * back - math.sin(y) * side
    def beside(self, deg, r):
        x, z = self.at(); y = self.yaw() + math.pi - math.radians(deg)
        return x + math.sin(y) * r, z + math.cos(y) * r

    def push(self, until):
        for _ in range(1500):
            y = self.yaw_to(*self.at()) if self.far() > 30 else self.s16(self.zora + 0x32)
            x, z = self.stick(y, 80); self.play("A", 1, x, z)
            if until() or self.does() != "adrift": return

    def lift(self, deg=75):
        """Walk round to his left side and press A once."""
        self.wait(10); self.walk_to(*self.beside(40, 75), limit=60, near=12); self.walk_to(*self.beside(deg, 75), limit=60, near=8)
        self.walk_to(*self.beside(deg, 50), limit=25, near=8, mag=50); self.go(self.yaw_to(*self.at()), 2, mag=20); self.wait(6)
        self.play("A", 1)
        return self.until(lambda: self.g("player.heldActor") == self.zora, 30)

    def carry(self, x, z):
        self.wait(24)                                                     # Link slides on his own
        for _ in range(150):
            p = self.pos()
            if math.hypot(x - p[0], z - p[2]) < 14: break
            self.go(self.yaw_to(x, z))

    def used(self): return sum(r[3] for r in self.log)

    def wait_for_link(self, limit):
        self.wait(20)
        for _ in range(limit):
            self.wait(1)
            if self.does() == "end of walk" and not self.frozen(): return True
        return False


def main():
    L = Bay(); L.begin(); start = L.mark("c148-1"); ok = []

    L.push(lambda: False); back = L.wait_for_link(1000); normal = L.used()
    print("control, normal push:      Mikau collapses at (%.0f, %.0f), Link free again after %d updates (%.1f s)" % (*L.at(), normal, normal / 20)); ok.append(back)

    def lifted():
        L.load(start); L.log = []; L.push(lambda: L.at()[0] > -760); return L.lift()

    held = lifted(); L.carry(-540, 4760); L.go(L.yaw_to(-376, 4793), 3, mag=30); L.wait(4); L.play("B", 1); back = L.wait_for_link(1000); short = L.used()
    print("carried up the beach:      lifted %s, Mikau at (%.0f, %.0f), Link free again after %d updates, %.1f s earlier" % (bool(held), *L.at(), short, (normal - short) / 20))
    L.export("c148-1"); ok += [held, back, short < normal - 60]

    held = lifted(); L.carry(-480, 4760); L.wait(5); L.go(-0x4000, 10, mag=30); hand = L.pos(); L.play("B", 1); L.wait(100)
    print("dropped higher, to sea:    lifted %s, Link at %s, Mikau %.0f units away at height %.0f, beach there is 80. Link free: %s" % (bool(held), hand, L.far(), L.height(), not L.frozen()))
    L.export("c148-1-sand"); ok += [held, not L.frozen(), L.height() < 0, L.does() == "adrift"]

    held = lifted(); L.carry(-580, 4700); L.go(L.yaw_to(-376, 4793), 3, mag=30); L.wait(4); L.play("B", 1); L.wait(1200); t = L.time()
    print("used up, dropped low:      lifted %s, 60 s later Link frozen: %s, Mikau %s at height %.0f" % (bool(held), L.frozen(), L.does(), L.height()))
    L.export("c148-1-lock"); ok += [held, L.frozen(), L.height() < -500]

    print("VERDICT:", "works. Lifting, the shortcut, the vanishing and the lock-up all happen." if all(ok) else "not as expected %s" % ok)
    return all(ok)


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
