#!/usr/bin/env python3
"""python3 show.py id1 id2 ... -> print those leads from audit/leads.json as JSON."""
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
L = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "audit/leads.json")))}
print(json.dumps([L[i] for i in sys.argv[1:] if i in L], indent=1))
