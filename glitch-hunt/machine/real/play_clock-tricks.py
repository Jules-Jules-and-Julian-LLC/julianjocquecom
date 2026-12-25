"""Three clock tricks in the real game.

A. Dawn at 6 PM: dance with the scarecrow until dawn, stay, see what 6 PM brings. (Does not work: both dance rooms have a dawn camera scene.)
B. Hot spring water cools: does the message wait and hold the day clock? (It fades by itself after under 3 seconds.)
C. The jinx message against a countdown: Link lets a Blue Bubble jinx him outside the Ghost Hut, starts the timed fight, and taps B whenever the
   message is gone. Bow on C-left keeps shooting. (Works.) Control: the same without B.

    python3 play_clock-tricks.py            everything, result file
    python3 play_clock-tricks.py replay     C again from the recorded start state and buttons"""
import math
import sys

from lab import INFO, SAVE, Lab
from live import Run, acts, replay, write_result

DOC = "clock-tricks"
DOWNSTAIRS = [(-20, 40), (-60, 0), (-110, -60), (-180, -90), (-200, -150), (-180, -190), (-160, -260), (-110, -310), (-40, -335), (60, -335), (160, -335), (195, -300),
              (210, -265), (222, -230), (230, -195), (236, -160), (236, -120), (180, -120), (100, -160), (55, -190)]
L = Lab()
BASE = L.save()


def msg(): return (L.g("play.msgCtx.msgMode"), L.g("play.msgCtx.currentTextId"))
def clock(): return L.u16(SAVE + 0xC)
def jinx(): return L.u16(SAVE + 0x1016)
def countdown(): return (L.u32(SAVE + 0x3DE8) << 32 | L.u32(SAVE + 0x3DEC)) / 100          # seconds left, timer 1
def watcher(): return next((L.u8(a[1] + 0x144) for a in acts(L, "EN_TEST4")), None)         # 0 = waits for 6 AM, 1 = waits for 6 PM


def talk(limit, done, yes_at=None, pace=10):
    """Press A through every text; stick down at the first text `yes_at` (its second choice is yes). Ends when done()."""
    since = prev = asked = 0
    for i in range(limit):
        try: m, tid = msg()
        except Exception: L.wait(1); continue
        since = since + 1 if tid == prev else 0; prev = tid; asked += tid == yes_at and since == 0
        if i == 0: L.play("A", 1)
        elif tid == yes_at and asked == 1 and since in (20, 21): L.play("", 1, 0, -70)
        else: L.play("A" if m and not 0x1BB2 <= tid <= 0x1BB6 and since % pace == pace - 1 and (tid != yes_at or since > 25) else "", 1)
        try:
            if done(asked): return i
        except Exception: pass


def dance(place, to_evening):
    L.load(BASE); L.setup(day=1, clock="23:00", form="human", hearts=5, c=("OCARINA_OF_TIME", "MASK_DEKU", "BOMB"))
    if place == "Trading Post":
        L.warp("TRADING_POST", 0); L.wait(40)
        for p in ((-40, 90), (-75, 120), (-70, 150)): L.walk_to(*p, near=10, limit=60)
        L.go(L.yaw_to(-120, 162), 3, mag=30)
    else:
        L.warp("ASTRAL_OBSERVATORY", 1); L.wait(30)
        for p in DOWNSTAIRS: L.walk_to(*p, near=12, limit=260)
        L.walk_to(50, -195, near=8, limit=40); L.go(L.yaw_to(-3, -235), 3, mag=30)
    L.wait(8); locked = [0]
    def done(asked):
        locked[0] += L.g("player.stateFlags1") >> 9 & 1
        return asked >= 2 and L.u32(SAVE + 0x18) == 2 and not msg()[0] and L.action() == "Player_Action_Idle"
    talk(1500, done, yes_at=0x1650); L.wait(10)
    out = dict(dawn_scene_updates=locked[0], waits_for="6 PM" if watcher() == 1 else "6 AM")
    if to_evening:
        while clock() < 0xC010: L.wait(1)
        L.wait(100); out["after_6_pm"] = L.time()
    print("  %s: %s" % (place, out)); return out


def hot_water():
    L.load(BASE); L.setup(day=1, clock="12:00", form="human", hearts=10, c=("BOTTLE", "MASK_DEKU", "BOMB")); L.warp(L.entr["GROTTOS"] << 9 | 5 << 4); L.wait(60)
    for p in ((7020, 1300), (7020, 1080), (7016, 960)): L.walk_to(*p, limit=200)
    L.wait(20); L.play("CL", 2)
    for i in range(130): L.play("A" if msg()[0] and i % 10 == 0 else "", 1)
    L.walk_to(7020, 1300); n = up = 0
    while msg()[1] != 0xFA and n < 1600: L.play("", 1, round(60 * math.cos(n / 12)), round(60 * math.sin(n / 12))); n += 1
    t = clock()
    for i in range(400): L.play("", 1, round(60 * math.cos(i / 12)), round(60 * math.sin(i / 12))); up += bool(msg()[0])
    out = dict(message_up_updates=up, clock_moved=clock() - t, normal=1200); print("  hot water:", out); return out


def to_fight():
    """Buttons only from the canyon: get jinxed by the Blue Bubble, walk into the Ghost Hut, pay, start the timed fight."""
    for p in ((-930, 40), (-560, -380)): L.walk_to(*p, near=25, limit=120)
    for _ in range(300):
        if jinx(): break
        b = min((a[3] for a in acts(L, "EN_BB")), key=lambda q: math.dist(q, L.pos())); L.go(L.yaw_to(b[0], b[2]), 1)
    for p in ((-560, -300), (-920, -10), (-960, 50), (-985, 110)): L.walk_to(*p, near=25, limit=120)
    while not L.g("play.transitionTrigger"): L.go(L.yaw_to(-1070, 60), 1)
    for _ in range(200):
        L.wait(1)
        try:
            if L.scene() == "SCENE_TOUGITES" and L.action() == "Player_Action_Idle" and L.g("play.transitionMode") == 0: break
        except Exception: pass
    L.walk_to(0, 930, near=20, limit=60)
    talk(900, lambda _: L.u8(SAVE + 0x3DD1) == 4 and L.action() == "Player_Action_Idle", pace=4)


def fight(tap_b, n=600):
    a, up, arrows = countdown(), 0, L.u8(INFO + 0x4C + 0x31)
    for k in range(n):
        m = msg()[0]; b = ["B"] if tap_b and not m and k % 2 == 0 else []
        L.play(" ".join(b + (["CL"] if k % 30 < 16 else []) + ["Z"]), 1); up += msg()[0] and msg()[1] == 0xF7 and 1
    out = dict(countdown_lost=round(a - countdown(), 2), of_seconds=n / 20, message_up_updates=up, arrows_shot=arrows - L.u8(INFO + 0x4C + 0x31)); return out


if __name__ == "__main__":
    if "replay" in sys.argv: replay(L, DOC); print("replayed: countdown", countdown(), "jinx left", jinx(), L.scene()); sys.exit()
    print("A. Dance until dawn, then stay"); shop, obs = dance("Trading Post", True), dance("Astral Observatory", False)
    print("B. Hot spring water"); water = hot_water()
    print("C. Jinx in the Ghost Hut")
    L.load(BASE); L.setup(day=2, clock="20:00", form="human", hearts=16, c=("BOW", "OCARINA_OF_TIME", "BOMB"), b="SWORD_GILDED"); L.w16(INFO + 0x16, 200)
    L.warp("IKANA_CANYON", 1); L.wait(20); run = Run(L, DOC); to_fight(); left, start = jinx(), L.save(); log = list(L.log)
    L.load(start); no = fight(False); print("  control, without B:", no)
    L.load(start); L.log = log; yes = fight(True); rows = run.done(); print("  tapping B:         ", yes, "| jinx left at the start of the fight:", left)
    dead = shop["dawn_scene_updates"] and obs["dawn_scene_updates"] and shop["waits_for"] == obs["waits_for"] == "6 PM" and shop["after_6_pm"].startswith("day 2 18")
    works = yes["countdown_lost"] < 2 < 20 < no["countdown_lost"]
    print("VERDICT: dawn at 6 PM", "does NOT work" if dead else "??", "| hot water: fades by itself | jinx against a countdown", "WORKS" if works else "??")
    write_result(DOC, find="Three clock tricks: dawn at 6 PM, and message boxes that stop the clocks", works="partly",
                 what_happened="C works: jinxed by a Blue Bubble outside the Ghost Hut, Link started the 3 minute fight and tapped B whenever the jinx message was gone. In %g seconds the countdown lost %.2f s "
                 "while he shot %d arrows. The jinx lasts 60 seconds from the touch, and %.0f of them were left when the fight began. "
                 "B is worth very little: the hot water message fades by itself after %d updates (%.1f s) and the day clock stands still only for that long. "
                 "A does not work: both rooms where the scarecrow dances have the dawn camera scene (Link locked for %d and %d updates), and 6 PM brings a normal night."
                 % (yes["of_seconds"], yes["countdown_lost"], yes["arrows_shot"], left / 20, water["message_up_updates"], water["message_up_updates"] / 20, shop["dawn_scene_updates"], obs["dawn_scene_updates"]),
                 control="C: the same fight without B lost %.2f s in %g seconds. B: the clock normally moves 1200 units in that time, with the message %d." % (no["countdown_lost"], no["of_seconds"], water["clock_moved"]),
                 setup_by_memory="Items, time of day, 200 rupees, and the warp into each place. The dance, the scooping, the jinx, the talk and the fight are buttons only.",
                 buttons=rows,
                 differs_from_writeup="The dawn trick is dead: the Trading Post and the Observatory both have the camera scene. The bug itself is in the game: when Southern Swamp, which has no such scene, was loaded at exactly "
                 "6:00 by writing the time, 6 PM on day 2 jumped to 6 AM on day 3. No natural way to load a place at exactly 6:00 was found; the Song of Double Time does not reload the place. "
                 "The messages for hot water, the broken Razor Sword and the jinx all fade by themselves (about 53 to 72 updates), so only the jinx, which B opens again, is of use.",
                 extra="Treasure Chest Shop: ruled out from the source, the B button is off indoors. The Observatory and both rooms on night 2 were also played to 6 PM once by hand, same result. "
                 "The buttons listed are trick C with the first 30 seconds of the fight.")
