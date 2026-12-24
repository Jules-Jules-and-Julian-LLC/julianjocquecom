#!/usr/bin/env python3
"""Merge audit/verified/*.json into leads.json (ranked) and print a summary."""
import json, glob, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rows, bad = [], []
for p in sorted(glob.glob(os.path.join(ROOT, "audit/verified/*.json"))):
    try:
        data = json.load(open(p))
        if isinstance(data, dict):
            data = data.get("findings") or data.get("verdicts") or list(data.values())[0]
        for i, r in enumerate(data):
            r.setdefault("chunk", os.path.basename(p)[:-5]); r.setdefault("idx", i)
            rows.append(r)
    except Exception as e:
        bad.append((os.path.basename(p), str(e)[:80]))
def num(r, k, d=0):
    try: return int(r.get(k, d))
    except Exception: return d
real = [r for r in rows if r.get("real") is True]
for r in real:
    r["rank"] = num(r, "score") * 10 + num(r, "reachable") * 5 + num(r, "confidence")
    r["id"] = f"{r['chunk']}-{r['idx']}"
real.sort(key=lambda r: -r["rank"])
json.dump(real, open(os.path.join(ROOT, "audit/leads.json"), "w"), indent=1)
chunks = len(glob.glob(os.path.join(ROOT, "audit/verified/*.json")))
print(f"chunk files {chunks} | findings {len(rows)} | survived {len(real)} | score>=7 {sum(1 for r in real if num(r,'score')>=7)} "
      f"| reach>=2&score>=6 {sum(1 for r in real if num(r,'score')>=6 and num(r,'reachable')>=2)} | unnamed {sum(1 for r in real if not (r.get('known_as') or '').strip())} | bad files {bad}")
if len(sys.argv) > 1:
    for r in real[:int(sys.argv[1])]:
        print(f"[{r['id']}] s{num(r,'score')} r{num(r,'reachable')} {r.get('file','?').split('/')[-1]}:{r.get('line')} {r.get('function')} | {r.get('known_as') or '-'} | {str(r.get('summary'))[:170]}")
