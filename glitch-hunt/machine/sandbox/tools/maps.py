#!/usr/bin/env python3
"""maps.py [wall_maps.json] : readable tables of the pass rates (percent of attempts) for thin walls, sharp corners and V notches"""
import json, sys, os, collections
p = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "../results/wall_maps.json")
rows = []
for l in open(p):
    l = l.strip().lstrip("[").rstrip("]").rstrip(",")
    if l.startswith("{"):
        try: rows.append(json.loads(l))
        except ValueError: pass          # file still being written
for kind, col, sub, names in (("thin wall", "thickness", "far_face_first", ("near face first in the level file", "far face first in the level file")),
                              ("sharp corner", "corner_deg", "random_heading", ("aimed into the corner", "random heading")), ("v notch", "slope_deg", "-", ("steep slope facing a wall",))):
    for q, name in enumerate(names):
        t = collections.OrderedDict(); cols = []
        for r in rows:
            if r["map"] != kind or r[sub] != q: continue
            t.setdefault((r["form"], r["action"]), {})[r[col]] = r
            if r[col] not in cols: cols.append(r[col])
        if not t: continue
        print("\n%s, %s: percent of 300 attempts that go through\n%-34s" % (kind.upper(), name, col) + "".join("%7g" % c for c in cols) + "   step when it works")
        for k, v in t.items():
            if not any(r["pass"] for r in v.values()): continue
            st = [r for r in v.values() if r["pass"]]
            print("%-34s" % ("%s, %s" % k) + "".join("%7s" % ("%.1f" % (100 * v[c]["pass"] / v[c]["attempts"]) if c in v and v[c]["attempts"] else "-") for c in cols) + "   %.1f to %.1f" % (min(r["step_min"] for r in st), max(r["step_max"] for r in st)))
        z = ["%s %s" % k for k, v in t.items() if not any(r["pass"] for r in v.values())]
        if z: print("never: " + "; ".join(z))
