#!/usr/bin/env python3
"""Print JSON list of raw ids with findings that have not been sent to a sceptic yet, and mark them sent."""
import json, glob, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sp = os.path.join(ROOT, "audit/verify_sent.json")
sent = set(json.load(open(sp))) if os.path.exists(sp) else set()
todo = []
for p in sorted(glob.glob(os.path.join(ROOT, "audit/raw/*.json"))):
    i = os.path.basename(p)[:-5]
    if i in sent: continue
    if json.load(open(p)).get("findings"): todo.append(i)
    sent.add(i)
json.dump(sorted(sent), open(sp, "w"))
print(json.dumps({"ids": todo}))
