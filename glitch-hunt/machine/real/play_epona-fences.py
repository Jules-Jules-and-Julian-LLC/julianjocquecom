#!/usr/bin/env python3
"""Epona hops a gate she always refuses, in the real game. Two places, both with her coming down a slope, one carrot, stick and A only.
   ranch  Romani Ranch, day 1, Romani's balloon practice (Link rides Epona before knowing her song, the gate to the road is shut).
          Down the grass bank on the right and slantwise across the road: she hops the shut gate and Link leaves for Milk Road.
   milk   Milk Road, night 2 after the aliens were beaten, 5:30 in the morning: the gate to the back of Gorman Track comes back late.
          From the hillside she hops it; on the level, or if the area was loaded after 5:30, or on day 1, she refuses.
Run: python3 play_epona-fences.py [ranch|milk] [make]   (both about 40 s; "make" also builds the ranch start again by talking to Romani)"""
import json, math, os, sys
from horse import Horse, turn, SEEN
from lab import SAVE
from more import RUNS

UNIT = 0x8000 / math.pi
LOW, HIGH, HALT = 16, 17, (13, 14, 15)                                  # what Epona is doing: low jump, high jump, rearing/stopping/backing


class Gate:
    def __init__(s, x, z, out):                                         # centre, and the direction (degrees) that leads out through it
        s.x, s.z, s.out = x, z, out; s.n = (math.sin(math.radians(out)), math.cos(math.radians(out)))
    def past(s, h): return (h[0] - s.x) * s.n[0] + (h[2] - s.z) * s.n[1]    # below 0 = still in front of it


RANCH, MILK = Gate(3129, 811, 73), Gate(-4846, 1761, -36)


def steer(L, x, z, b="", mag=80, gain=.45):
    """One update towards x,z. She turns with the cube of the stick angle, so small corrections need a clearly turned stick."""
    h, y = L.hpos(); e = turn(math.atan2(x - h[0], z - h[2]) * UNIT, y)
    if abs(e) > 0x3400 and mag < 80: L.play(b, 1, -mag if e > 0 else mag, 0); return
    a = math.copysign(min(0x3600, (abs(e) * gain * 32236 ** 2 / 1.1) ** (1 / 3)), e) / UNIT
    L.play(b, 1, round(-math.sin(a) * mag), round(math.cos(a) * mag))


def to(L, x, z, near=25, limit=600, mag=45):
    for i in range(limit):
        if math.dist((x, z), L.hpos()[0][0::2]) < near: return True
        steer(L, x, z, mag=mag, gain=.6)
    return False


def stand(L, deg):
    """Stop, then turn on the spot."""
    for i in range(60):
        if L.f32(L.horse() + 0x70) < .1: break
        L.play("")
    L.play("", 10)
    for i in range(50):
        e = turn(deg / 360 * 65536, L.hpos()[1])
        if abs(e) < 900: break
        L.play("", 1, -60 if e > 0 else 60, 0)


def gallop(L, gate, x, z, deg, carrot=999, limit=130):
    """Full stick along the line through x,z with this heading, one carrot (A) as soon as she moves and is `carrot` units before the gate."""
    d = (math.sin(math.radians(deg)), math.cos(math.radians(deg))); a = L.horse(); used = 0; jump = None; r = {}
    for i in range(limit):
        h = L.hpos()[0]; c = gate.past(h); act = L.u32(a + 0x144); v = L.f32(a + 0x70)
        if act in (LOW, HIGH) and not jump: jump = dict(units_before_gate=round(-c), speed=round(v, 1), feet=h[1], updates=i)
        air = act in (LOW, HIGH); r = dict(over=bool(jump and c > 12), jump=jump, at=[round(k) for k in h], past_gate=round(c))
        if L.g("play.transitionTrigger") and (c > 12 or not air) or c > 40 and not air: break      # the exit can fire while she is right above the gate
        if (act in HALT or v < 6) and i > 40 and -c < 250: break
        b = "A" if carrot and not used and v >= .4 and -c < carrot else ""; used |= bool(b)
        t = (h[0] - x) * d[0] + (h[2] - z) * d[1] + 110; steer(L, x + d[0] * t, z + d[1] * t, b)
    return r


def sweep(L, gate, tries, **k):
    s = L.save(); out = []
    assert gate.past(L.hpos()[0]) < -150 and L.u32(L.horse() + 0x144) not in (LOW, HIGH), "a sweep must start standing in front of the gate"
    for t in tries: L.load(s); out.append(gallop(L, gate, *t, **k))
    return out


count = lambda r: "%d of %d" % (sum(x["over"] for x in r), len(r))


# ------------------------------------------------------------------ the ranch
def practice(L):
    """Day 1, Link does not know Epona's Song. He walks up to Romani, says yes to everything, and the balloon practice starts."""
    L.setup(day=1, clock="10:00", form="human", flags=SEEN, songs=0x3FFC0 & ~(1 << 14)); L.warp("ROMANI_RANCH", 0); L.warp("ROMANI_RANCH", 0)
    m = [a for a in L.actors() if a[0] == "EN_MA4"][0][3]; L.place(m[0] + 60, m[1] + 2, m[2] + 60, 0, settle=20)
    for i in range(200):
        m = [a for a in L.actors() if a[0] == "EN_MA4"]
        if L.riding(): break
        if L.where()["msg"] == 0 and m: L.walk_to(m[0][3][0], m[0][3][2], near=45, limit=30)
        L.play("A"); L.wait(8)
    L.wait(200); print("  practice started by talking to Romani, Link rides:", L.riding())


def ranch(L, make=False):
    p = os.path.join(RUNS, "epona-fences.ghs")
    if make or not os.path.exists(p):
        practice(L); assert L.riding(), "the practice did not start"
        L.save_file(p)
    L.ram.load_state_file(p); L.wait(1); L.log = []
    print("  start: Link on Epona, practice running; shut gate at", [a[3] for a in L.actors() if a[0] == "BG_UMAJUMP"])
    for x, z, n in ((-1106, -1130, 40), (600, -1160, 60), (2250, 440, 60), (2520, 560, 60), (2600, 750, 60)): to(L, x, z, near=n, mag=80)
    s, way = L.save(), list(L.log)
    to(L, 2560, 640); to(L, 2640, 690, 20); stand(L, 73)
    level = sweep(L, RANCH, [(2900, z, 73 + t) for t in (-5, 0, 5) for z in (700, 730, 760, 790)], carrot=460)
    L.load(s); L.log = list(way); to(L, 2560, 900, 50, mag=80); to(L, 2640, 965, 20); stand(L, 102)
    line = [(2900, z, d) for d in (100, 102, 104, 106) for z in (841, 846, 851, 856, 861, 866)]; s, way = L.save(), list(L.log)
    bank = sweep(L, RANCH, line); L.load(s); none = sweep(L, RANCH, line, carrot=0); won = next(t for t, r in zip(line, bank) if r["over"])
    L.load(s); L.log = list(way); r = gallop(L, RANCH, *won); clock = lambda: L.u32(SAVE + 0x3DE0 + 8 * 4 + 4) / 100
    L.wait(200); t0 = clock(); L.export("epona-fences"); L.wait(40)
    out = dict(down_the_bank=count(bank), control_level_straight=count(level), control_no_carrot=count(none), best=r, line=won, now=L.scene(), riding=L.riding(),
               pos=L.pos(), practice_clock_still_runs=[round(t0, 1), round(clock(), 1)])
    print("  down the bank with a carrot: over the gate", out["down_the_bank"], "| level and straight on, with a carrot:", out["control_level_straight"],
          "| down the bank, no carrot:", out["control_no_carrot"])
    print("  best run:", json.dumps(r)); print("  then:", out["now"], out["pos"], "| still riding:", out["riding"], "| practice clock:", out["practice_clock_still_runs"], flush=True)
    return out


# ------------------------------------------------------------------ Milk Road
HILL = [(x, 1520, d) for d in (8, 12, 16, 20) for x in (-4960, -4950, -4940, -4930, -4920, -4910)]


def uphill(L, day, clock, late=None):
    L.enter("MILK_ROAD", 1, {"22_01": 1} if day == 2 else None, day=day, clock=clock)      # 22_01 = the aliens were beaten
    if late: L.clock(day, late); L.w32(SAVE + 0x14, -2 & 0xFFFFFFFF); L.warp("MILK_ROAD", 1)      # slowed clock, as after the Inverted Song of Time
    L.place(-5600, 75, 1450, 0, settle=10); L.call(); L.mount()
    for p in ((-4950, 1300), (-5020, 1200), (-5030, 1160)): to(L, *p)
    stand(L, 15)


def more_carrots(L):
    s = L.save()
    for c in (999, 510, 430, 350): L.load(s); yield c


def milk(L):
    uphill(L, 2, "04:55")
    while L.time() < "day 2 05:28": L.wait(5)
    L.mark("epona-fences-milk")
    while L.time() < "day 2 05:31": L.wait(5)
    s, way = L.save(), list(L.log); hill = sweep(L, MILK, HILL); won = next(t for t, r in zip(HILL[14:], hill[14:]) if r["over"])
    L.load(s); L.log = list(way); r = gallop(L, MILK, *won); L.wait(15); there = L.hpos()[0]
    while L.scene() == "SCENE_ROMANYMAE" and L.horse() and not L.g("play.transitionTrigger") and len(L.log) < 900: steer(L, -5050, 2000)
    L.export("epona-fences-milk"); L.wait(150); end = L.scene(), L.pos()
    L.load(s); to(L, -4800, 1400); to(L, -4640, 1300); to(L, -4500, 1190); stand(L, -36)
    level = sum((sweep(L, MILK, [(-4846 + x, 1761, -36) for x in (-40, 0, 40)], carrot=c, limit=170) for c in more_carrots(L)), [])
    uphill(L, 2, "05:20", late="05:31"); loaded = sweep(L, MILK, HILL); uphill(L, 1, "10:00"); day1 = sweep(L, MILK, HILL)
    out = dict(from_the_hill=count(hill), control_level_straight=count(level), control_area_loaded_after_530=count(loaded), control_day_1=count(day1), best=r, line=won,
               lands=there, then_leads_to=end)
    print("  in the area before 5:30, down the hill: over the gate", out["from_the_hill"], "| same gate, level and straight on:", out["control_level_straight"])
    print("  same hill, area loaded after 5:30:", out["control_area_loaded_after_530"], "| same hill, day 1:", out["control_day_1"])
    print("  best run:", json.dumps(r)); print("  then:", end, flush=True); return out


if __name__ == "__main__":
    a = sys.argv[1:]; what = [w for w in a if w != "make"] or ["ranch", "milk"]; L = Horse(); boot = L.save()
    if "ranch" in what: print("Romani Ranch, the shut gate during the balloon practice"); ranch(L, "make" in a)
    if "milk" in what: print("Milk Road, the gate that comes back at 5:30 on night 2"); L.load(boot); milk(L)
