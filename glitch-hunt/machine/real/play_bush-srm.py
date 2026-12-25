"""Link's hands close on a flowerpot that the game has already deleted. Real game, buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_bush-srm.py          the glitch and its crash, then three controls

Mountain Village in spring. The two flowerpots beside the smithy door stand there by day only. At 18:00 the game shows the sky
and deletes them. Bow in hand, A at the pot, and R held through that scene: the pick-up waits as long as R is held."""
import sys

from more import Lab2

ARENA = 0x801F5100                                                       # the game's own list of memory blocks starts here
FLAGS = {"59_04": 1, "31_04": 1, "15_20": 1}                             # first visits done
TO_PLANE = [(200, 480), (440, 480), (680, 480), (920, 480), (1000, 480), (1240, 240), (1480, 0)]
ACROSS = [(1460, 80), (1540, 40), (1620, -10), (1700, -40), (1880, -40)]  # 1693 is the black opening
BACK = [(1760, -60), (1690, -30), (1600, 20), (1500, 120), (1440, 200)]


class Pot(Lab2):
    def held(self): return self.g("player.heldActor")
    def rooms(self): return self.g("play.roomCtx.curRoom.num"), self.g("play.roomCtx.prevRoom.num")
    def alive(self, pot): return pot in [a[1] for a in self.actors("OBJ_FLOWERPOT")]

    def start(self):
        self.setup(day=1, clock="17:50", c=("BOW", "OCARINA_OF_TIME", "BOMB"), flags=FLAGS)
        self.warp("MOUNTAIN_VILLAGE_SPRING", 0, settle=30); self.clock(1, "17:55")
        self.place(87, 75, 765, None, settle=5)
        pot = [a[1] for a in self.actors("OBJ_FLOWERPOT") if abs(a[3][2] - 720) < 1][0]
        for _ in range(40):
            if self.g("player.interactRangeActor") == pot and self.f32(pot + 0x98) < 32: break
            self.go(self.yaw_to(87, 720), 1, mag=40)
        self.wait(4); return pot

    def pick_up(self, r="R"):
        """Bow out, Z, R, A at the pot, then hold until the evening scene is over. With r="" R is left out."""
        self.play("CL", 1); self.wait(20); self.play("Z", 5); self.play(("Z " + r).strip(), 10); self.play(("Z " + r + " A").replace("  ", " "), 1)
        z = ("Z " + r).strip(); early = 0
        while self.time()[6:] < "18:00": self.play(z, 1); early = early or self.held()
        self.play(z, 3)
        while self.g("player.stateFlags1") & 0x200: self.play(z, 1)      # the sky scene, about 3 seconds
        self.play(z, 4); self.wait(17); return early

    def walk(self, pts, near=30):
        """Run along these spots; stops when the game has crashed."""
        for x, z in pts:
            for _ in range(90):
                if self.crashed(): return False
                px, _, pz = self.pos()
                if (px - x) ** 2 + (pz - z) ** 2 < near * near: break
                self.go(self.yaw_to(x, z), 1)
        return not self.crashed()

    def off_platform(self):
        for _ in range(45): self.go(int(150 / 360 * 65536), 1)

    def chain(self):
        """Follow the game's list of memory blocks: 'ok', or the wrong address it leads to."""
        n = self.u32(ARENA)
        while n:
            if not 0x80000000 <= n < 0x80800000 or self.u16(n) != 0x7373: return hex(n)
            n = self.u32(n + 8)
        return "ok"

    def tour(self):
        """Off the platform, east through the black opening, and back."""
        self.off_platform(); self.walk(TO_PLANE); self.walk(ACROSS); far = self.rooms(), self.chain(), self.held()
        if self.walk(BACK): self.wait(40)
        return far


def main():
    L = Pot(); pot = L.start(); start = L.mark("bush-srm"); L.line("start, at the flowerpot")
    # 1. the glitch
    L.pick_up(); got = L.held() == pot and not L.alive(pot); L.line("after 18:00, R let go")
    print("  Link holds", hex(L.held()), " pot still exists:", L.alive(pot))
    a = L.g("player.actor.world.pos"), [round(L.f32(pot + o)) for o in (0x24, 0x28, 0x2C)]; ghost = L.save(); log = list(L.log)
    L.go(0x3000, 8, mag=50); b = [round(L.f32(pot + o)) for o in (0x24, 0x28, 0x2C)]
    print("  the freed memory follows his hands:", a[1], "->", b); follows = a[1] != b
    # 2. the same, held through two area changes
    L.load(ghost); L.log = log; far = L.tour(); crash = L.crashed()
    print("  in the next area", far[0], "block list leads to", far[1], " still held:", far[2] == pot)
    print("  on the way back:", crash or "no crash"); L.export("bush-srm")
    # 3. controls
    out = {}
    L.load(start); early = L.pick_up(r=""); print("control, no R: lifted before 18:00:", early == pot, " held after:", hex(L.held()))
    clean = early == pot and not L.held(); f = L.tour(); out["no R"] = f[1], L.crashed(), L.rooms()
    L.load(start); L.wait(5); L.until(lambda: L.time()[6:] >= "18:03", 400); f = L.tour(); out["never touched"] = f[1], L.crashed(), L.rooms()
    L.load(ghost); L.play("A", 1); L.wait(25); thrown = not L.held(); f = L.tour(); out["glitch, then thrown"] = f[1], L.crashed(), L.rooms()
    for k, v in out.items(): print("control, same walk,", k + ": block list", v[0], " crash", v[1], " rooms", v[2])
    safe = all(v[0] == "ok" and not v[1] for v in out.values()) and thrown
    ok = got and follows and clean and safe and bool(crash)
    print("VERDICT:", "works. Link holds a deleted pot, his hand writes into freed memory, and carrying it through two area changes crashes the game." if ok else
          "not as expected: held=%s follows=%s crash=%s clean=%s safe=%s" % (got, follows, crash, clean, safe))
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
