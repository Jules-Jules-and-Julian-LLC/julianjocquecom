#!/usr/bin/env python3
"""List every place in the source that writes through an actor pointer kept in a struct field (Link's heldActor and
every other holder), directly or through a local alias. actors_full.json -> results/stale_writes.json.
This is a static text scan: it finds the writes, their offsets and widths, whether the same function reads the target's
`update` pointer (the game's usual "still alive?" test) and whether the holder type can outlive a room change.
It does not prove that a given pointer can go stale."""
import json, os, re, sys
MM = os.environ.get("MM_DECOMP", "/home/user/zeldaret/mm")
A = json.load(open(sys.argv[1]))
structs = {a["struct"] for a in A} | {"Actor", "DynaPolyActor", "Player"}
da = next(a for a in A if a["name"] == "Door_Ana")
base = {f[1][6:]: (f[0], f[2]) for f in da["fields"] if f[0] < 0x144 and f[1].startswith("actor.")}
WIDTH = {"s16": 2, "u16": 2, "s8": 1, "u8": 1, "Vec3f": 12, "Vec3s": 6}
STRIP = re.compile(r"^(?:dyna\.actor\.|dyna\.|actor\.|picto\.actor\.|slidingDoor\.dyna\.actor\.)")
FUNC = re.compile(r"^(?:static )?\w[\w \*]*?\b(\w+)\([^;{}]*\) \{\n(.*?)^\}", re.S | re.M)
SETTER = r"(?:Math_Vec3f_Copy|Math_Vec3s_Copy|Actor_Kill|Actor_SetScale|Actor_ChangeAnimation|Math_\w*Step\w*|Math_Smooth\w*|Math_Approach\w*|Matrix_MtxFToYXZRot)"
extra = {"Player": ["src/overlays/actors/ovl_player_actor/z_player.c", "src/code/z_player_lib.c"]}
out = []
for a in A:
    if not a.get("fields"): continue
    ptrs = {}
    for off, path, ty in a["fields"]:
        m = re.match(r"(?:struct )?(\w+) \*(?:\[(\d+)\])?$", ty)
        if m and m.group(1) in structs and not path.startswith(("actor.prev", "actor.next")) and "collider" not in path.lower() and ".base." not in path:
            ptrs[path] = (off, ty)
    for rel in extra.get(a["name"], [a["src"]] if a.get("src") else []):
        txt = open(f"{MM}/{rel}", errors="replace").read()
        room = bool(re.search(r"(this->|thisx->)(\w+\.)*room = -1", txt))
        for f in FUNC.finditer(txt):
            name, body, start = f.group(1), f.group(2), f.start(2)
            me = "(?:this|player|thisx)"
            alias = {}
            for m in re.finditer(r"\b(\w+) = (?:\([\w \*]+\))?" + me + r"->([\w.]+)(?:\[[^\]]*\])?;", body):
                if m.group(2) in ptrs: alias[m.group(1)] = m.group(2)
            for m in re.finditer(r"\(\((\w+) = (?:\([\w \*]+\))?" + me + r"->([\w.]+)\)", body):
                if m.group(2) in ptrs: alias[m.group(1)] = m.group(2)
            def add(pos, p, field, op, val):
                fld = STRIP.sub("", field); o = base.get(fld)
                q = p.split(".")[-1]
                names = [re.escape(p)] + [re.escape(k) for k, v in alias.items() if v == p]
                alive = any(re.search(n + r"(?:\[[^\]]*\])?->(?:\w+\.)*update\b", body) for n in names)
                out.append(dict(holder=a["name"], holder_id=a["id"], pointer=p, pointer_offset=ptrs[p][0], pointer_type=ptrs[p][1], file=rel,
                                line=txt.count("\n", 0, start + pos) + 1, func=name, writes=fld, offset=o[0] if o else None,
                                width=WIDTH.get(o[1], 4) if o else None, op=op, value=re.sub(r"\s+", " ", val).strip()[:80],
                                checks_update=alive, holder_can_leave_room=room or a["name"] == "Player"))
            expr = [(r"\b" + me + r"->(" + "|".join(sorted(map(re.escape, ptrs), key=len, reverse=True)) + r")(?:\[[^\]]*\])?", None)] if ptrs else []
            expr += [(r"(?<![\w>.])" + re.escape(k) + r"", v) for k, v in alias.items()]
            for e, p in expr:
                for m in re.finditer(e + r"->([\w.]+(?:\[\w+\])?)\s*((?:[+\-*/|&^]|<<|>>)?=)(?!=)\s*([^;]*);", body):
                    g = m.groups(); q = p or g[0]; fld, op, val = g[-3:]
                    add(m.start(), q, fld, op, val)
                for m in re.finditer(SETTER + r"\(\s*(?:\([\w \*]+\))?&?" + e + r"(?:->([\w.]+))?\s*[,)]", body):
                    g = m.groups(); q = p or g[0]; fld = g[-1] if (p and len(g) == 1) or (not p and len(g) == 2) else ""
                    add(m.start(), q, fld or "update,draw,flags (Actor_Kill or similar)", m.group(0).split("(")[0], "")
                for m in re.finditer(r"(Matrix_MultVec3f|Math_Vec3f_Sum|Matrix_MtxFToYXZRot|Math_Vec3f_Diff|Math_Vec3f_Lerp)\([^;]*?&" + e + r"->([\w.]+)\s*[,)]", body):
                    g = m.groups(); add(m.start(), p or g[1], g[-1], g[0], "")
seen, uniq = set(), []
for e in out:
    k = (e["file"], e["line"], e["writes"], e["pointer"])
    if k not in seen: seen.add(k); uniq.append(e)
json.dump(uniq, open(sys.argv[2], "w"), indent=0)
H = {}
for e in uniq: H.setdefault(e["holder"], []).append(e)
print("write sites", len(uniq), "| holder types", len(H), "| with at least one unchecked site", sum(any(not e["checks_update"] for e in v) for v in H.values()), "| can outlive a room", sum(v[0]["holder_can_leave_room"] for v in H.values()))
for h, v in sorted(H.items()):
    if v[0]["holder_can_leave_room"]: print(" ", h, sorted({(e["pointer"], e["writes"], "checked" if e["checks_update"] else "UNCHECKED") for e in v})[:14])
