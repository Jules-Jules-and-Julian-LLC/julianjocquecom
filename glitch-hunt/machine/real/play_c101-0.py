#!/usr/bin/env python3
"""c101-0 in the real game: leave a dark doorway sideways, so that the old room is never dropped. Tried in the widest such doorway of the game
(Ikana Canyon, towards Stone Tower) and in the Woods of Mystery.

    MM_ROM=/path/to/your/game.z64 python3 play_c101-0.py

Written to memory: Link's start next to the doorway. Walking is buttons. Last part, marked: Link is lifted through the wall by memory, only to see
what the game would do if a way out existed."""
import importlib.util
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("stale_cursor", os.path.join(HERE, "play_stale-cursor.py"))
SC = importlib.util.module_from_spec(spec); spec.loader.exec_module(SC)

L = SC.Game()
rooms = lambda: (L.g("play.roomCtx.curRoom.num"), L.g("play.roomCtx.prevRoom.num"))      # (now, still loaded too; -1 = none)


class Hall:
    def __init__(self, pos, rot, half): self.p, self.a, self.half = pos, rot * math.pi / 0x8000, half
    def local(self):
        x, _, z = L.pos(); dx, dz = x - self.p[0], z - self.p[2]; c, s = math.cos(self.a), math.sin(self.a)
        return dx * c - dz * s, dx * s + dz * c
    def world(self, lx, lz): c, s = math.cos(self.a), math.sin(self.a); return self.p[0] + lx * c + lz * s, self.p[2] - lx * s + lz * c
    def to(self, lx, lz, limit=200, near=15): return L.walk_to(*self.world(lx, lz), near=near, limit=limit)
    def push(self, side, n=60):
        """Walk (in Ikana: swim) against the side wall for n updates; the largest distance from the middle while still between the two exit bands."""
        far = 0
        for _ in range(n):
            lx, lz = self.local(); x, z = self.world(side * 1000, lz); L.go(L.yaw_to(x, z), 1); far = max(far, abs(self.local()[0]) if abs(self.local()[1]) < 150 else 0)
        return round(far)


def try_hall(name, h, away):
    s = L.save(); stuck = 0
    print("%s: box reaches %d to each side" % (name, h.half))
    for side in (1, -1):
        for depth in (120, 60, 0, -60, -120):
            L.load(s); h.to(0, away * depth); both = rooms(); far = h.push(side); out = []
            for way in (1, -1):                                                           # along that wall and out, on both sides
                m = L.save(); h.to(side * (far - 25), way * 260, limit=200); h.to(0, way * 320, limit=200); L.wait(10); out.append(rooms()); stuck += out[-1][1] >= 0 and abs(h.local()[1]) > 200; L.load(m)
            print("  %+5d deep, wall %+d: rooms %s, gets %d to the side, after walking out %s" % (depth, side, both, far, out), flush=True)
    L.load(s); return stuck


L.setup(day=1, clock="10:00", c=("BOMB", "HOOKSHOT", "OCARINA_OF_TIME"))
ikana = Hall((2129, -595, 3217), -20207, 280)
L.warp("IKANA_CANYON", 0); x, z = ikana.world(0, 320)
SC.warp_room(L, "IKANA_CANYON", 0, (x, -590, z), -0x8000); L.wait(30); L.line(); print(rooms(), [round(v) for v in ikana.local()])
n = try_hall("Ikana Canyon doorway", ikana, 1)
L.warp("WOODS_OF_MYSTERY", 0); L.taps(lambda: not L.mode()); wood = Hall((0, 0, 440), -32768, 150)
L.walk_to(0, 0, near=20, limit=100); L.walk_to(0, 200, near=20, limit=100)
n += try_hall("Woods of Mystery doorway", wood, -1)
print("times both rooms stayed loaded after walking out:", n)

L.walk_to(0, 400, near=20, limit=100); L.wait(5); print("\nLINK MOVED BY MEMORY from here on. In the doorway, rooms", rooms())
L.place(-300, 0, 880, -0x4000); L.wait(3); print("lifted past the wall to the next doorway (rooms 3 and 0): rooms", rooms())
for x in (-440, -560, -700, -880): L.walk_to(x, 880, near=20, limit=100); print("  walked to x %d: rooms %s, crashed %s" % (x, rooms(), getattr(L, "crashed", lambda: None)()))
print("C101-0:", "no way out sideways found" if not n else "WORKS")
