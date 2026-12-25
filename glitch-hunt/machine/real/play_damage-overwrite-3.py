#!/usr/bin/env python3
"""damage-overwrite-3 in the real game: an unlit torch lit with a plain arrow and a bottled fish. Woodfall Temple, the torch that opens the door to the
last part of the temple.

    MM_ROM=/path/to/your/game.z64 python3 play_damage-overwrite-3.py [--save]

Written into memory: day 1, bow, bottles, and the arrival in the main room of the temple, about 190 units from the torch. The rest is buttons."""
import sys
from lab import EQUIPS, SAVE
from more import Lab2

TORCH, DOOR_FLAG = 0x1092, 0x12


class G(Lab2):
    def arrive(self, place, room, pos, yaw):
        """Set-up only: come in through the game's own "come back here" record."""
        e = self.entr[place] << 9; r = SAVE + 0x3CB4 + 0x20
        for k in range(3): self.wf(r + 4 * k, pos[k])
        self.w16(r + 0xC, yaw & 0xFFFF); self.w16(r + 0xE, 0xDFF); self.w16(r + 0x10, e); self.w8(r + 0x12, room); self.w8(r + 0x13, 0xFF); self.w32(r + 0x14, 0); self.w32(r + 0x1C, 0)
        self.s("play.nextEntrance", e); self.w16(SAVE + 0x3F4A, 0xFFEF); self.w32(SAVE + 8, 0); self.w32(SAVE + 0x3CB0, 2)
        self.s("play.transitionType", 2); self.s("play.transitionTrigger", 20); old = self.g("play.gameplayFrames")
        for _ in range(400):
            self.wait(1)
            if self.u32(SAVE) == e and self.g("play.gameplayFrames") < old and self.g("play.transitionMode") == 0: break
        self.wait(60)

    def torch(self): return [a[1] for a in self.actors() if 'SYOKUDAI' in a[0] and self.u16(a[1] + 0x1C) == TORCH][0]
    def door_flag(self): return self.g("play.actorCtx.sceneFlags.switches")[0] >> DOOR_FLAG & 1


def shot(L, up, on, button):
    """First person: draw the bow, stick towards you for a few updates (that aims up), let go, R on the next update, the bottle on update `on`."""
    t = L.torch(); L.play("CL", 14); L.play("CL", up, 0, -60); L.play("CL", 6)
    for i in range(1, 8): L.play("R" if i == 1 else button if i == on else "", 1)
    p = L.u32(t + 0x1CC) if L.u8(t + 0x1A1) & 2 else 0
    L.wait(80); word = "%08X" % L.u32(p) if p else "no hit kept"; L.wait(120); return word, L.s16(t + 0x1DC) != 0


def to_the_door(L):
    """Walk to the locked door and try it. Returns the room Link ends up in."""
    L.until(lambda: L.g("play.csCtx.state") == 0 and "CsAction" not in L.action(), 200); L.walk_to(0, -560, near=15, limit=120); L.go(-0x8000, 40, "", 60)
    for i in range(60): L.play("A" if i % 5 == 0 else "", 1)
    L.wait(40); return L.g("play.roomCtx.curRoom.num")


def main(save):
    L = G(); L.setup(day=1, clock="10:00", c=("BOW", "BOTTLE", "BOTTLE"), items={18: "BUG", 19: "FISH"})
    for f in range(4):
        for c, slot, item in ((2, 18, "BUG"), (3, 19, "FISH")): L.w8(EQUIPS + 4 * f + c, L.items[item]); L.w8(EQUIPS + 0x10 + 4 * f + c, slot)
    L.warp("WOODFALL_TEMPLE", 0); L.wait(40); L.arrive("WOODFALL_TEMPLE", 1, (-200, -1185, -490), -0x4000); start = L.mark("damage-overwrite-3" if save else None)
    for name, up, on, button in (("control, arrow without a bottle", 6, 3, ""), ("control, arrow + bugs", 6, 3, "CD"), ("control, fish one update early", 6, 2, "CR"), ("control, flat shot + fish", 0, 3, "CR")):
        L.load(start); word, lit = shot(L, up, on, button); print("%-32s word at the kept address %-11s torch %s, room after trying the door: %d" % (name, word, "LIT" if lit else "out", to_the_door(L)))
    ok = 0
    for up in (5, 7, 6):
        L.load(start); word, lit = shot(L, up, 3, "CR"); flag = L.door_flag(); room = to_the_door(L); ok += lit and room == 0
        print("%-32s word at the kept address %-11s torch %s, door flag %d, room after the door: %d" % ("ARROW + FISH, stick back %d" % up, word, "LIT" if lit else "out", flag, room))
    if save: L.export("damage-overwrite-3")
    print("TORCH LIT WITHOUT FIRE:", "WORKS" if ok == 3 else "%d of 3" % ok)


if __name__ == "__main__": main("--save" in sys.argv)
