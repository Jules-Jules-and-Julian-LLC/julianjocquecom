#!/usr/bin/env python3
"""Pull raw audit/sweep results out of the workflow journals into audit/raw/<id>.json. Costs no tokens."""
import json, glob, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W = "/root/.claude/projects/-home-user-julianjocquecom/aaba5e25-ea16-5f49-943e-0ee43650224c/subagents/workflows"
os.makedirs(os.path.join(ROOT, "audit/raw"), exist_ok=True)
n = new = empty = 0
verify_started = set()
for jp in glob.glob(W + "/wf_*/journal.jsonl"):
    labels = {}
    for line in open(jp):
        try: j = json.loads(line)
        except Exception: continue
        if j.get("type") == "started":
            labels[j["key"]] = j.get("label", "")
            if j.get("label", "").startswith("verify:"): verify_started.add(j["label"][7:])
        elif j.get("type") == "result":
            lab = labels.get(j.get("key"), "")
            r = j.get("result")
            if not isinstance(r, dict) or "findings" not in r: continue
            if lab.startswith("audit:"): cid = lab[6:]
            elif lab.startswith("sweep:"): cid = "L-" + lab[6:]
            elif lab.startswith("variant:"): cid = "V-" + lab[8:]
            elif lab.startswith("gate:"): cid = "G-" + lab[5:]
            elif lab.startswith("action:"): cid = "A-" + lab[7:]
            else: continue
            n += 1
            p = os.path.join(ROOT, "audit/raw", cid + ".json")
            if not r["findings"]: empty += 1
            if not os.path.exists(p):
                json.dump(r, open(p, "w"), indent=1); new += 1
print(f"raw results {n} (new files {new}, with zero findings {empty}); verify started inside workflows: {len(verify_started)}")
json.dump(sorted(verify_started), open(os.path.join(ROOT, "audit/verify_started.json"), "w"))
