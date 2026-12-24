#!/usr/bin/env python3
"""show.py FILE room through action-substring [n] [form] : replay hits, print only the frames around the crossing"""
import json, sys, subprocess, os
f, room, thr, act = sys.argv[1:5]; n = int(sys.argv[5]) if len(sys.argv) > 5 else 1; form = sys.argv[6] if len(sys.argv) > 6 else ""
b = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../build/search")
for l in open(f):
    d = json.loads(l)
    if "cause" not in d or room not in d["room"] or d["through"] != thr or act not in d["action"] or (form and form not in d["form"]): continue
    v = d["case"].split(); g = v[4:12]; a = v[12:16]
    print("%s | %s | %s | %s | frame %d stay %d speed %.1f step %.1f dy %.1f flags %s ny %.2f" % (d["form"], d["action"], d["room"], d["cause"], d["frame"], d["stay"], d["speed"], d["step"], d["dy"], d["flags"], d["poly_ny"]))
    print("  geometry", g, "action", a, "start u v dy yaw", v[16:20])
    out = subprocess.run([b, "replay", d["case"]], capture_output=True, text=True).stdout.splitlines()
    fr = [x for x in out if x.startswith("  f")]
    for x in fr[max(0, d["frame"] - 2):d["frame"] + 2]: print("   ", x.strip())
    n -= 1
    if n <= 0: break
