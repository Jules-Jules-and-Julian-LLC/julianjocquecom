#!/usr/bin/env python3
"""Print lead ids judged new/variant with score>=MIN not yet sent to a deep dive; mark them sent. Also print their titles."""
import json, os, sys, glob
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
mn = int(sys.argv[1]) if len(sys.argv) > 1 else 5
sp = os.path.join(ROOT, "audit/dive_sent.json")
sent = set(json.load(open(sp))) if os.path.exists(sp) else set()
nov = {}
for p in sorted(glob.glob(os.path.join(ROOT, "audit/novelty/*.json"))):
    try:
        for k, v in json.load(open(p)).items(): nov.setdefault(k, {}).update(v)
    except Exception as e: print("bad", p, e, file=sys.stderr)
L = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "audit/leads.json")))}
ids = []
for k, v in nov.items():
    if k in L and v.get("novelty") in ("new", "variant") and int(L[k].get("score", 0) or 0) >= mn and k not in sent:
        ids.append(k); print(f"  {k} s{L[k]['score']} {v['novelty']}: {v.get('title')}", file=sys.stderr)
json.dump(sorted(sent | set(ids)), open(sp, "w"))
print("DIVE", json.dumps({"ids": ids}))
