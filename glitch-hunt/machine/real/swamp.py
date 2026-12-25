"""swamp.py: Southern Swamp before Woodfall Temple is beaten. Shared by play_c074-0.py and play_room-loads-twice.py.

Areas: 0 = the big one with the boat house, 1 = the way to Deku Palace, 2 = the way to the Spider House. Two black openings join 0 and 1.
The only things written to memory are in setup(): items, the scrub's trade, both Big Octos already beaten this cycle, and the warp to the owl statue."""
import math

from lab import INFO, INV, SAVE, Lab
from live import acts, rooms

OPENINGS = {993: "the east opening", -578: "the west opening", 2668: "the crossing"}
CYCLE_FLAGS = SAVE + 0x3F68
TO_CROSSING = [(-700, -420), (300, -420), (560, -200), (1000, 60), (1500, 0), (1800, 40), (2200, 0), (2560, -80), (2830, -20), (3060, -150)]
ROUND = [(1950, 60), (1830, 300), (1880, 700), (2150, 1050), (2250, 2200), (2250, 3000), (2150, 3400), (1900, 3620), (1500, 3680), (1150, 3690),
         (993, 3704), (800, 3750), (300, 3750), (-200, 3500), (-480, 3250), (-650, 2700), (-600, 2000), (-660, 1600), (-690, 1290)]
THROUGH_WEST = [(-625, 1120), (-578, 1009), (-530, 870), (-470, 740), (-420, 600)]


class Swamp:
    def __init__(self, arrow="ARROW_ICE", L=None):
        self.L = L or Lab(); self.arrow = arrow

    def setup(self):
        L = self.L
        L.setup(day=1, clock="10:00", form="human", hearts=16, c=(self.arrow, "MASK_ZORA", "MASK_DEKU"), flags={"61_10": 1})
        a = CYCLE_FLAGS + 0x14 * L.map.enums["scene"]["SCENE_20SICHITAI"] + 4
        L.w32(a, L.u32(a) | 3)                                                   # both Big Octos beaten this cycle
        L.warp("SOUTHERN_SWAMP_POISONED", 10)

    # -- looking
    def openings(self): return sorted(int(a[3][0]) for a in acts(self.L, "EN_HOLL"))
    def pieces_lying(self): return sum(1 for a in acts(self.L, "EN_ITEM00") if a[2] & 0xFF == 6)
    def quarters(self): return self.L.u16(INFO + 0x10) // 16 * 4 + (self.L.u32(INV + 0x4C) >> 28)
    def health(self): return self.L.u16(INFO + 0x12) / 16
    def say(self, what): print("  %-34s areas loaded %s, openings at x %s, heart pieces lying there %d, health %.2f%s" % (
        what, rooms(self.L), self.openings(), self.pieces_lying(), self.health(), "  CRASH: " + str(self.L.crashed()) if self.L.crashed() else ""))

    # -- playing
    def path(self, points, near=30, limit=300):
        return all([self.L.walk_to(*p, near=near, limit=limit) for p in points])

    def to_crossing(self): return self.path(TO_CROSSING, 25)

    def shoot_and_run(self, x=2950, z=-50):
        """Shoot the small Deku Baba by the path from beside it, then run back over the crossing. Returns when things happened, in game updates after letting go."""
        L = self.L
        L.walk_to(x, z); L.wait(10); L.go(L.yaw_to(2930, 8), 3, mag=40); L.wait(10)
        L.play("Z", 3); L.play("Z CL", 19)
        arrow = acts(L, "EN_ARROW")[0][1]; spot = L.u32(arrow + 0x124); L.play("Z", 3)
        out = dict(glow_gone=None, crossed=None, at_the_spot=None, deleted=None, deleted_what=None); before = None
        for i in range(3, 62):
            L.go(L.yaw_to(*((2830, -20) if L.pos()[0] > 2850 else (2560, -80))), 1)
            live = {a[1]: (a[0], int(a[3][0])) for a in acts(L)}
            if spot and out["glow_gone"] is None and not live.get(spot, ("",))[0].startswith("ARROW_"): out["glow_gone"] = i
            if out["crossed"] is None and rooms(L)[0] == 0: out["crossed"] = i
            if out["glow_gone"] and spot in live and not out["at_the_spot"]: out["at_the_spot"] = live[spot]
            now = self.openings()
            if before and len(now) < len(before): out["deleted"], out["deleted_what"] = i, OPENINGS.get(next(iter(set(before) - set(now))))
            before = now
        return out

    def mask(self, button):
        L = self.L; L.play(button, 2)
        for i in range(200):
            L.wait(1)
            if i > 10 and L.action() == "Player_Action_Idle": break
        L.wait(10)

    def to_roof(self):
        """From the water west of the boat house: dock, ladder, Deku mask, flower, and stand on the heart piece until nothing more comes."""
        L = self.L
        self.path([(-330, 300), (-170, -40), (-160, -330), (-50, -330), (-50, -120)], 20)
        for _ in range(200):
            L.go(L.yaw_to(-50, 60), 1)
            if L.pos()[1] >= 170 or L.crashed(): break
        self.path([(60, -10), (150, 15)], 15, 80); self.mask("CR")
        L.walk_to(196, 28, near=5, limit=40); L.wait(5); L.play("A", 45); L.wait(1)
        for i in range(200):
            L.go(L.yaw_to(-40, 191), 1)
            if i > 12 and L.g("player.actor.bgCheckFlags") & 1: break
        calm = 0
        for i in range(700):
            m = L.g("play.msgCtx.msgMode")
            if m or L.action() == "Player_Action_65": L.play("A" if i % 8 == 0 and m else "", 1); calm = 0; continue
            calm += 1; x, _, z = L.pos()
            if math.hypot(x + 40, z - 191) > 8: L.go(L.yaw_to(-40, 191), 1, mag=70); calm = min(calm, 40)
            else: L.wait(1)
            if L.crashed() or calm > 60: break
