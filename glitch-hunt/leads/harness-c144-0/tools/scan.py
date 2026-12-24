#!/usr/bin/env python3
"""Runs build/c144 many times and prints one table per question.
Usage: tools/scan.py [timing|dist|hookpoint|head|hand|ledge|ceiling|chu]"""
import os, re, subprocess, sys
EXE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "c144")
ENV = dict(os.environ, ASAN_OPTIONS="halt_on_error=1:detect_leaks=0")
PAT = re.compile(r"attach f(-?\d+) at y=([-\d.]+), killed f(-?\d+), released f(-?\d+) at y=([-\d.]+) z=([-\d.]+) x=([-\d.]+) \| "
                 r"highest hook point ([-\d.]+) \| highest Link ([-\d.]+) \| ends (\w+) at y=([-\d.]+) z=([-\d.]+) \| hearts lost ([-\d.]+)")
def go(**k):
    r = subprocess.run([EXE] + ["%s=%s" % i for i in k.items()], capture_output=True, text=True, env=ENV, timeout=60)
    m = PAT.search(r.stdout)
    if not m: return dict(err=(r.stderr or r.stdout)[:300])
    v = [float(x) if re.match(r"^-?[\d.]+$", x) else x for x in m.groups()]
    d = dict(zip("attach attachY kill release relY relZ relX hookMax linkMax end endY endZ hearts".split(), v))
    d["crushed"] = "CRUSHED" in r.stdout
    return d
def attach_len(**k):  # frames from firing to attaching
    r = go(kind=0, shoot=5, **k); return (int(r["attach"]) - 5, r) if r.get("attach", -1) > 0 else (None, r)
def row(label, r, base):
    if "err" in r: print(label, "ERROR", r["err"]); return
    print("%s killed %+3d frames after attach | released at y=%6.1f (%+6.1f vs no bomb) z=%6.1f | highest feet %6.1f | then %-7s y=%6.1f hearts lost %.2f"
          % (label, r["kill"] - r["attach"] if r["kill"] > 0 and r["attach"] > 0 else -99, r["relY"], r["relY"] - base["relY"], r["relZ"], r["linkMax"], r["end"], r["endY"], r["hearts"]))
def span(v):  # [20,30,40,60] -> "20-40, 60"
    out = []
    for x in v:
        if out and x - out[-1][1] == 10: out[-1][1] = x
        else: out.append([x, x])
    return ", ".join("%d-%d" % tuple(o) if o[0] != o[1] else str(o[0]) for o in out) or "never"
KILL = 72  # a real bomb released at frame 0 beside the Beamos kills it on this frame (70-frame fuse + hit check)
if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "timing"
    if what == "timing":
        n, base = attach_len(dist=700)
        print("Link 700 units away, hook on the head. No bomb: released at y=%.1f" % base["relY"])
        for d in range(-1, 28): row("", go(kind=1, dist=700, shoot=KILL - d - n), base)
    if what == "dist":
        for dist in (200, 300, 400, 500, 600, 700, 740):
            n, base = attach_len(dist=dist)
            if n is None: print(dist, "hook does not reach"); continue
            best = max((go(kind=1, dist=dist, shoot=KILL - d - n) for d in range(0, 26)), key=lambda r: r.get("relY", -1))
            row("dist %3d pull %2.0f frames, best:" % (dist, base["release"] - base["attach"]), best, base)
    if what == "hookpoint":
        for aim in (5, 15, 25, 32, 40, 50, 60, 65, 70, 80, 88):
            n, base = attach_len(dist=700, aim=aim)
            if n is None: print("aim", aim, "misses"); continue
            r = go(kind=1, dist=700, aim=aim, shoot=KILL - 3 - n)
            row("aimed at height %2d (hook sticks at y=%5.1f):" % (aim, base["attachY"]), r, base)
    if what == "head":
        for h in (50, 60, 70, 80, 90):
            n, base = attach_len(dist=700, headH=h)
            row("assumed head height %2d:" % h, go(kind=1, dist=700, headH=h, shoot=KILL - 3 - n), base)
    if what == "hand":
        for up, fwd in ((20, 10), (30, 15), (40, 0), (40, 30), (50, 20)):
            n, base = attach_len(dist=700, handUp=up, handFwd=fwd)
            row("assumed hand %d up %d forward:" % (up, fwd), go(kind=1, dist=700, handUp=up, handFwd=fwd, shoot=KILL - 3 - n), base)

    if what == "ledge":
        # a wall right behind the Beamos with a floor on top; how high can that floor be and Link still end up on it?
        # stick pushed towards the ledge from the moment the pull starts
        n, base = attach_len(dist=700)
        for z in (-25, -40, -60, -90):
            for label, kw in (("normal pull    ", dict(kind=0, shoot=5)), ("Beamos blown up", dict(kind=1, shoot=KILL - 10 - n))):
                lands, hangs = [], []
                for h in range(20, 330, 10):
                    r = go(dist=700, ledge=h, ledgeZ=z, stick=1, frames=260, **kw)
                    if r.get("endY", 0) >= h - 1 and r.get("end") == "ground": lands.append(h)
                    elif r.get("end") == "HANGING": hangs.append(h)
                print("wall %2d units behind the Beamos, %s: lands on top %s, grabs the edge %s" % (-z, label, span(lands), span(hangs)))
    if what == "ceiling":
        # a ceiling over the Beamos with another floor `above` units over it: does Link end up upstairs?
        n, base = attach_len(dist=700)
        for above in (10, 20, 30, 40, 50, 60):
            for label, kw in (("normal pull    ", dict(kind=0, shoot=5)), ("Beamos blown up", dict(kind=1, shoot=KILL - 10 - n))):
                ok, crushed = [], []
                for c in range(80, 330, 10):
                    r = go(dist=700, ceil=c, above=above, frames=260, **kw)
                    if r.get("endY", 0) >= c: (crushed if r["crushed"] else ok).append(c)
                print("upper floor %2d units above the ceiling, %s: ends upstairs for ceiling heights %s; upstairs but marked crushed for %s"
                      % (above, label, span(ok), span(crushed)))
    if what == "chu":
        # a real Bombchu set off from Link's own spot at frame 0; when must the hook be fired?
        for dist in (300, 400, 500, 600, 700, 740):
            n, base = attach_len(dist=dist)
            good = []; heights = []
            for shoot in range(0, 80):
                r = go(kind=2, dist=dist, shoot=shoot)
                if r.get("attach", -1) > 0 and r.get("kill", -1) > 0 and r["relY"] > base["relY"] + 60:
                    good.append(shoot); heights.append(r["relY"])
            if good: print("Bombchu from %d units: fire the hook %d to %d frames after it starts rolling (20 frames = 1 second); let go at y=%.0f to %.0f, normal %.0f" % (
                dist, good[0], good[-1], min(heights), max(heights), base["relY"]))
            else: print("Bombchu from %d units: never works" % dist, go(kind=2, dist=dist, shoot=20))
    if what == "pad":
        # everything through controller 1, read by the game's own Player_Update; Z held (stance only, see harness.c)
        P = re.compile(r"in hand f(-?\d+), rolling f(-?\d+) \| hookshot out f(-?\d+), fired f(-?\d+), stuck f(-?\d+) \| Beamos killed f(-?\d+) \| pull ends f(-?\d+) at y=([-\d.]+) \| highest Link ([-\d.]+) \|.*fired from (\d+)")
        def pad(**k):
            r = subprocess.run([EXE, "pad=1", "frames=300"] + ["%s=%s" % i for i in k.items()], capture_output=True, text=True, env=ENV, timeout=60)
            m = P.search(r.stdout)
            return dict(zip("hand roll out fire stick kill end endY peak dist".split(), [float(x) for x in m.groups()])) if m else dict(err=r.stderr[:200])
        A = 90
        c1 = next((d for d in range(1, 40) if pad(dist=600, fB=70, fA=A, fC=A + d, fC2=290)["out"] == A + d + 4), None)
        c2 = next((d for d in range(1, 40) if pad(dist=600, fB=70, fA=A, fC=A + c1, fC2=A + c1 + d)["fire"] > 0), None)
        r = pad(dist=600, fB=70, fA=A, fC=A + c1, fC2=A + c1 + c2)
        print("Bombchu rolls %d frames after A; first Hookshot press works from %d frames after A; second press works from %d frames after the first; hook leaves %d frames after the second press"
              % (r["roll"] - A, c1, c2, r["fire"] - (A + c1 + c2)))
        for dist in (300, 350, 400, 450, 500, 525, 600, 700, 740):
            good = []
            for wait in range(0, 50):  # extra frames waited before the second Hookshot press (the one that fires)
                q = pad(dist=dist, fB=70, fA=A, fC=A + c1, fC2=A + c1 + c2 + wait)
                if q.get("stick", -1) > 0 and q["kill"] >= q["stick"] and q["endY"] > 100: good.append((c1 + c2 + wait, q["endY"], q["peak"]))
            if good: print("%3d units: firing press %2d to %2d frames after A (window %2d frames); let go at y=%.0f to %.0f"
                           % (dist, good[0][0], good[-1][0], good[-1][0] - good[0][0] + 1, min(g[1] for g in good), max(g[1] for g in good)))
            else: print("%3d units: does not work, the Bombchu gets there before the hook can" % dist)
