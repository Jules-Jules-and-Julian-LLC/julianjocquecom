#!/usr/bin/env python3
"""damage-overwrite-4 in the real game: a bronze boulder broken with a spin attack and spring water, or with plain arrows and bugs. No Goron.

    MM_ROM=/path/to/your/game.z64 python3 play_damage-overwrite-4.py [--save]

Written into memory: day 1, items, the arrival in the area and Link's place beside the boulder. The rest is buttons."""
import importlib.util, math, os, sys
from lab import EQUIPS

spec = importlib.util.spec_from_file_location("torch", os.path.join(os.path.dirname(os.path.abspath(__file__)), "play_damage-overwrite-3.py"))
torch = importlib.util.module_from_spec(spec); spec.loader.exec_module(torch)
SPIN, WATER, BUGS = 0, 15, 2

#          area, room, boulder, Link for the spin and his direction, Link for the arrow
PLACES = {"Deku Palace garden": ("DEKU_PALACE", 1, (733, 2, 790), (733, 10, 865, 0), (733, 10, 900)),
          "Road to Ikana": ("ROAD_TO_IKANA", 0, (-426, 200, -334), (-426, 215, -259, 0), (-426, 215, -220)),
          "Mountain Village, spring": ("MOUNTAIN_VILLAGE_SPRING", 0, (79, -30, 805), (43, -15, 743, -27307), None)}


class G(torch.G):
    def boulder(self, spot): return next((a[1] for a in self.actors() if 'HAMISHI' in a[0] and math.dist(a[3], spot) < 30), None)

    def gaps(self):
        n, out = self.u32(0x801F5100), []
        while n:
            if self.u16(n + 2) and self.u32(n + 4) >= 0x280: out.append(self.u32(n + 4))
            n = self.u32(n + 8)
        return out

    def finish(self, b, spot):
        """After the bottle: what the kept address holds, and whether the boulder is gone."""
        p = self.u32(b + 0x180) if self.u8(b + 0x155) & 2 else 0
        self.wait(100); word = "%08X" % self.u32(p) if p else "no hit kept"; self.wait(60); return self.boulder(spot) is None, word

    def spin(self, spot, wait, button, hold=32):
        """Hold B for part of the charge, let go, press the bottle on update `wait` after that."""
        b = self.boulder(spot); self.play("B", hold); self.play("", wait - 1); self.play(button, 1); self.wait(2); return self.finish(b, spot)

    def arrows(self, spot, shots, button, hold=6, gap=1, on=3):
        """First person: quick arrows, R on the update after the last one, bottle on update `on`."""
        b = self.boulder(spot)
        for i in range(shots):
            self.play("CL", hold if i else 22)
            if i < shots - 1: self.play("", gap)
        for i in range(1, 6): self.play("R" if i == 1 else button if i == on else "", 1)
        return self.finish(b, spot)


def say(name, r): print("   %-44s kept word %-11s boulder %s" % (name, r[1], "BROKEN" if r[0] else "stands")); return r[0]


def main(save):
    good = 0; L = G()
    for title, (area, room, spot, spin, arrow) in PLACES.items():
        L.setup(day=1, clock="10:00", c=("BOW", "BOTTLE", "BOTTLE"), items={18: "SPRING_WATER", 19: "BUG"})
        for f in range(4):
            for c, slot, item in ((2, 18, "SPRING_WATER"), (3, 19, "BUG")): L.w8(EQUIPS + 4 * f + c, L.items[item]); L.w8(EQUIPS + 0x10 + 4 * f + c, slot)
        L.warp(area, 0); at = spin if arrow else (5, -15, 815, -0x4000)
        L.arrive(area, room, at[:3], at[3]); L.place(*at[:3], yaw=at[3], settle=100)
        if at != spin: L.place(*spin[:3], yaw=spin[3], settle=40)
        first = title.startswith("Deku"); print(title, "- free gaps", ["%x" % g for g in L.gaps()]); start = L.mark("damage-overwrite-4" if save and first else None)
        if first: say("control, spin without a bottle", L.spin(spot, 16, "")); L.load(start); say("spin + bugs (works as well)", L.spin(spot, 16, "CR")); L.load(start); say("control, spin + water 4 updates too early", L.spin(spot, 11, "CD"))
        if title.startswith("Mountain"):
            hits = 0
            for x, z in ((43, 743), (24, 760), (5, 815)):
                for stand in (20, 60):
                    L.load(start); L.place(x, -15, z, yaw=int(math.atan2(x - spot[0], z - spot[2]) * 32768 / math.pi), settle=stand); r = L.spin(spot, 16, "CD"); hits += r[0]
                    say("SPIN + SPRING WATER from (%d, %d) after %d" % (x, z, stand), r)
            good += hits > 0; continue
        for wait in (14, 15, 17, 18, 16):
            L.load(start); r = say("SPIN + SPRING WATER, bottle on update %d" % wait, L.spin(spot, wait, "CD")); good += r and wait == 16
        if save and first: L.export("damage-overwrite-4")
        if arrow:
            L.load(start); L.place(*arrow, yaw=-0x8000, settle=20); start = L.mark("damage-overwrite-4-arrow" if save and first else None); need = 1 + sum(g // 0x288 for g in L.gaps()[:-1])
            say("control, arrows without a bottle", L.arrows(spot, need, ""))
            if need > 1: L.load(start); say("control, one arrow + bugs", L.arrows(spot, 1, "CR"))
            for shots in range(need, need + (1 if need == 1 else 3)):
                L.load(start); r = say("%d ARROW%s + BUGS" % (shots, "S" * (shots > 1)), L.arrows(spot, shots, "CR"))
                if r: break
            good += r
            if save and first: L.export("damage-overwrite-4-arrow")
    print("BRONZE BOULDERS:", "WORKS" if good == 5 else "%d of 5" % good)


if __name__ == "__main__": main("--save" in sys.argv)
