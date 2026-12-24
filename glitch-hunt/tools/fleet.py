#!/usr/bin/env python3
"""Count live agents and how many were running when requests were refused. Reads only this session's transcripts."""
import glob, json, os, time, collections, datetime, sys
B = "/root/.claude/projects/-home-user-julianjocquecom/aaba5e25-ea16-5f49-943e-0ee43650224c/subagents"
now = time.time(); rows = []
ts = lambda s: datetime.datetime.fromisoformat(s.replace("Z", "+00:00")).timestamp()
done = set()
for jp in glob.glob(B + "/workflows/wf_*/journal.jsonl"):
    for l in open(jp):
        try: j = json.loads(l)
        except Exception: continue
        if j.get("type") == "result": done.add(j.get("agentId"))
for p in glob.glob(B + "/**/agent-*.jsonl", recursive=True):
    if now - os.path.getmtime(p) > 5400: continue
    first = last = None; dead = False; kind = ""; stop = ""
    with open(p, errors="replace") as f:
        for l in f:
            try: j = json.loads(l)
            except Exception: continue
            t = j.get("timestamp")
            if t: first = first or t; last = t
            if j.get("type") in ("assistant", "user"):
                dead = bool(j.get("isApiErrorMessage"))
                if dead: kind = ((j.get("apiErrorParams") or {}).get("rate_limit_info") or {}).get("rateLimitType", "?")
                stop = (j.get("message") or {}).get("stop_reason") or ""
    if not first: continue
    aid = os.path.basename(p)[6:-6]; wf = p.split("/workflows/")[1][3:7] if "/workflows/" in p else "solo"
    fin = aid in done or (wf == "solo" and stop == "end_turn" and not dead)
    rows.append((ts(first), ts(last), dead, kind, wf, aid, fin))
STOP = {"3e0a", "bc2d", "d232", "b8b9", "6199"} | set(sys.argv[1:])
live = [r for r in rows if not r[2] and not r[6] and r[4] not in STOP]
print("live now", len(live), dict(collections.Counter(r[4] for r in live)))
d = sorted((r[1], r[3]) for r in rows if r[2] and r[3] == "concurrents")
print("refused for too many at once:", len(d))
print("refusals in the last 3 minutes:", sum(1 for t, k in d if t > now - 180))
for t, k in (d[:0] + d[-3:]):
    c = sum(1 for r in rows if r[0] <= t and (r[1] >= t or (not r[2] and not r[6])))
    print("  ", datetime.datetime.fromtimestamp(t, datetime.UTC).strftime("%H:%M:%S"), "running then:", c)
