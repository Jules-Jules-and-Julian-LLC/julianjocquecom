#!/usr/bin/env python3
"""Build data/actors.json: for each of the 690 actor ids, overlay RAM size, allocation type,
instance size and the flattened field layout of its struct, from the decompilation source.

Sizes and offsets come from clang laying the structs out for the N64's 32-bit MIPS ABI (same
method as ../search/layout.py, which this imports). Overlay sizes come from the decomp's address
tables. Community numbers (Project Oceanside) are only used to cross-check.
"""
import csv, json, os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
MM = os.environ.get("MM_DECOMP", "/home/user/zeldaret/mm")
sys.path.insert(0, os.path.join(HERE, "..", "..", "search"))
import layout  # noqa: E402
STUBS = os.environ.get("HEAP_STUBS", "")
if STUBS: layout.CLANG_FLAGS = layout.CLANG_FLAGS + ["-I" + STUBS]

def actor_table():
    out = []
    pat = re.compile(r"/\* (0x[0-9A-F]+) \*/ (DEFINE_ACTOR\w*)\((.*)\)")
    for line in open(f"{MM}/include/tables/actor_table.h"):
        m = pat.match(line.strip())
        if not m: continue
        a = [x.strip() for x in m.group(3).split(",")]
        i = int(m.group(1), 16)
        if m.group(2) == "DEFINE_ACTOR_UNSET":
            out.append(dict(id=i, kind="unset", name=a[0]))
        else:
            out.append(dict(id=i, kind="internal" if "INTERNAL" in m.group(2) else "overlay",
                            name=a[0], enum=a[1], alloc=a[2].replace("ALLOCTYPE_", "")))
    return out

def overlay_files():
    rows = list(csv.DictReader(open(f"{MM}/tools/disasm/n64-us/file_addresses.csv")))
    d = {}
    for i, r in enumerate(rows):
        r["file_size"] = int(r["vrom_end"], 16) - int(r["vrom_start"], 16)
        r["vram"] = int(r["vram_start"], 16) if r["vram_start"] else 0
        d[r["name"]] = r
    vr = sorted((r["vram"], r["name"]) for r in rows if r["vram"] >= 0x80800000)
    for (v, n), (v2, _) in zip(vr, vr[1:]): d[n]["vram_size"] = v2 - v
    return d

PROF = re.compile(r"ActorProfile (\w+)_Profile = \{(.*?)\};", re.S)
def profiles():
    p = {}
    for root, _, files in os.walk(f"{MM}/src"):
        for f in files:
            if not f.endswith(".c"): continue
            t = open(os.path.join(root, f), errors="replace").read()
            for m in PROF.finditer(t):
                body = re.sub(r"/\*.*?\*/", "", m.group(2), flags=re.S)
                s = re.search(r"sizeof\((\w+)\)", body)
                parts = [x.strip() for x in body.split(",")]
                h = re.search(r'#include "(z_\w+\.h)"', t)
                rel = os.path.relpath(root, f"{MM}/src")
                p[m.group(1)] = dict(struct=s.group(1), cat=parts[1], flags=parts[2], obj=parts[3],
                                     header=f"{rel}/{h.group(1)}" if h else None, src=os.path.relpath(os.path.join(root, f), MM))
    return p

def main():
    tab, ov, prof = actor_table(), overlay_files(), profiles()
    heads, structs = [], []
    for a in tab:
        if a["kind"] == "unset": continue
        q = prof.get(a["name"])
        if not q: print("no profile", a); continue
        a.update(q)
        if q["header"] and q["header"] not in heads and os.path.exists(f"{MM}/src/{q['header']}"): heads.append(q["header"])
        if q["struct"] not in structs: structs.append(q["struct"])
    # headers may clash with one another: compile in batches, splitting on failure
    recs = {}
    def run(hs):
        ss = [a["struct"] for a in tab if a.get("header") in hs]
        try:
            txt, _ = layout.run_clang_dump(MM, sorted(set(ss)), ["global.h", "z64player.h"] + hs, "")
        except RuntimeError as e:
            if len(hs) == 1: print("FAILED", hs, str(e)[-300:]); return
            k = len(hs) // 2; run(hs[:k]); run(hs[k:]); return
        for n, r in layout.parse_dump(txt).items(): recs.setdefault(n, r)
    B = 200
    for i in range(0, len(heads), B): run(heads[i:i + B])
    rest = [s for s in structs if s not in recs]
    if rest:
        txt, _ = layout.run_clang_dump(MM, rest, ["global.h", "z64player.h", "z_en_item00.h", "z_en_a_keep.h"], "")
        for n, r in layout.parse_dump(txt).items(): recs.setdefault(n, r)
    out = []
    for a in tab:
        if a["kind"] == "unset": continue
        r = recs.get(a.get("struct"))
        e = dict(id=a["id"], name=a["name"], alloc=a["alloc"], cat=a.get("cat"), struct=a.get("struct"), src=a.get("src"),
                 inst=r.size if r else None, ovl=0)
        if a["kind"] == "overlay":
            o = ov.get("ovl_" + a["name"])
            if o: e["ovl"] = o.get("vram_size", 0); e["file"] = o["file_size"]; e["vram"] = o["vram"]
            else: print("no overlay file", a["name"])
        if r: e["fields"] = [[f.offset, f.path, f.type] for f in r.fields]
        out.append(e)
    json.dump(out, open(sys.argv[1], "w"))
    print("actors", len(out), "with size", sum(1 for e in out if e["inst"]))
main()
