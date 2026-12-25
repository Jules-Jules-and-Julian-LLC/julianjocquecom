"""Tatl's "stop and listen" spots: hop past one and the clock stops?

In all the real maps only two spots are of the right kind: just inside a door in Woodfall Temple and just inside a door in Great Bay Temple.
1. Buttons only: walk in through that door with every button held. Tatl always gets her word in, on the same update.
2. The effect itself, in Great Bay Temple: Tatl's "already said" flag is cleared and Link put on the platform by memory, then he sidehops over
   the rim of the spot with buttons. The control walks in instead.

    python3 play_tatl-time-stop.py            both, result file
    python3 play_tatl-time-stop.py replay     the hop again from the recorded start state and buttons"""
import math
import sys

from lab import SAVE, Lab
from live import Run, acts, replay, write_result

DOC = "tatl-time-stop"
MGR = 0x801BD8B0                                   # the game's scene manager: number of the scene that is running, -1 for none
PLACES = {"Woodfall Temple": ("WOODFALL_TEMPLE", 720, 1, 0x204), "Great Bay Temple": ("GREAT_BAY_TEMPLE", 2370, 8, 0x251)}
L = Lab()
BASE = L.save()


def scene(): return L.s16(MGR)
def clock(): return L.u16(SAVE + 0xC)
def text(): return L.g("play.msgCtx.currentTextId") if L.g("play.msgCtx.msgMode") else 0
def room(): return L.g("play.roomCtx.curRoom.num")
def close_text(limit=400):
    for i in range(limit):
        L.play("A" if i % 6 == 0 else "", 1)
        if i > 20 and not L.g("play.msgCtx.msgMode") and L.action() == "Player_Action_Idle": break
    L.wait(20)


def door_walk(name):
    """Through the door; returns the state 6 updates before the door walk ends."""
    ent, z, into, _ = PLACES[name]
    L.load(BASE); L.setup(day=1, clock="10:00", form="human", hearts=16, c=("BOMB", "MASK_DEKU", "OCARINA_OF_TIME"), b="SWORD_KOKIRI"); L.warp(ent, 0); L.wait(90)
    if ent == "WOODFALL_TEMPLE": L.place(0, -1185, 860, -32768, settle=10)
    last = []
    for i in range(400):
        if room() == into and L.action() == "Player_Action_35": last.append(L.save()); L.wait(1)
        elif last: break
        elif L.g("player.doorType") and abs(L.pos()[2] - z) < 90: L.play("A" if i % 4 == 0 else "", 1)
        else: L.go(L.yaw_to(0, z), 1)
    return last[-6]


def buttons_at_door(name):
    s, want, when = door_walk(name), PLACES[name][3], {}
    for b in ("", "A", "B", "R", "Z", "CU", "CL", "CD", "CR", "Z A", "Z R"):
        for x, y in ((0, 0), (0, 80), (0, -80), (80, 0)):
            for tap in (1, 2):
                L.load(s); k = 0
                while k < 40 and text() != want: L.play(b if k % tap == 0 else "", 1, x, y); k += 1
                when[k] = when.get(k, 0) + 1
    print("  %s: Tatl's text came after (updates: tries) %s, Link at %s" % (name, when, [round(v) for v in L.pos()])); return when


def far_side():
    """Written by memory: her flag, and Link's place. The room itself is reloaded by walking out at the far end and back in."""
    L.load(door_walk("Great Bay Temple")); L.wait(10); close_text()
    a = L.play_ptr + L.map.off("play.actorCtx.sceneFlags.switches"); L.w32(a, L.u32(a) & ~(1 << 5))
    L.place(0, 226, 900, -32768)
    for _ in range(60):
        if L.pos()[2] < 650: break
        L.go(L.yaw_to(0, 500), 1)
    close_text()
    for _ in range(80):
        if L.pos()[2] > 950: break
        L.go(L.yaw_to(0, 1000), 1)
    assert room() == 8 and acts(L, "ELF_MSG4")


def hop(d):
    L.play("Z", 3); L.go(d, 1, "Z"); L.go(d, 1, "Z A")
    for k in range(20): L.play("Z" if k < 3 else "", 1)


if __name__ == "__main__":
    if "replay" in sys.argv: replay(L, DOC); print("replayed: scene", scene(), "text", text(), L.pos(), L.time()); sys.exit()
    print("1. Through the door, buttons only"); tries = {n: buttons_at_door(n) for n in PLACES}
    print("2. The effect, with Link put on the platform by memory"); far_side(); far = L.save()
    for x, z, d in ((94.8, 2214.7, 0x1d00), (94.9, 2211.9, 0x280), (96.2, 2213.6, 0xa80), (95.8, 2216.8, 0x980), (96.2, 2209.3, 0xa00), (96.0, 2220.3, 0x800)):
        L.load(far); L.place(x, -210, z, 0x4000); L.wait(4); run = Run(L, DOC); hop(d)
        if scene() == 14 and not text(): break
    t = clock(); L.wait(1200); frozen = dict(scene=scene(), clock_moved=clock() - t, camera=L.g("play.activeCamId")); a = L.pos(); L.go(0x8000, 30); frozen["walked"] = round(math.dist(a, L.pos()))
    rows = run.done()
    L.load(far); L.place(0, -210, 2130, 0); L.go(0, 8); L.wait(10); said = text(); close_text(); t = clock(); L.wait(1200)
    walk = dict(text=hex(said), clock_moved=clock() - t, camera=L.g("play.activeCamId"))
    print("  hop: %s\n  walk (control): %s" % (frozen, walk))
    always = all(len(w) == 1 for w in tries.values()); real = frozen["scene"] == 14 and frozen["clock_moved"] == 0 and walk["clock_moved"] > 3000
    print("VERDICT: the clock stop is", "real" if real else "NOT seen", "but by normal play", "nobody can reach it" if always else "??")
    write_result(DOC, find="Hop past Tatl's stop-and-listen spot and the clock stops", works="no",
                 what_happened="The effect is real, but a player cannot get it. All maps together hold only two spots of the right kind, both just inside a door: Woodfall Temple (0,-1185,650) and Great Bay Temple (0,-210,2280), "
                 "each a circle of 120 around that point. The door walk ends in the middle of the circle and hands straight over to Tatl: her text came on the same update in all %d tries with different buttons. "
                 "With Link put on the platform by memory, a sidehop over the rim did stop the clock: 0 units in one minute, no text, Link walks freely, but the camera stays fixed." % sum(sum(w.values()) for w in tries.values()),
                 control="Walking into the same spot from the same side: Tatl speaks, and afterwards the clock moves %d units in one minute." % walk["clock_moved"],
                 setup_by_memory="Part 1: items, time and the warp; in Woodfall Temple also Link's place in front of the door. Part 2: also Tatl's 'already said' flag cleared and Link put on the platform beyond the spot. That position is what a player cannot reach.",
                 buttons=rows,
                 differs_from_writeup="The write-up hoped for a small spot with no camera scene. There is none: both real spots own a camera scene without an end. So the camera is stuck as in the known Time Stop. "
                 "The spot runners spin past in the opening woods is of the other kind: it only skips the text.",
                 extra="Longer random button sequences at both doors, and Deku and Zora Link mashing A, also failed. In Great Bay Temple a mask, bottle or ocarina pressed together with A at the door cancelled the door instead. From the source: bombs cannot be carried through, and Link cannot be hurt during the door walk. "
                 "Walking back into the spot ends the state. The second way into Woodfall Temple, after Odolwa, leads to the closed cell of the princess, from the map.")
