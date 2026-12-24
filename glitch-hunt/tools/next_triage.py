#!/usr/bin/env python3
"""Print batches of lead ids (score>=MIN) not yet sent to triage; mark them sent. Usage: next_triage.py [min_score] [batch]"""
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
mn = int(sys.argv[1]) if len(sys.argv) > 1 else 4
bs = int(sys.argv[2]) if len(sys.argv) > 2 else 8
sp = os.path.join(ROOT, "audit/triage_sent.json")
sent = set(json.load(open(sp))) if os.path.exists(sp) else set()
ids = [r["id"] for r in json.load(open(os.path.join(ROOT, "audit/leads.json"))) if int(r.get("score", 0) or 0) >= mn and r["id"] not in sent]
json.dump(sorted(sent | set(ids)), open(sp, "w"))
print(json.dumps({"batches": [ids[i:i + bs] for i in range(0, len(ids), bs)]}))
