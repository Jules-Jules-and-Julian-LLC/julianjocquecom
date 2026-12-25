#!/usr/bin/env python3
"""Build page/dist/index.html: one self-contained page from audit/leads.json, audit/novelty/*.json, leads/*.{json,md} and tools/status_src.json."""
import glob, json, os, re, sys
import markdown
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R = lambda *p: os.path.join(ROOT, *p)
def load(p, d):
    try: return json.load(open(R(p)))
    except Exception: return d
src = load("tools/status_src.json", {})
if not src: sys.exit("tools/status_src.json is missing or not valid JSON")
nov = {}
for p in sorted(glob.glob(R("audit/novelty/*.json")), key=lambda p: (os.path.basename(p).startswith("dd-"), p)):
    try:
        for k, v in json.load(open(p)).items(): nov.setdefault(k, {}).update({a: b for a, b in v.items() if b not in ("", None)})
    except Exception as e: print("bad novelty file", p, e)
for v in nov.values():
    if v.get("wiki"): v["note"] = (v.get("note", "") + " " + v["wiki"]).strip()
docs, drafts = {}, set()
for p in sorted(glob.glob(R("leads/*.md"))):
    n = os.path.basename(p)[:-3]
    t = open(p).read()
    for x, y in (("/home/user/julianjocquecom/glitch-hunt/", ""), ("/home/user/julianjocquecom/glitch-hunt", "glitch-hunt"), ("/home/user/zeldaret/mm/", ""), ("/home/user/zeldaret/mm", "zeldaret/mm")): t = t.replace(x, y)
    if re.search(r"early draft|being refined|working draft|first draft|in progress|being filled in|being rewritten", t[:700], re.I): drafts.add(n); continue
    h = markdown.markdown(re.sub(r"<(?=/?(script|iframe|style|img|link|object|embed)\b)", "&lt;", t, flags=re.I), extensions=["tables", "fenced_code", "sane_lists"])
    m = re.search(r"^#\s+(.+)$", t, re.M)
    docs[n] = dict(title=(m.group(1).strip() if m else n), html=h)
strip = lambda s: (s or "").replace("/home/user/zeldaret/mm/", "").replace("/home/user/julianjocquecom/glitch-hunt/", "")
out = []
for r in load("audit/leads.json", []):
    n = nov.get(r["id"], {})
    if n.get("novelty") == "refuted": continue
    kg = (r.get("known_as") or "").strip()
    out.append(dict(id=r["id"], score=int(r.get("score", 0) or 0), file=strip(r.get("file")), line=r.get("line"),
        title=n.get("title", ""), summary=strip(r.get("summary")), trigger=strip(r.get("trigger")), effect=strip(r.get("effect")), why=strip(r.get("why")),
        novelty=n.get("novelty") or ("known" if kg else ""), known_as=n.get("known_as") or kg, note=n.get("note", ""), confirmed=n.get("confirmed") is True,
        doc=r["id"] if r["id"] in docs else ""))
byid = {l["id"]: l for l in out}
flat = lambda v: " ".join(f"{i + 1}. {x}" for i, x in enumerate(v)) if isinstance(v, list) else ("; ".join(f"{a}: {b}" for a, b in v.items()) if isinstance(v, dict) else str(v or ""))
for p in sorted(glob.glob(R("leads/*.json"))):
    n = os.path.basename(p)[:-5]
    if n.endswith(".plan") or n in drafts: continue
    try: d = json.load(open(p))
    except Exception as e: print("bad lead file", p, e); continue
    if not isinstance(d, list): d = d.get("leads") or d.get("variants") or []
    for i, v in enumerate(d):
        if not isinstance(v, dict) or not v.get("name") or v.get("value") in (0, "0"): continue  # value 0: tried and refuted
        ref = v.get("code_refs") or [""]
        ref = ref if isinstance(ref, list) else [ref]
        f = strip(str(ref[0])); m = re.match(r"(.+?):(\d+)", f)
        docu = str(v.get("documented", "")).lower()
        ran = str(v.get("ran_natively", "")).lower()
        lid = str(v.get("id") or v.get("lead") or ""); nn = nov.get(lid) or nov.get(f"{n}-{i}", {})
        if nn.get("novelty") == "refuted": continue
        if lid in byid:  # a reader's find that a specialist wrote up: one row, not two
            byid[lid]["doc"] = n if n in docs else byid[lid]["doc"]; byid[lid]["confirmed"] = byid[lid]["confirmed"] or ran.startswith("true")
            continue
        out.append(dict(id=lid or f"{n}-{i}", score=int(float(v.get("value") or 0)), file=(m.group(1) if m else f), line=(m.group(2) if m else ""), title=nn.get("title") or v["name"],
            summary=strip(flat(v.get("mechanism"))), trigger=strip(flat(v.get("steps"))), effect="To confirm: " + strip(flat(v.get("confirm"))),
            why=f"Confidence {v.get('confidence', '?')} of 5.", novelty=nn.get("novelty") or ("known" if docu.startswith("yes") else ("variant" if docu.startswith("variant") else ("new" if docu.startswith("no") else ""))),
            known_as=nn.get("known_as") or str(v.get("known_as") or ""), note=" ".join(x for x in (strip(flat(v.get("ran_natively"))) if ran and not ran.startswith("false") else "", nn.get("note", "")) if x), confirmed=ran.startswith("true"), doc=n if n in docs else ""))
order = {"new": 0, "variant": 0, "": 1, "known": 2}
out.sort(key=lambda l: (-l["score"], order.get(l["novelty"], 1), -l["confirmed"]))
total = len([c for c in load("audit/chunks.json", []) if not c.get("skip")])  # c043 is compiled only into the Japanese game
raw = {os.path.basename(p)[:-5] for p in glob.glob(R("audit/raw/c*.json"))}
allraw = sum(len(json.load(open(p))["findings"]) for p in glob.glob(R("audit/raw/*.json")))
isnew = [l for l in out if l["novelty"] in ("new", "variant")]
auto = dict(read=f"{min(100, round(100 * len(raw) / max(1, total)))}%", raw=str(allraw), survived=str(len(out)), new=str(len(isnew)),
            ran=str(sum(1 for l in out if l["confirmed"])), known=str(sum(1 for l in out if l["novelty"] == "known")))
fill = lambda o: json.loads(re.sub(r"\{\{(\w+)\}\}", lambda m: auto.get(m.group(1), m.group(0)), json.dumps(o)))
status = fill(src)
for f in status.get("finds", []):
    if f.get("svg_file"): f["svg"] = open(R("page/art", f.pop("svg_file"))).read()
for k in ("blind", "epona"):
    if status.get(k) and status[k].get("html_file"): status[k]["html"] = open(R("page/art", status[k].pop("html_file"))).read()
safe = lambda o: json.dumps(o, separators=(",", ":")).replace("</", "<\\/")
t = open(R("page/template.html")).read()
for tag, val in (("/*STATUS*/{}", status), ("/*LEADS*/[]", out), ("/*DOCS*/{}", docs)):
    assert t.count(tag) == 1, tag
    t = t.replace(tag, safe(val))
# Two editions of the same page: the live artifact, and the one on the website (speedrunning/MM/, in the site's look).
SITE = os.path.join(ROOT, "..", "speedrunning", "MM")
# base: the host serves /speedrunning/MM without a slash too, and relative links would then point one folder up
HEAD = """<base href="/speedrunning/MM/">
<meta name="description" content="Glitches in Majora's Mask found by generative artificial intelligence and played in the real game: clips, steps and what is known about each.">
<meta property="og:title" content="Majora's Mask glitches found by generative AI, played in the real game">
<meta property="og:description" content="Clips, exact steps and what was already known. Made with generative artificial intelligence.">
<meta property="og:image" content="https://julianjocque.com/speedrunning/MM/clips/epona-fences.jpg">
<link rel="icon" type="image/x-icon" href="../../assets/favicon.ico">
<script src="../../theme.js"></script>
<script>document.documentElement.dataset.theme = document.documentElement.classList.contains('light') ? 'light' : 'dark';</script>"""
css = open(os.path.join(ROOT, "..", "style.css")).read()
foot_css = "".join(m.group(0) for m in re.finditer(r"@import[^;]+;", css)) + "\n".join(m.group(0).strip() for m in re.finditer(r"[^{}]*\b(?:other-creations|writeshite|ptatotp)[^{}]*\{[^{}]*\}", re.sub(r"/\*.*?\*/", "", css, flags=re.S)))
HEAD += "\n<style>" + foot_css + "</style>"
def edition(path, parts):
    h = t
    for k, v in parts.items(): h = h.replace("<!--%s-->" % k, v)
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path, "w").write(h)
edition(R("page/dist/index.html"), dict(HEAD=open(R("page/art/search_meta.txt")).read().strip(), TOP="", BOTTOM=""))
edition(os.path.join(SITE, "index.html"), dict(HEAD=HEAD, TOP='<p class="home"><a href="../../index.html" aria-label="Home">🏠</a> <a href="../">Speedrunning</a></p>', BOTTOM='<script src="../../footer.js"></script>'))
print("drafts left out:", sorted(drafts)); print("page:", auto, "| docs", len(docs), "|", os.path.getsize(R("page/dist/index.html")) // 1024, "KB")
