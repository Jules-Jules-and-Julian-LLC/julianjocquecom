#!/usr/bin/env python3
"""c106-0 in the real game: does entering Romani Ranch on day 0 before 6:00 win the alien fight at once?

    MM_ROM=/path/to/your/game.z64 python3 play_c106-0.py

Everything is set by memory (the day-0 state, held until the ranch is loaded): this asks what the ranch does, not how to get there on day 0."""
from lab import INFO, SAVE
from more import Lab2

L = Lab2(); fresh = L.save()


def enter(day, clock, name):
    L.load(fresh); L.setup(day=1, clock="10:00", flags={"22_01": 0}); L.w16(INFO + 6, 3)
    L.s("play.nextEntrance", L.entr["ROMANI_RANCH"] << 9); L.w16(SAVE + 0x3F4A, 0xFFEF); L.w32(SAVE + 0x3CB0, 0)
    L.s("play.transitionType", 2); L.s("play.transitionTrigger", 20); saw, handler = [], 0
    for i in range(400):
        L.w32(SAVE + 0x18, day); L.w16(SAVE + 0xC, clock); L.play("", 1)
        if L.u32(SAVE) == L.entr["ROMANI_RANCH"] << 9: break
    for i in range(400):
        L.play("A" if i % 7 == 0 else "", 1); d = L.u32(SAVE + 0x18)
        try: handler = max(handler, len(L.actors("EN_INVADEPOH")))
        except Exception: pass                                                 # between two scenes
        if not saw or saw[-1][0] != d: saw.append((d, L.time()))
    print("%-22s: day and clock seen %s, alien actors %d, 'ranch defended' %s" % (name, saw, handler, bool(L.flag("22_01"))), flush=True)
    return bool(L.flag("22_01"))


won = [enter(0, 0x3FFF, "day 0, 5:59"), enter(0, 0x3000, "day 0, 4:30"), enter(0, 0x4100, "day 0, 6:05"), enter(1, 0x1800, "control: day 1, 2:15")]
print("C106-0:", "WORKS" if any(won[:3]) else "does not work: the ranch itself ends day 0, and the aliens are not in the map on day 0")
