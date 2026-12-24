#!/usr/bin/env python3
"""show.py FILE room through action-substring [n] [form] : replay sample hits with their frame trace"""
import json, sys, subprocess, os
f, room, thr, act = sys.argv[1:5]; n = int(sys.argv[5]) if len(sys.argv) > 5 else 1; form = sys.argv[6] if len(sys.argv) > 6 else ""
b = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../build/search")
for l in open(f):
    d = json.loads(l)
    if "summary" in d or room not in d["room"] or d["through"] != thr or act not in d["action"] or (form and form not in d["form"]): continue
    print({k: d[k] for k in d if k != "case"}); print("case:", d["case"])
    print(subprocess.run([b, "replay", d["case"]], capture_output=True, text=True).stdout[:2600])
    n -= 1
    if n <= 0: break
