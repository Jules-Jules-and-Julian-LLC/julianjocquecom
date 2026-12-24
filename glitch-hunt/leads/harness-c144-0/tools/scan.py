#!/usr/bin/env python3
"""Runs build/c144 many times and prints one table per question. Usage: tools/scan.py [timing|dist|hookpoint|head|hand]"""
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
    return dict(zip("attach attachY kill release relY relZ relX hookMax linkMax end endY endZ hearts".split(), v))
def attach_len(**k):  # frames from firing to attaching
    r = go(kind=0, shoot=5, **k); return (int(r["attach"]) - 5, r) if r.get("attach", -1) > 0 else (None, r)
def row(label, r, base):
    if "err" in r: print(label, "ERROR", r["err"]); return
    print("%s killed %+3d frames after attach | released at y=%6.1f (%+6.1f vs no bomb) z=%6.1f | highest feet %6.1f | then %-7s y=%6.1f hearts lost %.2f"
          % (label, r["kill"] - r["attach"] if r["kill"] > 0 and r["attach"] > 0 else -99, r["relY"], r["relY"] - base["relY"], r["relZ"], r["linkMax"], r["end"], r["endY"], r["hearts"]))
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
