"""An area loaded twice. Two parts, because no single place does everything:

1. Southern Swamp (poisoned), BUTTONS ONLY: an Ice Arrow deletes the black opening Link leaves through (see play_c074-0.py), so the game still counts
   him in the first half. At the other opening it loads that half once more. The memory then holds two heart pieces. BUT: this only runs on because
   the emulator here draws nothing. With the real drawing program of the graphics chip the game hangs at the first picture after the
   second load: the new copy lies over the last 38 KB of the old one, and the old one is still drawn. `graphics` shows that.
2. Ikana Canyon, ONE STEP WRITTEN TO MEMORY (Link is put past the opening): the smaller area fits several times, is drawn without trouble, and pays.

    python3 play_room-loads-twice.py            both parts with controls, result file
    python3 play_room-loads-twice.py replay     Ikana again from the recorded start state and buttons
    python3 play_room-loads-twice.py graphics   both recorded runs with real drawing (needs ../video/build.sh, about 3 minutes)"""
import json
import os
import sys

if "graphics" in sys.argv: os.environ["GH_EMU_LIBDIR"] = os.environ.get("GH_VIDEO_LIBDIR", "/home/user/ext/glitch-hunt-video")
from lab import INFO, INV, SAVE, Lab
from live import RUNS, Run, acts, replay, rooms, write_result
from swamp import ROUND, THROUGH_WEST, Swamp

DOC, SWAMP = "room-loads-twice", "room-loads-twice-swamp"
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


def ikana_trick():
    begin(); before = pieces()
    L.place(1500, -300, 3400, 0x4000, settle=20)                                 # THE WRITTEN STEP: past the opening, box not touched
    print("  back in the canyon: areas loaded", rooms(L), "(4 = the one with the heart piece; the canyon itself is 0)")
    run = Run(L, DOC)
    step_up_and_back(3); L.walk_to(1900, 3425); L.walk_to(1990, 3500); n = copies(); fetch()
    rows = run.done()
    print("  heart pieces lying there: %d, quarter hearts gained: %d" % (n, pieces() - before))
    return n, pieces() - before, rows


def ikana_control():
    begin(); before = pieces()
    L.walk_to(2210, 3640); L.walk_to(1990, 3500); L.walk_to(1790, 3380); L.wait(5)     # the same trip on foot, through the box
    print("  walked back: areas loaded", rooms(L))
    step_up_and_back(4); L.walk_to(1900, 3425); L.walk_to(1990, 3500); n = copies(); fetch()
    print("  heart pieces lying there: %d, quarter hearts gained: %d" % (n, pieces() - before))
    return n, pieces() - before


def swamp(arrow, film=False):
    L.load(BASE); s = Swamp(arrow, L); s.setup(); s.to_crossing(); before = s.quarters(); run = Run(L, SWAMP) if film else None
    s.shoot_and_run(); L.walk_to(2200, 0); L.wait(5); s.mask("CD"); s.path(ROUND, 40); s.say("in front of the west opening")
    s.path(THROUGH_WEST, 25, 120); s.say("through the west opening"); lying = s.pieces_lying()
    s.to_roof(); L.wait(60); got = s.quarters() - before
    if run: run.done()
    print("  heart pieces credited (without graphics):", got); return lying, got


def graphics():
    for doc in (DOC, SWAMP):
        L.ram.load_state_file(os.path.join(RUNS, doc + ".ghs")); n = twice = 0
        for b, x, y, k in json.load(open(os.path.join(RUNS, doc + ".buttons.json"))):
            for _ in range(k):
                if L.crashed(): break
                L.play(b, 1, x, y); n += 1
                if not twice and rooms(L)[0] == rooms(L)[1]: twice = n
        print("%s: area loaded twice at update %d of %d; %s" % (doc, twice, n, "HANGS: " + str(L.crashed()) if L.crashed() else "drawn to the end without trouble"))


if __name__ == "__main__":
    if "replay" in sys.argv: replay(L, DOC); print("replayed: quarter hearts now", pieces(), rooms(L), L.pos()); sys.exit()
    if "graphics" in sys.argv: graphics(); sys.exit()
    print("Swamp, Ice Arrow, buttons only:"); sn, sgot = swamp("ARROW_ICE", film=True)
    print("Swamp, control with an ordinary arrow:"); scn, scgot = swamp("BOW")
    print("Ikana, with the one written step:"); n, got, rows = ikana_trick()
    print("Ikana, control on foot:"); cn, cgot = ikana_control()
    ok = (sn, scn, cgot) == (2, 1, 1) and got == n > 1
    print("VERDICT:", "PARTLY. Buttons alone load an area twice (Southern Swamp), but with real graphics the game hangs there. In Ikana the copies are drawn "
          "and pay (%d heart pieces instead of %d), but one step was written to memory." % (got, cgot) if ok else "not as expected")
    write_result(DOC, find="An area loaded twice, with two copies of everything lying in it", works="partly" if ok else False,
                 what_happened="Two places, neither complete. (1) Southern Swamp before Woodfall Temple is beaten, buttons only: an Ice Arrow deleted the black opening "
                 "at the east end, Link walked out through the gap, and the west opening loaded the first half again. %d heart pieces then existed on the boat house roof, "
                 "and without graphics both were collected (%d). With real drawing the game HANGS at the first picture after the second load, 4 runs of 4, so on a console "
                 "this is most likely a freeze and not a second heart piece. Same in the cleaned swamp. (2) Ikana Canyon behind Sakon's hideout: %d copies, %d heart pieces collected, "
                 "drawn to the end with real graphics without trouble, but Link was put past the opening by writing his position." % (sn, sgot, n, got),
                 control="Swamp, same presses with an ordinary arrow: opening stays, areas swap as they should, 1 heart piece, and the walk is drawn without a hang. "
                 "Ikana, same trip on foot: 1 heart piece.",
                 setup_by_memory="Both: items and the warp. Swamp: also the scrub's trade done and both Big Octos beaten this cycle; the glitch itself is buttons only. "
                 "Ikana: also Deku form, the scrub's trade, and PART OF THE GLITCH: Link's position on the canyon side of the opening.",
                 buttons=rows,
                 differs_from_writeup="Leaving the opening's box sideways, the way the write-up hoped for, fails in the real maps: at 23 of 32 openings Link got at most 95 units "
                 "from the middle where 150 are needed (136 in Ikana, where 280 are needed); the other 9 are from the map only. Deleting the opening with a Fire or Ice Arrow is the way that works. "
                 "Deku Palace has only clear openings, which by the code never load an area that is already there.",
                 extra="The buttons listed are the Ikana run; the swamp run is recorded beside it as room-loads-twice-swamp. Why the swamp hangs: the area is 121 KB, the memory "
                 "for areas is smaller than two of those, so the new copy lies over the last 38 KB of the old one. The old copy is still drawn until Link is through, and one of its "
                 "damaged parts covers nearly the whole map, so looking away does not help. The runs without graphics cannot show this. "
                 "Not tried, only read from the map: Pirates' Fortress, the sewer with the loose heart piece, has a door and a black opening side by side; it would need two arrow deletions in a row.")
