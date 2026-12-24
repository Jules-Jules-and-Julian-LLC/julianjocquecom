#!/usr/bin/env python3
"""Search every raw finding. Usage: find.py [--blind] REGEX [REGEX...]   (all must match; case-insensitive)
--blind: only findings by file-by-file or by-mechanism readers that never opened the glitch catalogue.
Prints id, place, known_as, first 260 characters. Use show_raw: find.py --id c049-0"""
import json, glob, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
a = sys.argv[1:]
if a and a[0] == "--id":
    for i in a[1:]:
        c, _, n = i.rpartition("-")
        print(json.dumps(json.load(open(os.path.join(ROOT, "audit/raw", c + ".json")))["findings"][int(n)], indent=1))
    sys.exit()
blind = "--blind" in a; a = [x for x in a if x != "--blind"]
saw = json.load(open(os.path.join(ROOT, "audit/blind.json"))) if blind else {}
seen = 0
for p in sorted(glob.glob(os.path.join(ROOT, "audit/raw/*.json"))):
    c = os.path.basename(p)[:-5]
    if blind and (c[:2] in ("V-", "G-", "A-") or saw.get(c, {"saw_catalogue": True})["saw_catalogue"]): continue
    for i, f in enumerate(json.load(open(p)).get("findings", [])):
        t = json.dumps(f)
        if all(re.search(r, t, re.I) for r in a):
            seen += 1
            print(f"[{c}-{i}] {f['file'].split('/')[-1]}:{f['line']} {f['function'][:60]} | known_as: {f.get('known_as') or '-'} | {f['summary'][:260]}")
print(seen, "matches")
