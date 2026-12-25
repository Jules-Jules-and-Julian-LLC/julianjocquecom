"""Link's hands close on a flowerpot that the game has already deleted, and what that can do. Real game, buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_bush-srm.py            everything below, under a minute
    ... play_bush-srm.py crash | statue                           only one part

Mountain Village in spring. The two flowerpots beside the smithy door stand there by day only. At 18:00 the game shows the sky
and deletes them. Bow in hand, A at the pot, and R held until that scene: the pick-up waits as long as R is held.
crash:   carry "nothing" through the black opening to the next area and back. Three controls.
statue:  bring the memory into a certain order first (three trips, one red rupee taken, one bush cut). Then the way Link faces changes the
         owl statue's program. Facing three exact directions turns it into another statue: save here, wake up at Zora Cape. One control.
         The exact directions come from a small search over stick positions with savestates (aim). Nobody hits them by hand."""
import importlib
import math
import random
import sys

from more import EQUIPS, OVERLAYS, Lab2
from lab import STATE
Files = importlib.import_module("play_new-file-rupees").Files            # title screen and file menu

ARENA = 0x801F5100                                                       # the game's own list of memory blocks starts here
OWL_ID = 0x801EF67E                                                      # save.owlWarpId: where this save wakes up
FLAGS = {"59_04": 1, "31_04": 1, "15_20": 1, "33_80": 1}                 # first visits done; Snowhead Temple cleared, so it is spring
FROM_ENTRY = [(-620, 940), (-500, 900), (-380, 885), (-260, 880), (-140, 760), (-20, 740), (100, 660), (220, 580), (580, 560), (940, 560),
              (1060, 520), (1180, 400), (1300, 280), (1480, 60)]
TO_PLANE = [(200, 480), (440, 480), (680, 480), (920, 480), (1000, 480), (1240, 240), (1480, 0)]
ACROSS = [(1460, 80), (1540, 40), (1620, -10), (1700, -40), (1880, -40)]  # 1693 is the black opening
BACK = [(1760, -60), (1690, -30), (1600, 20), (1500, 120), (1440, 200)]
TO_BUSHES = [(700, 180), (580, 220), (480, 330), (400, 402)]
TO_BOULDER = [(340, 470), (220, 580), (180, 690), (100, 770)]            # the red rupee lies in this boulder
TO_POT = [(-60, 715, 25), (-150, 740, 20), (-150, 800, 20), (60, 805, 14), (86, 760, 8), (88, 750, 5)]
STATUE = [(1320, 190), (320, 195), (0, 200), (-120, 215), (-250, 258), (-340, 305), (-400, 335), (-480, 360), (-560, 322), (-590, 220),
          (-600, 120), (-560, -60), (-545, -140)]
STICK = [(math.atan2(-x, y) * 0x8000 / math.pi, x, y) for x in range(-75, 76) for y in range(-75, 76) if 30 <= math.hypot(x, y) <= 80]
TO_BUSH = [(180, 650), (260, 480)]


class Pot(Lab2, Files):
    def held(self): return self.g("player.heldActor")
    def face(self): return self.g("player.actor.shape.rot")[1]
    def rooms(self): return self.g("play.roomCtx.curRoom.num"), self.g("play.roomCtx.prevRoom.num")
    def alive(self, pot): return pot in [a[1] for a in self.actors("OBJ_FLOWERPOT")]
    def keep(self): return self.save(), [list(r) for r in self.log]
    def back(self, s): self.load(s[0]); self.log = [list(r) for r in s[1]]

    def arrive(self, clock, day=1):
        self.setup(day=day, clock=clock, c=("BOW", "MASK_GORON", "BOMB"), flags=FLAGS, owls=0x18)    # statues: Mountain Village, Clock Town
        for form in (1, 2): self.w8(EQUIPS + 4 * form, self.item("SWORD_KOKIRI"))                  # as in every real save: B punches
        self.warp("MOUNTAIN_VILLAGE_SPRING", 0, settle=30)

    # -- the glitch
    def at_pot(self):
        pot = [a[1] for a in self.actors("OBJ_FLOWERPOT") if abs(a[3][2] - 720) < 1][0]
        for _ in range(40):
            if self.g("player.interactRangeActor") == pot and self.f32(pot + 0x98) < 32: break
            self.go(self.yaw_to(87, 720), 1, mag=40)
        self.wait(4); return pot

    def pick_up(self, r="R"):
        """Bow out, Z, R, A at the pot, then hold until the evening scene is over. With r="" R is left out."""
        z = ("Z " + r).strip(); early = 0
        self.play("CL", 1); self.wait(20); self.play("Z", 5); self.play(z, 10); self.play(z + " A", 1)
        while self.time()[6:] < "18:00": self.play(z, 1); early = early or self.held()
        self.play(z, 3)
        while self.g("player.stateFlags1") & 0x200: self.play(z, 1)      # the sky scene, about 3 seconds
        self.play(z, 4); self.wait(17); return early

    # -- walking
    def walk(self, pts, near=30, buttons=""):
        """Run along these spots; stops when the game has crashed."""
        for x, z in pts:
            for _ in range(260):
                if self.crashed(): return False
                px, _, pz = self.pos()
                if math.hypot(px - x, pz - z) < near: break
                self.go(self.yaw_to(x, z), 1, buttons=buttons)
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

    # -- the statue
    def mask(self):
        old = self.g("player.transformation"); self.play("CD", 1)
        self.until(lambda: self.g("player.transformation") != old, 300); self.until(lambda: self.action() == "Player_Action_Idle", 300)

    def red_rupee(self):
        """As Goron: two punches at the boulder, take the rupee, back to human."""
        self.walk(TO_BOULDER, near=12); self.mask()
        here = lambda: [a[1] for a in self.actors("OBJ_HAMISHI") if abs(a[3][0] - 79) < 2]
        for _ in range(8):
            if not here(): break
            if self.f32(here()[0] + 0x98) > 75: self.walk_to(79, 805, near=70, limit=20)
            self.go(self.yaw_to(79, 805), 2, mag=30); self.play("B", 1); self.wait(16)
        self.wait(10); self.walk_to(79, 807, near=8, limit=60); self.wait(23); self.mask()

    def cut(self, n):
        for _ in range(n):
            x, _, z = self.pos(); b = min((a[3] for a in self.actors("EN_KUSA")), key=lambda p: math.hypot(p[0] - x, p[2] - z))
            self.walk_to(b[0], b[2], near=38, limit=40); self.go(self.yaw_to(b[0], b[2]), 2, mag=30); self.play("B", 1); self.wait(12)

    def order(self, trips=3):
        """Three trips (four on the last day) to the next area and back, the red rupee, one bush, up the stairs to the pot. Leaves the statue's program 0x200 below it."""
        self.walk(FROM_ENTRY)
        for _ in range(trips): self.walk(ACROSS); self.walk(BACK)
        self.walk(TO_BUSHES); self.red_rupee(); self.walk(TO_BUSH); self.cut(1); self.walk([(160, 560), (100, 640)])
        for x, z, n in TO_POT: self.walk_to(x, z, near=n, limit=80, mag=80 if n > 10 else 45)
        return self.at_pot()

    def program(self):
        """Where the statue's program was loaded."""
        i = [k for k, n in self.map._names["actor"].items() if n == "ACTOR_OBJ_WARPSTONE"][0]; return self.u32(OVERLAYS + 0x20 * i + 0x10)

    def statue(self): return self.actors("OBJ_WARPSTONE")[0][1]

    def aim(self, target, ok, seed, limit=1500, near=False):
        """One push of the stick that turns Link to exactly `target` (65536 = full circle), then Z to lock it. Tries many pushes."""
        rng, s, n = random.Random(seed), self.keep(), 0
        while n < limit:
            self.back(s)
            for _ in range(rng.randint(0, 2)): self.go(rng.randint(-0x8000, 0x7FFF), rng.randint(1, 12), buttons="Z" if near else "")
            self.play("Z", rng.randint(1, 10)); self.wait(rng.randint(1, 7))
            if self.crashed(): n += 1; continue
            t = self.keep(); seen = set(); d = target - self.cam_yaw()
            for e, x, y in sorted((abs((round(a - d) + 0x8000) % 0x10000 - 0x8000), x, y) for a, x, y in STICK):
                if e > 9 or len(seen) > 10: break
                self.back(t); self.play("", 1, x, y); n += 1; seen.add(self.face())
                if self.face() != target: continue
                self.play("Z", 4)
                if self.face() == target and ok() and not self.crashed(): return n
        self.back(s); return 0

    def save_here(self):
        """Answer the statue with yes; returns the number of the statue this save belongs to."""
        for i in range(300):
            if self.mode() == 66 and self.u8(self.play_ptr + 0x1692A) == 2: break                         # the yes/no question
            self.play("A" if i % 12 == 11 else "", 1)
        self.wait(3); self.play("", 3, 0, -80); self.wait(2); self.play("A", 1); self.until(lambda: self.mode() == 79, 100)
        return self.u16(OWL_ID)

    def wake(self):
        """The title screen comes by itself; open the file."""
        self.vi(400); self.open_slot(0)
        while self.nav.where()[0] not in ("ready?", "text", "cutscene"): self.vi(3)
        self.until(lambda: self.g("play.transitionTrigger") == 0 and self.g("play.gameplayFrames") > 30, 300); return self.scene()


def crash(L):
    L.arrive("17:50"); L.clock(1, "17:55"); L.place(87, 75, 765, None, settle=5); pot = L.at_pot(); start = L.save(); L.log = []
    L.line("start, at the flowerpot")
    L.pick_up(); got = L.held() == pot and not L.alive(pot)
    print("  after 18:00: Link holds", hex(L.held()), " the pot still exists:", L.alive(pot))
    a = [round(L.f32(pot + o)) for o in (0x24, 0x28, 0x2C)]; ghost = L.save()
    L.go(0x3000, 8, mag=50); b = [round(L.f32(pot + o)) for o in (0x24, 0x28, 0x2C)]
    print("  the freed memory follows his hands:", a, "->", b)
    L.load(ghost); far = L.tour(); dead = L.crashed()
    print("  in the next area", far[0], "the list of memory blocks leads to", far[1], " still held:", far[2] == pot)
    print("  on the way back:", dead or "no crash")
    out = {}
    L.load(start); early = L.pick_up(r=""); print("  control, no R: lifted before 18:00:", early == pot, " held after 18:00:", hex(L.held()))
    clean = early == pot and not L.held(); f = L.tour(); out["no R"] = f[1], L.crashed(), L.rooms()
    L.load(start); L.until(lambda: L.time()[6:] >= "18:03", 400); f = L.tour(); out["pot never touched"] = f[1], L.crashed(), L.rooms()
    L.load(ghost); L.play("A", 1); L.wait(25); thrown = not L.held(); f = L.tour(); out["glitch, then put down"] = f[1], L.crashed(), L.rooms()
    for k, v in out.items(): print("  control, same walk,", k + ": list", v[0], " crash", v[1], " rooms", v[2])
    ok = got and a != b and clean and thrown and bool(dead) and all(v[0] == "ok" and not v[1] for v in out.values())
    L.load(start); return ok


def statue(L):
    L.arrive("15:30"); L.mark("bush-srm"); L.line("start, Mountain Village")
    pot = L.order(); before = L.keep(); L.line("at the pot")
    L.pick_up(); got = L.held() == pot and not L.alive(pot); L.off_platform(); L.walk(TO_PLANE); L.walk(ACROSS); L.walk(BACK)
    p = L.program(); L.line("one trip later"); print("  holds the deleted pot:", got and L.held() == pot, " the statue's program starts", hex(pot - p), "below it")
    if L.held() != pot or pot - p != 0x200: return False
    o = L.statue(); print("  directions tried until exact:", end=" ", flush=True)
    a = L.aim(0x116, lambda: L.held() == pot, 1); L.walk(STATUE, near=14, buttons="Z"); q = hex(L.u16(o + 0x116))
    b = L.aim(0x1C, lambda: L.held() == pot and L.u16(o + 0x1C) == 0xC01, 2, near=True)
    c = L.aim(0x04, lambda: L.held() == pot and L.u16(o + 4) == 0x0C01, 3, near=True); print(a, b, c)
    print("  statue: question", q, " number", L.u16(o + 0x1C) & 15, "(was 3)  speaks first:", bool(L.u16(o + 4) & 1))
    for _ in range(150):
        if L.mode() or L.crashed(): break
        L.go(L.yaw_to(-573, -230), 1, buttons="Z")
    n = L.save_here(); L.line("saved at the statue"); rows = L.export("bush-srm"); end = L.wake()
    print("  the save belongs to statue", n, " Link wakes up in", end, " rows", len(rows), "updates", sum(r[3] for r in rows))
    # control: everything the same, but no R at the pot; then the statue is used the normal way
    L.back(before); L.pick_up(r=""); L.off_platform(); L.walk(TO_PLANE); L.walk(ACROSS); L.walk(BACK); L.walk(STATUE, near=14); L.walk([(-545, -180)], near=10)
    L.go(L.yaw_to(-573, -230), 3, mag=30); L.wait(8); L.play("A", 1); m = L.save_here(); home = L.wake()
    print("  control, no R: the save belongs to statue", m, " Link wakes up in", home)
    return n == 1 and end == "SCENE_31MISAKI" and m == 3 and home == "SCENE_10YUKIYAMANOMURA2"


def main():
    what = sys.argv[1:] or ["crash", "statue"]; L = Pot(); ok = {}
    for w in what: print(w); L.ram.load_state_file(STATE); ok[w] = {"crash": crash, "statue": statue}[w](L)
    text = {"crash": "Link holds a deleted pot, and carrying it through two area changes crashes the game",
            "statue": "saving at Mountain Village's owl statue wakes Link up at Zora Cape"}
    for w in what: print("VERDICT:", "works." if ok[w] else "NOT as expected:", text[w])
    return all(ok.values())


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
