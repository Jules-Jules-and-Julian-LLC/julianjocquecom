"""Sakon's Hideout, a second try after failing. Real game, buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_day-three-retries.py          the glitch (mask lost, two game overs, hideout won), the same without losing the mask, two controls
"""
import math
import sys

from more import Lab2

FLAGS = {"51_08": 1, "50_80": 1, "51_01": 1, "33_08": 0, "79_40": 0, "61_08": 0, "51_20": 0, "51_10": 0, "58_80": 0, "90_02": 0}
S = -0x8000


class Hideout(Lab2):
    # -- small things a player does
    def text(self, limit=250):
        """Tap A until nobody talks and no scene runs."""
        quiet = 0
        for _ in range(limit):
            if self.g("player.csAction") == 0 and not self.g("play.msgCtx.msgMode"):
                quiet += 1; self.wait(1)
                if quiet > 5: return True
            else: quiet = 0; self.play("A", 1); self.wait(3)
        return False

    def path(self, *pts, near=10):
        for x, z in pts:
            if self.g("player.csAction") != 0: return
            self.walk_to(x, z, limit=120, near=near)

    def push(self, x, z, yaw, block, goal):
        """Stand at x,z, hold A and push the block there (it stands at `block`) to `goal`."""
        b = [a[1] for a in self.actors("OBJ_PZLBLOCK") if math.hypot(a[3][0] - block[0], a[3][2] - block[1]) < 2][0]
        self.walk_to(x, z, near=6, limit=80, mag=70); self.go(yaw, 4, mag=40)
        for _ in range(200):
            if math.hypot(self.f32(b + 0x24) - goal[0], self.f32(b + 0x2C) - goal[1]) < 1: break
            sx, sy = self.stick(yaw, 80); self.play("A", 1, sx, sy)
        self.wait(3)

    def fight(self, name, zmin, limit=400):
        used = 0
        while used < limit and self.g("player.csAction") == 0 and self.hearts() > 0:
            p = self.pos(); t = [a for a in self.actors(name) if a[3][2] > zmin and self.u8(a[1] + 0xB7)]
            if not t: return True
            a = min(t, key=lambda a: math.hypot(a[3][0] - p[0], a[3][2] - p[2]))
            d = math.hypot(a[3][0] - p[0], a[3][2] - p[2]); y = self.yaw_to(a[3][0], a[3][2])
            if name == "EN_WF":                                         # Wolfos: hold Z, charge the sword, let go
                if d > 110: self.go(y, 2, buttons="Z"); used += 2
                else: self.play("Z B", 25); self.play("Z", 12); used += 37
            elif d > 75: self.go(y, 2); used += 2
            else:
                x, sy = self.stick(y, 50); self.play("B", 1, x, sy); self.wait(7); used += 8
        return False

    # -- the parts
    def follow_kafei_in(self):
        self.play("CL", 1); self.wait(10)                                 # Stone Mask, so Sakon does not see Link
        self.until(lambda: self.time() >= "day 3 19:12", 1500)
        self.walk_to(2175, 4818, limit=40)
        self.until(lambda: self.scene() == "SCENE_SECOM", 200); self.wait(60)

    def to_kafei(self):
        """Through the inner door, the talk, and onto the first switch: now the stick moves Kafei."""
        self.walk_to(0, 500, limit=60); self.go(S, 10); self.play("A", 1); self.wait(30); self.text(400)
        self.walk_to(-60, 200, limit=60)
        for _ in range(60):
            if self.g("player.actor.id") != 0: break
            self.go(self.yaw_to(0, 182), 1, mag=60)
        self.text(); self.path((110, 100), (110, 20), near=8); self.text()

    def first_block(self):
        self.path((110, 15), (170, 15), near=8); self.push(170, 2, S, (170, -38), (170, -98)); self.wait(8); self.text()

    def win(self):
        self.to_kafei(); self.first_block(); self.wait(40)
        self.path((-110, 110), (-110, 0)); self.fight("EN_DEKUBABA", -262); self.wait(20); self.text()
        self.path((60, -205), (170, -215), (170, -300), (290, -306), (288, -400), (230, -490), (230, -546), (290, -546)); self.wait(20); self.text()
        self.path((-170, -215), (-170, -300), (-114, -470)); self.fight("EN_DEKUBABA", -590); self.wait(20); self.text()
        self.path((230, -510), (170, -490), (110, -530), (110, -620), (50, -640), (50, -874), (100, -874), near=12)
        self.push(124, -874, 0x4000, (170, -874), (230, -874))
        self.path((170, -874), near=8); self.push(170, -800, 0, (170, -754), (170, -694))
        self.path((170, -754), near=8); self.push(184, -754, 0x4000, (230, -754), (290, -754)); self.wait(8); self.text()
        self.path((-110, -545), (-110, -640)); self.fight("EN_WF", -2000); self.wait(8); self.text()
        self.path((170, -790), (170, -960), (165, -1083)); self.wait(8); self.text()
        self.path((-170, -850), (-170, -980), (-130, -1083))
        for _ in range(400):
            if self.scene() != "SCENE_SECOM" or not self.play_text(): break
        return self.flag("51_20")

    def play_text(self):
        self.play("A", 1); self.wait(4); return self.scene() == "SCENE_SECOM"

    def lose_mask(self):
        """Play the first block, then stand still until the Sun's Mask is gone. Link stays in the room."""
        self.to_kafei(); self.first_block()
        self.until(lambda: self.g("play.actorCtx.flags") & 0x20, 4000, step=5)
        self.wait(20); self.text(); self.wait(20); self.text()
        return self.flag("90_02")

    def game_over(self, how="bombs"):
        """Lose all hearts: hold bombs until they go off (4.3 s each), or the Blast Mask with B (15.5 s each). Half a heart a time."""
        for _ in range(6 if how == "mask" else 0):
            if self.g("player.currentMask") == 18: break
            self.play("CD", 1); self.wait(25)
        for _ in range(60):
            if self.hearts() <= 0: break
            h = self.hearts(); self.play("CR" if how == "bombs" else "B", 1)
            self.until(lambda: self.hearts() < h, 110); self.wait(5)
            self.until(lambda: self.hearts() <= 0 or self.action() == "Player_Action_Idle", 60)
            if how == "mask": self.until(lambda: self.hearts() <= 0, 300)
        self.until(lambda: self.g("play.gameOverCtx.state") == 4, 600)
        self.until(lambda: self.g("play.gameOverCtx.state") == 0 and self.g("play.transitionMode") == 0, 600); self.wait(30)

    def start(self):
        self.setup(day=3, clock="18:50", hearts=3, b="SWORD_GILDED", c=("MASK_STONE", "MASK_BLAST", "BOMB"), items={18: 0xFF}, flags=FLAGS)
        self.warp("IKANA_CANYON", 6)


def main():
    L = Hideout(); L.start(); start = L.mark("day-three-retries"); L.line("start, outside the door")
    # 1. the glitch
    L.follow_kafei_in(); L.line("followed Kafei in")
    print("  mask lost flag:", L.lose_mask()); L.line("mask lost, Link still inside")
    L.game_over(); L.line("game over 1, inside"); L.game_over(); L.line("game over 2, in the canyon"); back = L.scene() == "SCENE_SECOM"
    won = L.win() if back else 0
    L.wait(40); L.line("after the second try"); print("  Kafei has his mask:", won, " mask lost flag:", L.flag("90_02"), L.time())
    rows = L.export("day-three-retries"); used = sum(r[3] for r in rows)
    # 2. two game overs
    L.load(start); L.follow_kafei_in(); L.walk_to(4, 700, limit=40); L.game_over("mask"); L.line("game over 1, inside"); a = L.scene()
    L.game_over("mask"); L.line("game over 2, in the canyon"); two = a == "SCENE_IKANA" and L.scene() == "SCENE_SECOM"
    # 3. control: the same death at the same place, but never been inside
    L.load(start); L.play("CL", 1); L.wait(700); L.game_over(); L.line("control: never went in"); control = L.scene()
    # 4. what spoils it: failing, then walking out of the door instead of dying inside
    L.load(start); L.follow_kafei_in(); L.go(0, 25); L.wait(60); L.line("walked out by the door"); L.game_over()
    L.line("game over after walking out"); door = L.scene()
    print("replay rows from the start state:", len(rows), "for", used, "updates")
    ok = back and won and two and control == door == "SCENE_IKANA"
    print("VERDICT:", "works. A failed hideout can be played again after a game over inside and one in the canyon, and Kafei gets his mask." if ok else
          "not as expected: back=%s won=%s two=%s control=%s door=%s" % (back, won, two, control, door))
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
