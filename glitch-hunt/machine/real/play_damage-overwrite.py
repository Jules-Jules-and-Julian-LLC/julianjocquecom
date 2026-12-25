"""Deku Link freezes the waterfall in Great Bay Temple's central room with a bubble and a fish, no Ice Arrows. Then he climbs up behind it.

The fish has to land in the memory the bubble left, so the first free gap must be big enough. Leaving the central room by the way he came and
coming back twice makes it so. Controls: the same without the fish, and the fish without going out and in.

    python3 play_damage-overwrite.py            glitch and controls, result file
    python3 play_damage-overwrite.py replay     the glitch again from the recorded start state and buttons"""
import math
import sys

from lab import Lab
from live import Run, acts, replay, write_result

DOC = "damage-overwrite"
L = Lab()


def room(): return L.g("play.roomCtx.curRoom.num")
def talking(): return L.g("play.msgCtx.msgMode") or L.action() == "Player_Action_Talk"
def frozen(): return bool(L.u32(L.play_ptr + L.map.off("play.actorCtx.sceneFlags.switches")) & 8)      # the waterfall's own switch
def fall(): return acts(L, "BG_DBLUE_WATERFALL")[0][1]
def close_text():
    for i in range(400):
        if not talking(): break
        L.play("A" if i % 4 == 0 else "", 1)


def gap():
    """size of the first free piece of memory that a bubble fits into"""
    n = L.g("zelda_arena.head")
    while n:
        if L.u16(n + 2) and L.u32(n + 4) >= 0x280: return L.u32(n + 4)
        n = L.u32(n + 8)


def go(x, z, near=14, mag=80):
    for _ in range(150):
        close_text(); p = L.pos()
        if math.hypot(p[0] - x, p[2] - z) < near: break
        L.go(L.yaw_to(x, z), 1, mag=mag)


def arrive():
    """Front door of the temple, then the walkway above the second room (placed there by memory), where the central room begins."""
    L.setup(day=1, clock="10:00", form="human", hearts=16, c=("FISH", "MASK_DEKU", "OCARINA_OF_TIME"), b="SWORD_KOKIRI"); L.warp("GREAT_BAY_TEMPLE", 0); L.wait(90)
    for i in range(1500):
        if talking(): close_text()
        elif L.action() in ("Player_Action_35", "Player_Action_CsAction"): L.wait(1)
        elif room() != 13: break
        elif L.g("player.doorType") and L.pos()[2] < 2440: L.play("A" if i % 4 == 0 else "", 1)
        else: L.go(L.yaw_to(0, 2370), 1)
    L.place(0, 226, 900, -32768)


def to_waterfall(times):
    go(0, 640); L.wait(15)
    for _ in range(times): go(0, 900); L.wait(15); go(0, 640); L.wait(15)
    L.play("CD", 2); L.wait(120)
    go(0, 560); go(0, 330); go(0, 125); here, log = L.save(), list(L.log)
    for k in range(40):                                                          # the ring in the middle is narrow: keep the first try that gets round it
        L.load(here); L.log = list(log); L.wait(k // 4 * 5); x = (38, 34, 42, 30)[k % 4]
        for p in ((x, 75), (62, 20), (62, -20), (x, -75), (0, -125)): go(*p)
        if L.pos()[1] > 100 and L.pos()[2] < -100: break
    go(0, -300); go(0, -415, near=8); L.wait(10)


def bubble(press):
    """Hold B 16 updates, let go; A leaves the first-person view, C-left is the fish. Reports what the waterfall read."""
    w, read, kept = fall(), 0, False
    L.play("Z", 6); L.play("Z B", 16)
    for k in range(150):
        L.play("A" if k == 1 else "CL" if k == press else "", 1); a = L.u32(w + 0x180); kept |= bool(L.u8(w + 0x155) & 2)
        if a: read = L.u32(a)
        if frozen(): return dict(frozen=True, press=press, read="%08X" % read)
    return dict(frozen=False, press=press, hit_kept=kept, read="%08X" % read)


def behind(limit=420):
    """Run at the waterfall, climb, open the door. Seconds it took, or None."""
    for i in range(limit):
        if L.g("player.doorType") and L.pos()[1] > 290: L.play("A" if i % 4 == 0 else "", 1)
        elif L.action() == "Player_Action_50": L.play("", 1, 0, 80)
        else: L.go(L.yaw_to(0, -755), 1)
        if room() == 12 and L.action() == "Player_Action_Idle": return i / 20


if __name__ == "__main__":
    if "replay" in sys.argv: replay(L, DOC); print("replayed: frozen", frozen(), "| room", room(), L.pos()); sys.exit()
    arrive(); start = L.save()
    print("Control 1, straight to the waterfall, never back out"); to_waterfall(0); g0 = gap(); s, spot = L.save(), L.pos(); once = []
    for p in range(3, 9): L.load(s); once.append(bubble(p))
    print("  gap 0x%X, Link at %s, presses 3 to 8: %s" % (g0, [round(v) for v in spot], once))
    print("Out and back in twice"); L.load(start); run = Run(L, DOC); to_waterfall(2); g2 = gap(); s, log, dist = L.save(), list(L.log), round(546 + L.pos()[2]); hits = []
    for p in range(3, 9):
        L.load(s); r = bubble(p)
        if r["frozen"]: hits.append(r)
    print("  gap 0x%X, %d units from the middle, frozen at press %s" % (g2, dist, [h["press"] for h in hits]))
    L.load(s); none = bubble(999); L.wait(150); wet = behind(); print("  control 2, bubble without fish: %s, behind the water: %s" % (none, wet))
    L.load(s); L.log = log; best = bubble(hits[0]["press"]) if hits else {}; L.wait(150); dry = behind(); rows = run.done(); print("  glitch: %s, through the door behind after %s s" % (best, dry))
    works = bool(hits) and dry is not None and not none["frozen"] and wet is None and not any(o["frozen"] for o in once) and any(o["hit_kept"] for o in once)
    print("VERDICT:", "WORKS: the waterfall freezes without Ice Arrows and the room behind is open" if works else "does not work")
    write_result(DOC, find="Damage Flag Corruption on a Great Bay Temple waterfall: Deku bubble and a fish", works=works,
                 what_happened="In the central room Deku Link blew a bubble at the waterfall in front of the north door, left the first-person view with A, and pressed the fish on update %d after letting go of B, %d units from the "
                 "middle of the waterfall. When the bottle action ended the waterfall read %s as the kind of attack and froze. He climbed the wall behind it and went through the door into the next room in %s seconds."
                 % (best["press"], dist, best["read"], dry),
                 control="Without the fish nothing freezes, and running at the water for 21 seconds did not get him behind it. With the fish but without going out and in first (gap 0x%X instead of 0x%X), presses 3 to 8 all failed: the press on update 5 was in time and the hit waited, but the waterfall read %s, which is no ice." % (g0, g2, next(o["read"] for o in once if o["hit_kept"])),
                 setup_by_memory="Items, magic, time, the warp to the temple door, and Link's place on the walkway above the second room, just before the central room. Everything after that is buttons only, the climb and the door too.",
                 buttons=rows,
                 differs_from_writeup="Holding Z does not keep Deku Link out of the first-person view, so A, R or Z is needed before the fish. On a first visit the memory gap is too small (0x770, needed 0x28C0). "
                 "Going back out and in twice or three times fixes that; it worked in all 13 orders of mask and walking tried. The press depends on the distance: update 4 at 107 units, 5 at 116, 6 at 129 and 138.",
                 extra="Eleven other bottle contents (bugs, spring water, hot spring water, fairy, egg, princess, seahorse, mushroom, loach, poe, big poe) were tried in the small gap only: none froze it. "
                 "Thawing the three frozen waterfalls of the see-saw room was not possible to set up: its first gap stayed too small in 10 short routes that ended there. The other uses in the write-up (knight, torch, boulders) were not tried in the real game.")
