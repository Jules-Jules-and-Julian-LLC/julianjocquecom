#!/usr/bin/env python3
"""c137-0 in the real game: a spider house pot broken while Link is already in the next doorway, and what becomes of its Skulltula.

    MM_ROM=/path/to/your/game.z64 python3 play_c137-0.py

Written into memory: day 1, bombs, and the arrival in the big room of the Swamp Spider House, at the top of the stairs. The rest is buttons."""
from lab import INFO, SAVE
from more import Lab2

SW, POT = 0x50, 0x82


class G(Lab2):
    def room(self): return self.g("play.roomCtx.curRoom.num")
    def tokens(self): return self.u32(INFO + 0xE9C) >> 16
    def near_pot(self):
        """The pot with the Skulltula (below the door) and whatever came out of it: name and room number."""
        return [(a[0], self.u8(a[1] + 3)) for a in self.actors() if self.u16(a[1]) in (SW, POT) and abs(a[3][0] + 90) < 8 and abs(a[3][2] + 211) < 8]


def arrive(L, room, pos, yaw):
    """Set-up only: come in through the game's own "come back here" record."""
    e = L.entr["SWAMP_SPIDER_HOUSE"] << 9; r = SAVE + 0x3CB4 + 0x20
    for k in range(3): L.wf(r + 4 * k, pos[k])
    L.w16(r + 0xC, yaw & 0xFFFF); L.w16(r + 0xE, 0xDFF); L.w16(r + 0x10, e); L.w8(r + 0x12, room); L.w8(r + 0x13, 0xFF); L.w32(r + 0x14, 0); L.w32(r + 0x1C, 0)
    L.s("play.nextEntrance", e); L.w16(SAVE + 0x3F4A, 0xFFEF); L.w32(SAVE + 8, 0); L.w32(SAVE + 0x3CB0, 2)
    L.s("play.transitionType", 2); L.s("play.transitionTrigger", 20); old = L.g("play.gameplayFrames")
    for _ in range(400):
        L.wait(1)
        if L.u32(SAVE) == e and L.g("play.gameplayFrames") < old and L.g("play.transitionMode") == 0: break
    L.wait(40)


def through(L, watch=100):
    """Press A at the door until it takes, then look on. Returns [(update, room, what is where the pot stood)] for every change."""
    old = L.room(); out = []
    for i in range(watch):
        L.play("A" if i % 3 == 0 and L.room() == old else "", 1); q = (L.room(), L.near_pot())
        if not out or q != out[-1][1:]: out.append((i, *q))
    return out


def run(L, wait):
    L.walk_to(-20, -211, near=4); L.go(-0x4000, 3, "", 30); L.play("CD", 1); L.wait(wait); L.play("A", 1)      # bomb out, down on the edge
    L.walk_to(0, -185, near=6, limit=25); L.go(0, 4, "", 60); out = through(L)
    L.wait(20); L.walk_to(0, -40, near=6, limit=40); L.go(-0x8000, 14, "", 60)
    return out, through(L, 120)


def main():
    L = G(); L.setup(day=1, clock="10:00", c=("BOW", "BOMB", "HOOKSHOT"), rupees=0); L.warp("SWAMP_SPIDER_HOUSE", 0)
    arrive(L, 1, (0, 120, -230), -0x8000); start = L.save(); both = 0
    for name, wait in (("control, bomb put down at once", 12), ("bomb held 10 updates longer", 22)):
        L.load(start); there, back = run(L, wait); print(name)
        for t, rows in (("  going out", there), ("  coming back", back)):
            for r in rows: print("%s, update %3d: room %d, at the pot's place: %s" % (t, *r))
        both = [r[0] for r in back if len(r[2]) > 1]; after = [r[0] for r in back if both and r[0] > both[-1]]
        if both: print("  two at once from update %d to %d, then only the pot. Tokens: %d" % (both[0], after[0] - 1, L.tokens()))
    print("SKULLTULA DOUBLED:", "yes, while the door is open" if both else "no", "| TOKEN TWICE: does not work (gone before Link can move)")


if __name__ == "__main__": main()
