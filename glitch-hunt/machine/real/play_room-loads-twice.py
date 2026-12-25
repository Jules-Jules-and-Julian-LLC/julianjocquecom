"""Area loaded twice: Ikana Canyon, the area with the loose heart piece behind Sakon's hideout.

What is real here: the doubling and what it pays. What is NOT done with buttons: getting back past the opening without touching
its box. That one step is written into memory (the glitch part), because no real opening lets Link do it on foot (see the sideways test)."""
import sys

from lab import INFO, INV, SAVE, Lab
from live import Run, acts, rooms, replay, write_result

DOC = "room-loads-twice"
L = Lab()
BASE = L.save()


def pieces(): return L.u16(INFO + 0x10) // 16 * 4 + (L.u32(INV + 0x4C) >> 28)      # everything counted in quarter hearts
def copies(): return sum(1 for a in acts(L, "EN_ITEM00") if a[2] & 0xFF == 6)
def dist():                                                                      # to the plane of the dry opening, minus = canyon side
    x, _, z = L.pos(); return round((x - 1992) * .875 + (z - 3502) * .485)


def begin():
    L.load(BASE)
    L.setup(day=1, clock="10:00", form="deku", hearts=8, c=("OCARINA_OF_TIME", "MASK_DEKU", "BOMB"), flags={"62_20": 1})
    L.warp("IKANA_CANYON", 6)


def step_up_and_back(n):
    for _ in range(n):
        L.walk_to(1900, 3425, near=12); L.wait(3); L.walk_to(1790, 3380, near=10); L.wait(3)


def fetch():
    """Through the opening to the scrub's flower, fly to the ledge, stand there until nothing more is handed over."""
    for x, z in ((1900, 3425), (1990, 3500), (2150, 3590), (2300, 3760), (2450, 3950), (2600, 4150)): L.walk_to(x, z)
    L.walk_to(2659, 4263, near=6); L.wait(5); L.play("A", 45); L.wait(1)
    for i in range(260):
        L.go(L.yaw_to(3238, 3901), 1)
        if i > 30 and L.action() == "Player_Action_13": break
    L.walk_to(3238, 3901, near=4, limit=60); calm = 0
    while calm < 40:                                                             # the pieces are handed over one after the other
        m = L.g("play.msgCtx.msgMode"); calm = 0 if m or L.action() == "Player_Action_65" else calm + 1
        L.play("A" if m and L.g("play.gameplayFrames") % 8 == 0 else "", 1)
        if calm % 10 == 9: L.walk_to(3238, 3901, near=4, limit=5)


def trick(film=False):
    begin(); before = pieces()
    L.place(1500, -300, 3400, 0x4000, settle=20)                                 # THE WRITTEN STEP: past the opening, box not touched
    print("  back in the canyon: areas loaded", rooms(L), "(4 = the one with the heart piece; the canyon itself is 0)")
    run = Run(L, DOC) if film else None
    step_up_and_back(3); L.walk_to(1900, 3425); L.walk_to(1990, 3500); n = copies(); fetch()
    rows = run.done() if run else None
    print("  heart pieces lying there: %d, quarter hearts gained: %d" % (n, pieces() - before))
    return n, pieces() - before, rows


def control():
    begin(); before = pieces()
    L.walk_to(2210, 3640); L.walk_to(1990, 3500); L.walk_to(1790, 3380); L.wait(5)     # the same trip on foot, through the box
    print("  walked back: areas loaded", rooms(L))
    step_up_and_back(4); L.walk_to(1900, 3425); L.walk_to(1990, 3500); n = copies(); fetch()
    print("  heart pieces lying there: %d, quarter hearts gained: %d" % (n, pieces() - before))
    return n, pieces() - before


def sideways():
    """Inside the box of the dry opening, push against both walls for 4 seconds each: how far from the middle can Link get?"""
    begin(); L.walk_to(2210, 3640); L.walk_to(1950, 3450, near=12); far = 0
    for yaw in (0x5F00, -0x2100 - 0x8000 + 0x8000):                              # along the opening, one way and the other
        for _ in range(80):
            L.go(yaw, 1); x, _, z = L.pos()
            if abs(dist()) < 150: far = max(far, abs(round((x - 1992) * .485 - (z - 3502) * .875)))
    print("  farthest from the middle: %d units; the box is 280 wide each way" % far); return far


if __name__ == "__main__":
    if "replay" in sys.argv:
        replay(L, DOC); print("replayed: quarter hearts now", pieces(), rooms(L), L.pos()); sys.exit()
    print("Glitch (with the one written step):"); n, got, rows = trick(film=True)
    print("Control (same trip on foot):"); cn, cgot = control()
    print("Leaving the box sideways:"); side = sideways()
    ok = got == n > 1 and cgot == 1 and side < 280
    print("VERDICT:", "PARTLY. The doubling is real and pays (%d heart pieces instead of %d), but no way was found to get round an opening "
          "on foot, so the start of the trick had to be written into memory." % (got, cgot) if ok else "not as expected")
    write_result(DOC, find="An area loaded twice, with two copies of everything lying in it", works="partly" if ok else False,
                 what_happened="Ikana Canyon, the area with the loose heart piece behind Sakon's hideout. With Link on the canyon side while only the far area "
                 "was loaded, every walk up to the dark opening loaded the far area again. After four walks up there were %d heart pieces on the ledge. "
                 "He walked through, flew over with the scrub's flower and stood there: all were handed over one after the other, %d quarter hearts, "
                 "so one whole new heart and one piece. No crash." % (n, got),
                 control="The same trip with Link walking back through the opening: the areas swap as they should, 1 heart piece, 1 quarter heart.",
                 setup_by_memory="Items, Deku form, the scrub's trade done, warp to Sakon's hideout. PART OF THE GLITCH was also written: Link was put on the canyon side "
                 "of the opening without walking through it. That skips exactly the step that has no known way on foot. The loading, the copies and the pick-ups were buttons only.",
                 buttons=rows,
                 differs_from_writeup="Stepping out of the box sideways looks impossible in the real maps: all 32 openings of this kind stand in tunnels narrower than the box. "
                 "At 23 of them Link was put inside the box in the running game and pushed against both walls: never more than 95 units from the middle where 150 are needed "
                 "(136 in Ikana, where 280 are needed). The other 9 were only checked on the map (in the game the test there failed to run properly: Link could not move or fell out of the world). "
                 "By the map the tunnels also have ceilings or are too high to fly over; that was not tried. "
                 "Deku Palace, called the best prize, has only clear openings, which by the code never load an area that is already there.",
                 extra="Best place if anyone finds a way round: Ikana Canyon, from the hideout side back to the canyon side. The same kind of opening guards a loose heart piece in Southern Swamp, Goron Village and Pirates' Fortress.")
