#!/usr/bin/env python3
"""c023-1 in the real game: can the scenes on the Clock Tower fill the game's list of ten actor cue kinds, so that the next scene breaks?

    MM_ROM=/path/to/your/game.z64 python3 play_c023-1.py

The roof is the only place in the game whose scenes together use more than ten kinds (eleven). Written into memory: day 3, 01:00, all songs, all four remains,
arrival on the roof. The rest is buttons: read the speech, play the Oath to Order, read on."""
from lab import SAVE
from more import Lab2

CUES = 0x801F4DC8                                       # sCueTypeList, ten half words, only emptied when an area loads


def main():
    L = Lab2(); L.setup(day=3, clock="01:00", c=("OCARINA_OF_TIME", "BOW", "BOMB"), remains=0xF, songs=0x3FFFFF); L.warp("CLOCK_TOWER_ROOFTOP", 0)
    cues = lambda: [c for c in (L.u16(CUES + 2 * i) for i in range(10)) if c]; seen = []

    def look(most, stop):
        for i in range(most):
            L.play("A" if i % 8 == 0 else "", 1); q = (L.where()["scene"], "%04X" % (L.u32(SAVE) & 0xFFFF), L.g("play.csCtx.scriptIndex"), len(cues()))
            if L.g("play.csCtx.state") == 2 and q not in seen: seen.append(q); print("  %s entrance %s, scene script %d, kinds in the list: %d" % q, cues())
            if stop(): return
    look(1500, lambda: L.g("play.csCtx.state") == 0 and "Idle" in L.action() and seen)
    L.wait(10); L.play("CL", 1); L.wait(30)
    for b in ("CR", "CD", "A", "CD", "CR", "CU"): L.play(b, 3); L.play("", 4)
    look(3600, lambda: len([s for s in seen if "OKUJOU" in s[0]]) > 2)
    print("LIST OVERFLOWS:", "yes" if max(s[3] for s in seen) >= 10 else "no, the area is loaded again before the scenes with the missing kinds")


if __name__ == "__main__": main()
