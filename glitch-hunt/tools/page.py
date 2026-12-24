#!/usr/bin/env python3
"""Build page/leads.json and page/status.json from audit/leads.json, audit/novelty.json and tools/status_src.json."""
import json, os, glob
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def load(p, d):
    try: return json.load(open(os.path.join(ROOT, p)))
    except Exception: return d
leads = load("audit/leads.json", [])
nov = {}
for _p in sorted(glob.glob(os.path.join(ROOT, "audit/novelty/*.json"))):
    try:
        for _k, _v in json.load(open(_p)).items(): nov.setdefault(_k, {}).update(_v)
    except Exception as _e: print("bad novelty file", _p, _e)
out = []
for r in leads:
    n = nov.get(r["id"], {})
    known_guess = (r.get("known_as") or "").strip()
    out.append(dict(
        id=r["id"], score=int(r.get("score", 0) or 0), reachable=int(r.get("reachable", 0) or 0),
        file=(r.get("file") or "").replace("/home/user/zeldaret/mm/", ""), line=r.get("line"), function=r.get("function"),
        bug_class=r.get("bug_class"), title=n.get("title", ""), summary=r.get("summary"), trigger=r.get("trigger"),
        effect=r.get("effect"), why=r.get("why"),
        novelty=n.get("novelty") or ("known" if known_guess else ""), known_as=n.get("known_as") or known_guess,
        note=n.get("note", ""), confirmed=bool(n.get("confirmed"))))
out.sort(key=lambda l: (-l["confirmed"], -(l["novelty"] == "new"), -l["score"], -l["reachable"]))
json.dump(out, open(os.path.join(ROOT, "page/leads.json"), "w"), separators=(",", ":"))
src = load("tools/status_src.json", {})
chunks_done = len(glob.glob(os.path.join(ROOT, "audit/verified/c*.json")))
lenses_done = len(glob.glob(os.path.join(ROOT, "audit/verified/L-*.json")))
total_chunks = len(load("audit/chunks.json", []))
tiles = [
    dict(value=f"{min(100, round(100 * chunks_done / max(1, total_chunks)))}%", label="of 520,000 source lines read and checked"),
    dict(value=str(len(out)), label="leads that survived a sceptic"),
    dict(value=str(sum(1 for l in out if l["score"] >= 7)), label="scored 7 or higher"),
    dict(value=str(sum(1 for l in out if l["novelty"] == "new")), label="with no documented match", hot=True),
    dict(value=str(sum(1 for l in out if l["confirmed"])), label="confirmed by running the game's code"),
] + src.get("extra_tiles", [])
status = dict(sub=src.get("sub", ""), tiles=tiles, need=src.get("need", []), machine=src.get("machine", []),
              news=src.get("news", []), foot=src.get("foot", ""))
json.dump(status, open(os.path.join(ROOT, "page/status.json"), "w"), indent=1)
print("page data:", len(out), "leads;", chunks_done, "/", total_chunks, "chunks;", lenses_done, "lenses;", os.path.getsize(os.path.join(ROOT, "page/leads.json")) // 1024, "KB")
# inline the data so the page is one file
t = open(os.path.join(ROOT, "page/template.html")).read()
safe = lambda o: json.dumps(o, separators=(",", ":")).replace("</", "<\\/")
t = t.replace("/*STATUS*/{}", safe(status)).replace("/*LEADS*/[]", safe(out))
os.makedirs(os.path.join(ROOT, "page/dist"), exist_ok=True)
open(os.path.join(ROOT, "page/dist/index.html"), "w").write(t)
