#!/usr/bin/env python3
"""Print catalogue entries by index range from catalog/merged.json. Usage: known.py START COUNT"""
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = json.load(open(os.path.join(ROOT, "catalog/merged.json")))
a, n = int(sys.argv[1]), int(sys.argv[2])
print(json.dumps([{k: e[k] for k in ("kid", "name", "aliases", "do", "effect", "cause", "code_refs")} for e in d[a:a + n]], indent=1))
