#!/usr/bin/env python3
"""Write audit/blind.json: for every reader (audit:/sweep:), whether it ever opened the glitch catalogue or saw it in a result."""
import json, glob, os, re
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W = "/root/.claude/projects/-home-user-julianjocquecom/aaba5e25-ea16-5f49-943e-0ee43650224c/subagents/workflows"
out = {}
for jp in glob.glob(W + "/wf_*/journal.jsonl"):
    d = os.path.dirname(jp); lab = {}
    for l in open(jp):
        try: j = json.loads(l)
        except Exception: continue
        if j.get("type") == "started": lab[j["agentId"]] = j.get("label", "")
        L = lab.get(j.get("agentId"), "")
        if j.get("type") == "result" and L.startswith(("audit:", "sweep:")):
            cid = L[6:] if L.startswith("audit:") else "L-" + L[6:]
            saw = False; models = set(); end = None
            for t in open(f"{d}/agent-{j['agentId']}.jsonl", errors="replace"):
                try: m = json.loads(t)
                except Exception: continue
                end = m.get("timestamp") or end
                msg = m.get("message") or {}
                if msg.get("model"): models.add(msg["model"])
                for b in msg.get("content") or [] if isinstance(msg.get("content"), list) else []:
                    if not isinstance(b, dict): continue
                    s = json.dumps(b.get("input") if b.get("type") == "tool_use" else b.get("content", ""))
                    if re.search(r"known-[ab]\.(json|md)|glitch-hunt/catalog|Stale Cursor Bottle|audit/(raw|verified|leads|novelty)", s): saw = True
            out[cid] = dict(saw_catalogue=saw, models=sorted(models), finished=end)
json.dump(out, open(os.path.join(ROOT, "audit/blind.json"), "w"), indent=0, sort_keys=True)
print(len(out), "readers;", sum(v["saw_catalogue"] for v in out.values()), "saw the catalogue or another reader's output:", [k for k, v in out.items() if v["saw_catalogue"]])
