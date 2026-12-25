"""leads/c144-0.md in the real game: blow up a Beamos while the hookshot is pulling Link to it.

    MM_ROM=/path/to/game.z64 python3 play_c144-0.py
"""
import sys

from more import EQUIPS, INV, Lab2

BASE = -295                                                              # the corridor floor in front of the boss door, Inverted Stone Tower Temple


class Tower(Lab2):
    def switches(self, *flags):
        a = self.play_ptr + self.map.off("play.actorCtx.actorLists") - 0x10 + 0x1B8
        for f in flags: self.w32(a + 4 * (f >> 5), self.u32(a + 4 * (f >> 5)) | 1 << (f & 31))

    def begin(self):
        """Written: items, three opened doors, and Link's place at two doors and in the corridor. The doors are walked through."""
        self.setup(day=1, clock="12:00", hearts=8, c=("HOOKSHOT", "BOMBCHU", "BOMB"))
        for _ in range(2): self.warp("STONE_TOWER_TEMPLE_INVERTED", 0); self.switches(0x34, 0x25, 0x3E)
        for z in (-735, -1815): self.place(0, 62, z, -0x8000, 10); self.play("A", 1); self.wait(120)
        self.beamos = self.actors("EN_VM")[0][1]
        self.stand(-2845)

    def stand(self, z): self.place(0, BASE + 2, z, 0, 20); self.wait(20)

    def watch(self, n=70, hold="Z"):
        """Highest point of Link's feet above the floor, and where."""
        top, at = 0, None
        for _ in range(n):
            self.play(hold, 1); p = self.pos()
            if p[1] - BASE > top: top, at = p[1] - BASE, p
        return top, at

    def bombchu(self, fire, chu=True):
        """Z held. Bombchu out, A sends it off, hookshot out 12 updates later, fired `fire` updates after A."""
        self.play("Z", 10)
        if chu: self.play("Z CD", 1); self.play("Z", 14); self.play("Z A", 1)
        else: self.play("Z", 16)
        self.play("Z", 11); self.play("Z CL", 1); self.play("Z", fire - 13); self.play("Z CL", 1)
        return self.watch()

    def bomb(self, fire, bomb=True):
        """Put a bomb down in front of the Beamos, run back 200 units, turn, aim a little up, fire `fire` updates after the bomb came out."""
        t0 = sum(r[3] for r in self.log); used = lambda: sum(r[3] for r in self.log) - t0
        if bomb: self.play("CR", 1); self.wait(9); self.play("A", 1)
        else: self.wait(11)
        self.wait(6)
        while self.pos()[2] > -2525: self.go(-0x8000)
        self.go(0, 2, mag=70); self.wait(2); self.play("CL", 1); self.wait(fire - 3 - used()); self.play("", 3, 0, -60); self.play("CL", 1)
        return self.watch(hold="")


def main():
    L = Tower(); L.begin(); start = L.mark("c144-0"); ok = []

    def show(name, r): print("%-46s feet at most %3.0f above the floor%s. Ends at height %.0f, hearts %.1f" % (name, r[0], " at z %.0f" % r[1][2] if r[1] else "", L.pos()[1] - BASE, L.hearts()))
    r = L.bombchu(26, chu=False); show("control, no Bombchu:", r); ok.append(r[0] < 20)
    L.load(start); r = L.bombchu(34); show("control, fired too late:", r); ok.append(r[0] < 20)
    L.load(start); L.log = []; r = L.bombchu(25); show("Bombchu, hookshot 1.25 s after A:", r); L.export("c144-0"); ok.append(r[0] > 140)

    L.load(start); stone = L.item("MASK_STONE"); slot = [L.u8(INV + j) for j in range(48)].index(stone)
    for f in range(4): L.w8(EQUIPS + 4 * f + 2, stone); L.w8(EQUIPS + 0x10 + 4 * f + 2, slot)
    L.wait(5); L.play("CD", 1); L.wait(40); L.stand(-2425); near = L.mark("c144-0-bomb")
    r = L.bomb(63, bomb=False); show("control, no bomb, aimed a little up:", r); ok.append(r[0] < 100)
    L.load(near); L.log = []; r = L.bomb(63); show("bomb, Stone Mask, aimed a little up:", r); L.export("c144-0-bomb"); ok.append(r[0] > 180)
    print("VERDICT:", "works" if all(ok) else "not as expected %s" % ok)
    return all(ok)


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
