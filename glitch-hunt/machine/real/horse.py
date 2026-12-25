"""horse.py: Epona helpers on top of more.py: call her, climb on, ride, and the "menu shove" with her head.

    from horse import Horse, turn
A yaw is a number from -32768 to 32767; 0 is +z, 16384 is +x."""
import math

from more import Lab2

SEEN = {f: 1 for f in "31_04 31_01 31_02 80_04 79_10 88_20 88_10 74_20".split()}     # Tatl's first-visit remarks, already heard
HEADS = 0x18A44                                                                        # length of the push list in PlayState


def turn(a, b): return (int(a) - int(b) + 0x8000) % 0x10000 - 0x8000


class Horse(Lab2):
    def enter(self, place, spawn=0, flags=None, **k):
        """Set up and warp in; the second warp is there so that no first-visit scene is left."""
        self.setup(**{**dict(day=1, clock="10:00", form="human"), **k, "flags": {**SEEN, **(flags or {})}})
        self.warp(place, spawn); return self.warp(place, spawn)

    def horse(self):
        for a in self.actors():
            if a[0] == "EN_HORSE": return a[1]

    def hpos(self):
        a = self.horse(); return tuple(round(self.f32(a + 0x24 + 4 * k), 1) for k in range(3)), self.s16(a + 0xBE)

    def head(self): a = self.horse(); return tuple(self.s16(a + 0x360 + 2 * k) for k in range(3))
    def riding(self): return bool(self.g("player.stateFlags1") & 0x800000)

    def song(self):
        """Epona's Song on the ocarina (C-left)."""
        self.play("CL", 1); self.wait(25)
        for b in ("CU", "CL", "CR") * 2: self.play(b, 2); self.wait(4)
        for i in range(100):
            self.wait(2)
            if self.where()["msg"] == 0 and "Idle" in self.action(): return True
        return False

    def call(self, limit=80):
        """Song, then wait until she stands next to Link."""
        self.song(); last = None
        for i in range(limit):
            self.wait(10); h = self.hpos()[0]
            if math.dist(h, self.pos()) < 75 and h == last: return True
            last = h
        return False

    def mount(self, sides=(1, -1)):
        """Walk to her flank and press A until he is on."""
        for side in sides:
            h, yaw = self.hpos(); a = yaw * math.pi / 0x8000; c, s = math.cos(a) * side, math.sin(a) * side
            self.walk_to(h[0] + c * 110, h[2] - s * 110, near=12, limit=60)
            self.walk_to(h[0] + c * 48, h[2] - s * 48, near=8, limit=25, mag=60)
            for i in range(13):
                self.go(self.yaw_to(h[0], h[2]), 2, mag=30); self.wait(1); self.play("A", 1); self.wait(4)
                if self.riding(): self.wait(40); return True
        return False

    def rein(self, x, z, mag=80, buttons=""):
        """One update of steering towards x,z. On her back the stick is relative to Epona."""
        h, yaw = self.hpos(); r = turn(math.atan2(x - h[0], z - h[2]) * 0x8000 / math.pi, yaw)
        if abs(r) > 0x3000: sx, sy = (-mag if r > 0 else mag), 0
        else: sx, sy = round(-math.sin(r * math.pi / 0x8000) * mag), round(math.cos(r * math.pi / 0x8000) * mag)
        self.play(buttons, 1, sx, sy); return abs(r)

    def ride(self, points, look=4, near=60, limit=1500, mag=80, stop=None):
        """Follow [(x, z), ...]; long legs are cut into 40-unit steps."""
        r = [points[0]]
        for b in points[1:]:
            a = r[-1]; n = max(1, int(math.dist(a, b) / 40)); r += [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(1, n + 1)]
        k = still = 0; last = None; scene = self.g("play.sceneId")
        for i in range(limit):
            h = self.hpos()[0]; p = (h[0], h[2])
            while k < len(r) - 1 and math.dist(r[k + 1], p) <= math.dist(r[k], p) + 20: k += 1
            if k == len(r) - 1 and math.dist(r[k], p) < near: return True
            if stop and stop(): return True
            a = self.rein(*r[min(k + look, len(r) - 1)], mag=mag)
            if self.g("play.sceneId") != scene or self.horse() is None: return True
            still = still + 1 if h == last and a < 0x1000 else 0; last = h
            if still > 40: return False
        return False

    def menu(self, x, y):
        """Hold the stick, press START, wait until the menu can be closed."""
        self.play("START", 1, x, y)
        for i in range(60):
            self.play("", 1, x, y)
            if self.g("play.pauseCtx.state") == 6: self.play("", 2, x, y); return True
        return False

    def shove(self, yaw, visits, walk=5, late=0, after=20):
        """Walk into her head for `walk` updates, then open the menu `visits` times without letting the game run in between.
        late = updates of play let through between two visits (0 = START straight away)."""
        self.go(yaw, walk); x, y = self.stick(yaw); start = self.pos(); f0 = self.g("play.gameplayFrames")
        def close():
            self.play("B", 1, x, y)
            for i in range(40):
                if self.g("play.pauseCtx.state") == 0: return
                self.play("", 1, x, y)
        self.menu(x, y)
        for i in range(visits - 1): close(); self.play("", late, x, y); self.menu(x, y)
        pushes, ran = self.u32(self.play_ptr + HEADS), self.g("play.gameplayFrames") - f0
        close(); path = []
        for i in range(after): self.play("", 1, x, y); path.append(tuple(round(v) for v in self.pos()))
        return dict(visits=visits, start=[round(v) for v in start], pushes=pushes, updates_run_between=ran, path=path)
