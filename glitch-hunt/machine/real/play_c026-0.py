#!/usr/bin/env python3
"""c026-0 (Index Warp) in the real game: with only the hidden owl of West Clock Town awake, the Song of Soaring takes Link to
owl statues he never touched.

    MM_ROM=/path/to/your/game.z64 python3 play_c026-0.py [--save]

Written to memory: items and songs, no owl awake, which map regions count as visited, and Link's spot beside the hidden owl (it stands
behind the way out to South Clock Town; how to get over that floor is known to runners and was not repeated).
Everything after "start" is buttons: hit the owl, look at the map, play the song, warp. Control: the same with no owl awake, and with
one ordinary owl awake as well."""
import sys

from more import INFO, SAVE, Lab2

SAVING = "--save" in sys.argv
OWLS = 0x22 + SAVE + 0x24
REGIONS = SAVE + 0x24 + 0xF38
OWL = ("Great Bay Coast", "Zora Cape", "Snowhead", "Mountain Village", "South Clock Town", "Milk Road", "Woodfall", "Southern Swamp",
       "Ikana Canyon", "Stone Tower", "(tenth map region)")
REGION = ("Great Bay", "Zora Hall", "Romani Ranch", "Deku Palace", "Woodfall", "Clock Town", "Snowhead", "Ikana Graveyard", "Ikana Canyon",
          "Goron Village", "Stone Tower")

L = Lab2(); pc = L.play_ptr + L.map.off("play.pauseCtx.state") - 0x1EC
state = lambda: L.u16(pc + 0x1EC)
cursor = lambda: L.s16(pc + 0x238 + 2 * 4)                                      # cursorPoint[PAUSE_WORLD_MAP]


def ready(regions, owls=0):
    L.setup(day=1, clock="10:00", c=("OCARINA_OF_TIME", "BOMB", "BOW"), owls=owls)
    L.w16(INFO + 6, 3); L.w32(REGIONS, regions)
    L.warp("WEST_CLOCK_TOWN", 0); L.w32(REGIONS, regions)
    L.place(-640, 100, -1100, yaw=0x4000, settle=20)


def wake():
    for _ in range(3): L.play("B", 1); L.wait(12)
    L.until(lambda: L.u16(OWLS) & 0x8000, 150); L.wait(30)


def look(region):
    """Open the pause map, push the cursor to a region, close."""
    L.play("START", 1); L.until(lambda: state() == 6, 100); L.wait(5)
    L.play("R", 1); L.wait(25)                                                  # item page -> map page
    seen = []
    for _ in range(14):
        seen.append(cursor())
        if cursor() == region and L.s16(pc + 0x258) == 0: break
        L.play("", 2, 80, 0); L.wait(5)
    L.play("START", 1); L.until(lambda: state() == 0, 100); L.wait(5)
    return cursor()


def soar():
    """Song of Soaring, A, A (Yes). Returns where Link ends up, or None if the map never opened."""
    L.play("CL", 1); L.wait(30)
    for n in ("CD", "CL", "CU") * 2: L.play(n, 2); L.wait(3)
    if L.until(lambda: state() == 0x17, 220) is None: return None, L.g("play.msgCtx.currentTextId")
    L.wait(5); at = cursor(); L.play("A", 1); L.wait(15); L.play("A", 1)
    old = L.g("play.gameplayFrames"); e = L.u32(SAVE)
    done = L.until(lambda: L.u32(SAVE) != e or L.g("play.gameplayFrames") < 5, 500)
    if done is None: return at, "stuck: " + L.scene()
    L.until(lambda: L.g("play.transitionMode") == 0 and L.g("player.csAction") == 0, 300); L.wait(100)
    return at, "%s %s" % (L.scene(), L.pos())


rows = []
ready(1 << 5)                                                                   # only Clock Town visited: a very young save
start = L.mark("c026-0" if SAVING else None)
wake(); print("the hidden owl was hit; owl bits now %04X" % L.u16(OWLS)); at, w = soar()
if SAVING: L.export("c026-0")
print("map never opened, nothing but Clock Town visited: cursor on %d, lands in %s" % (at, w)); first = w
for r in range(11):
    ready((1 << 11) - 1); wake(); c = look(r); at, w = soar()
    rows.append((r, c, at, w)); print("map cursor on %-16s -> %-20s lands in %s" % (REGION[r], OWL[r], w), flush=True)
L.load(start); at, none = soar(); print("control 1, no owl awake       :", "no map, the game only shows text %x" % none if at is None else (at, none))
ready((1 << 11) - 1, owls=0x10); wake(); look(0); at, one = soar(); print("control 2, Clock Town owl too:", at, one)
works = "GYOSON" in first and sum("stuck" not in str(r[3]) for r in rows) >= 10
print("C026-0:", "WORKS" if works else "does not work")
