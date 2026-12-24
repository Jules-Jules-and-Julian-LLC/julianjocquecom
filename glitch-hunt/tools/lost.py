#!/usr/bin/env python3
"""List work items whose agent was refused or stopped and that nothing else has finished or is still doing."""
import glob, json, os, time, collections, sys
B = "/root/.claude/projects/-home-user-julianjocquecom/aaba5e25-ea16-5f49-943e-0ee43650224c/subagents"
STOPPED = {"wf_3e0a652e-754", "wf_bc2d6af8-37a", "wf_d23260bb-289", "wf_b8b905f7-3e4", "wf_6199fdc7-f66"} | set(sys.argv[1:])
cut = 1798123000 - 100  # agents of runs whose journal was created before the switch to the current model are ignored: their items were queued again
OLD = {os.path.basename(os.path.dirname(j)) for j in glob.glob(B + "/workflows/wf_*/journal.jsonl") if os.path.getmtime(j) < time.time() - 3900}
state = collections.defaultdict(set)
for jp in glob.glob(B + "/workflows/wf_*/journal.jsonl"):
    wf = jp.split("/")[-2]; lab = {}; done = set()
    for l in open(jp):
        try: j = json.loads(l)
        except Exception: continue
        if j.get("type") == "started": lab[j["agentId"]] = j.get("label", "")
        elif j.get("type") == "result": done.add(j["agentId"])
    for a, L in lab.items():
        if wf in OLD and a not in done: state[L].add("old"); continue
        if a in done: state[L].add("done"); continue
        p = f"{os.path.dirname(jp)}/agent-{a}.jsonl"
        try:
            with open(p, "rb") as f:
                f.seek(max(0, os.path.getsize(p) - 5000)); tail = f.read().decode("utf8", "replace")
            idle = time.time() - os.path.getmtime(p)
        except OSError: tail, idle = "", 9999
        if '"isApiErrorMessage":true' in tail: state[L].add("dead")
        elif wf in STOPPED: state[L].add("stopped")
        elif idle > 1500: state[L].add("dead")
        else: state[L].add("live")
lost = collections.defaultdict(list)
for L, s in state.items():
    if "done" in s or "live" in s or s == {"old"}: continue
    k, _, i = L.partition(":"); lost[k].append(i)
for k in sorted(lost): print(k, len(lost[k]), json.dumps(sorted(lost[k])))
