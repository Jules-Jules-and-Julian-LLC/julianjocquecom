#!/usr/bin/env python3
"""leads/open-goal-first-cycle.md, lead 6, in the real game: Deku Link stands beside a gate guard when a new day begins, and walks out of town.

    MM_ROM=/path/to/your/game.z64 python3 play_open-goal-first-cycle.py [--save]

Written to memory: Deku Link of a first cycle (no items at all, no songs, no Deku Mask, no owls), the clock at 05:40 of the first night,
Link standing at the gate's own entrance. After "start" there are only buttons: walk up beside the guard, hold the stick towards the gate, wait for 06:00.
Controls: the same with no new day (01:00), and the new day with Link in the middle of the gate instead of at its side."""
import math
import sys

from more import EQUIPS, INFO, INV, SAVE, Lab2

SAVING = "--save" in sys.argv
GATES = {"south": ("SOUTH_CLOCK_TOWN", 1, (-280, 680), (0, 1)), "east": ("EAST_CLOCK_TOWN", 0, (1402, -703), (1, 0)),
         "west": ("WEST_CLOCK_TOWN", 0, (-2115, -1087), (-1, 0)), "north": ("NORTH_CLOCK_TOWN", 0, (-473, -2487), (0, -1))}
TOWN = ("SCENE_TOWN", "SCENE_ICHIBA", "SCENE_BACKTOWN", "SCENE_CLOCKTOWER")
FIELD = "SCENE_00KEIKOKU"


class Gate(Lab2):
    def at(self, gate):
        self.spawn, self.g0, self.out = GATES[gate][:2], GATES[gate][2], GATES[gate][3]
        self.setup(day=1, clock="05:40", form="deku", hearts=3, magic=False, rupees=0, wallet=0, songs=0, owls=0, c=("NONE",) * 3,
                   flags={"59_04": 1, "31_04": 1, "15_20": 1})
        for k in range(48): self.w8(INV + k, 0xFF); self.w8(INV + 0x30 + (k % 24), 0)
        self.w32(INV + 0x4C, 0); self.w16(EQUIPS + 0x20, 0); self.w16(INFO + 6, 0)
        self.warp(*self.spawn); self.until(lambda: not self.g("play.msgCtx.msgMode"), 300, buttons="")
    def pt(self, o, l): ox, oz = self.out; return self.g0[0] + ox * o - oz * l, self.g0[1] + oz * o + ox * l        # o = outward, l = sideways
    def me(self):
        x, _, z = self.pos(); ox, oz = self.out; dx, dz = x - self.g0[0], z - self.g0[1]
        return round(dx * ox + dz * oz), round(-dx * oz + dz * ox)
    def guard(self):
        x, _, z = self.actors("EN_STOP_HEISHI")[0][3]; ox, oz = self.out; return round(-(x - self.g0[0]) * oz + (z - self.g0[1]) * ox)
    def alive(self):
        """The day card between two days is not a normal scene; look only when the area is there."""
        p = self.play_ptr
        if not 0x80000000 < p < 0x80800000: return False
        try: return self.scene() in TOWN + (FIELD,) and 0x80000000 < self.player < 0x80800000 and self.g("play.gameplayFrames") < 100000
        except Exception: return False
    def push(self, side): self.go(self.yaw_to(*self.pt(400, side * 85)), 1)


def attempt(L, side, clock=None, hold=330, name=None, late=0):
    """Beside the guard (side = -1, 1; 0 = in front of him), then hold the stick towards the gate."""
    L.walk_to(*L.pt(-120, 0), near=20, limit=200); L.walk_to(*L.pt(-75, side * 85), near=8, limit=60)
    for _ in range(25): L.push(side)
    before = L.me(), L.guard(); day = L.u32(SAVE + 0x18); track, new, free = [], 0, None
    for _ in range(hold * 4):
        if not L.alive(): L.play("", 1); new = 0; continue
        if L.scene() == FIELD: L.wait(60); break
        if L.u32(SAVE + 0x18) != day:
            new += 1
            if new < 3 or new < 3 + late: L.play("", 1); continue
            track.append((L.g("play.gameplayFrames"), L.me(), L.guard()))
            if free is None and track[-1][1] != track[0][1]: free = len(track)
        elif clock is None and len(track) == 0 and L.time().split()[2] > "07:00": break
        L.push(side)
        if len(track) > 200: break
        if clock and len(L.log) > hold + 60: break
    where = L.scene() if L.alive() else "?"
    if L.alive() and where != FIELD: where += " " + str(L.me())
    return before, where, L.time(), track, free


if __name__ == "__main__":
    L = Gate(); empty = L.save(); res = {}
    for gate in GATES:
        L.load(empty); L.at(gate); start = L.mark("open-goal-first-cycle" if SAVING and gate == "south" else None)
        for side in (-1, 1, 0):
            L.load(start); r = attempt(L, side); res[gate, side] = r[1]
            if SAVING and gate == "south" and side == -1: L.export("open-goal-first-cycle")
            moving = [t for t in r[3] if t[1] != r[3][0][1]][:12] if r[3] else []
            print("%-5s side %2d: before dawn (outward, sideways) %s, guard at %s -> %s, %s" % (gate, side, *r[0], r[1], r[2]), flush=True)
            if side == -1: print("      first free updates (Link, guard):", [(m, g) for _, m, g in moving])
        L.load(start); L.clock(1, "01:00"); r = attempt(L, -1, clock=True); res[gate, "night"] = r[1]
        print("%-5s no new day (01:00, written): %s, %s" % (gate, r[1], r[2]), flush=True)
    ok = all(res[g, s] == FIELD for g in GATES for s in (-1, 1)); bad = [k for k in res if (k[1] in (0, "night")) and res[k] == FIELD]
    print("OPEN-GOAL-FIRST-CYCLE:", "WORKS at all four gates" if ok else "works at " + str([k for k in res if res[k] == FIELD]), "- controls that got out:", bad)
