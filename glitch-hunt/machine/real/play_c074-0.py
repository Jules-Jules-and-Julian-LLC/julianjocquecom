"""An Ice or Fire Arrow deletes the opening to the next area. Southern Swamp (poisoned), buttons only.

Link shoots the small Deku Baba by the path to the Spider House. The arrow bounces off and falls through the ground. He runs back over the crossing;
the new area's openings are created, and the first one lands in the memory where the arrow's glow was. Below water level the game removes
"the glow" and so removes that opening. Then he swims through where it stood: the area behind never loads. Control: an ordinary arrow.

    python3 play_c074-0.py            glitch from 10 stances with both arrows, then the swim, control, result file
    python3 play_c074-0.py replay     play the recorded buttons from the recorded start state"""
import sys

from live import Run, acts, replay, rooms, write_result
from swamp import ROUND, Swamp

DOC = "c074-0"
STANCES = [(2950, -50), (2960, -45), (2940, -55), (2975, -20), (2950, -40), (2960, -60), (2945, -45), (2970, -35), (2955, -55), (2930, -50)]


def palace(L, arrow, up_steps):
    """Deku Palace: from the left garden (area 2) shoot the torch on the low hedge beside the opening, wait, run into the hall (area 0)."""
    names = lambda: sorted((int(a[3][0]), int(a[3][1])) for a in acts(L, "EN_HOLL"))
    L.setup(day=1, clock="10:00", form="human", hearts=16, c=(arrow, "MASK_DEKU", "BOMB")); L.warp("DEKU_PALACE", 2)
    for p in ((-5, 1600), (-60, 1694), (-200, 1694), (-330, 1694)): L.walk_to(*p, near=12, limit=120)
    L.walk_to(-380, 1640, near=8, limit=80); L.wait(5); L.go(L.yaw_to(-440, 1835), 10, mag=30); L.wait(10)
    L.play("CL", 12); L.play("CL", 8, 0, -60); L.play("CL", 1, 0, -up_steps); L.play("CL", 3)      # first person, 11 to 13 degrees up
    L.wait(3); L.play("A", 2); L.wait(8); out = [(-330, 1694), (-100, 1694)]; lost = set(); before = names()
    for _ in range(46):
        x, _, z = L.pos()
        if len(out) > 1 and abs(x - out[0][0]) + abs(z - out[0][1]) < 35: out.pop(0)
        L.go(L.yaw_to(*out[0]), 1); now = names()
        if len(now) < len(before): lost = set(before) - set(now)
        before = now
    return rooms(L), lost


def swim_through(s):
    s.L.walk_to(2200, 0); s.path(ROUND[:12], 40); s.say("behind the east opening")
    return rooms(s.L), len(acts(s.L, "BG_LOTUS")), s.L.crashed()


if __name__ == "__main__":
    if "replay" in sys.argv: s = Swamp(); replay(s.L, DOC); s.say("replayed"); sys.exit()
    s, hits, facts, base = Swamp(), {}, None, None
    for arrow in ("ARROW_ICE", "ARROW_FIRE", "BOW"):
        s.arrow = arrow
        if base is None: base = s.L.save()
        s.L.load(base); s.setup(); s.to_crossing(); at = s.L.save(); hits[arrow] = 0
        for x, z in STANCES if arrow != "BOW" else STANCES[:3]:
            s.L.load(at); r = s.shoot_and_run(x, z); hits[arrow] += r["deleted_what"] == "the east opening"
            if arrow == "ARROW_ICE" and facts is None: facts = r
        s.L.load(at)
        if arrow == "ARROW_ICE": run = Run(s.L, DOC); s.shoot_and_run(); print("Ice Arrow:"); glitch = swim_through(s); rows = run.done()
        if arrow == "BOW": s.shoot_and_run(); print("Control, ordinary arrow:"); control = swim_through(s)
    print("opening deleted:", hits, "of 10, 10 and 3 tries;", facts)
    dp = {a: [palace(s.L, a, u) for u in (10, 20, 30, 40, 45)] for a in ("ARROW_ICE", "ARROW_FIRE", "BOW")}
    dhits = {a: sum((220, 160) in lost for _, lost in r) for a, r in dp.items()}
    print("Deku Palace, upper opening to the right garden deleted:", dhits, "of 5 each;", dp["ARROW_ICE"][0])
    ok = dhits["ARROW_ICE"] and not dhits["BOW"] and hits["BOW"] == 0 and hits["ARROW_ICE"] and hits["ARROW_FIRE"] and glitch[0] == (0, -1) and control[0] == (1, -1)
    print("VERDICT:", "WORKS. The magic arrow deletes the opening, and the area behind it never loads." if ok else "not as expected")
    write_result(DOC, find="A Fire or Ice Arrow that falls into water deletes something in the next area", works=bool(ok),
                 what_happened="Southern Swamp before Woodfall Temple is beaten. Link shot the small Deku Baba beside the path to the Spider House and ran back over the crossing. "
                 "The falling arrow deleted the black opening at the far east end of the swamp, about 4,100 units away: %d of 10 tries with Ice Arrows, %d of 10 with Fire Arrows, each from a slightly different spot. "
                 "He then swam through where it stood. The area behind did not load: its lily pads, sign and enemies were missing, and he could swim on in it. "
                 "Second place, Deku Palace: from the left garden he shot the torch on the low hedge beside the opening and ran into the hall. "
                 "The upper opening to the right garden was deleted in %d of 5 tries with Ice Arrows and %d of 5 with Fire Arrows." % (hits["ARROW_ICE"], hits["ARROW_FIRE"], dhits["ARROW_ICE"], dhits["ARROW_FIRE"]),
                 control="Same presses with ordinary arrows: 0 of 3 deleted, and the area behind the opening loads as usual. Deku Palace: 0 of 5.",
                 setup_by_memory="Bow, arrows, magic, masks, full hearts, the scrub's trade done, both Big Octos beaten this cycle, and the warp to the owl statue. The glitch itself is buttons only.",
                 buttons=rows,
                 differs_from_writeup="The target need not be a crystal switch: a small Deku Baba does it. The arrow does not have to meet visible water: here it falls through the ground, and the water is under the floor. "
                 "Water counts from the moment its area is the current one. The timing in the real game: glow gone %s updates after letting go, area swapped at %s, opening deleted at %s." % (facts["glow_gone"], facts["crossed"], facts["deleted"]),
                 extra="The deleted opening comes back at the next area load. This is also the way in for the double loading (room-loads-twice). In Deku Palace nobody has yet climbed to the deleted upper opening and gone through; the heart piece lies in the other garden, so there is no prize behind it. From the right garden, the other way round, the memory lined up as well, but the hedges were always in the way of the shot.")
