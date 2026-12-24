#!/usr/bin/env python3
"""For every actor type: which bytes does a stale held pointer P overwrite when the actor sits at T, for every possible
P - T, and is that useful? actors_full.json -> data/targets.txt (for the C search) + results/targets.json (ranked).

What Link's hands write through a stale heldActor every drawn frame (z_player_lib.c, Player_PostLimbDrawGameplay):
  P+0x24 f32 x, P+0x28 f32 y, P+0x2C f32 z   midpoint of Link's hands
  P+0x32 s16 and P+0xBE s16                  Link's facing angle plus a constant (any 16-bit value)
and once on throw (z_player.c, func_808409A8 / Player_DetachHeldActor):
  P+0x68 f32, P+0x70 f32, P+0x120 u32 = 0
"""
import json, os, re, sys
A = json.load(open(sys.argv[1]))
W = [("X", 0x24, 4), ("Y", 0x28, 4), ("Z", 0x2C, 4), ("angle", 0x32, 2), ("angle", 0xBE, 2)]
THROW = [("throw_vy", 0x68, 4), ("throw_speed", 0x70, 4), ("throw_null", 0x120, 4)]
SIZE = {"s16": 2, "u16": 2, "s8": 1, "u8": 1, "s32": 4, "u32": 4, "f32": 4, "short": 2, "int": 4, "unsigned short": 2}
def size(ty):
    m = re.match(r"^(.*?)\[(\d+)\](?:\[(\d+)\])?$", ty)
    if m: return size(m.group(1).strip()) * int(m.group(2)) * int(m.group(3) or 1)
    if ty.endswith("*") or "(*)" in ty or ty.endswith("Func"): return 4
    return SIZE.get(ty, 0)
# (actor, field) -> (score 0-100, what a write does). Hand-checked against the source.
KNOWN = {
 ("En_Look_Nuts", "spawnIndex"): (95, "entrance the guard throws Link out to (Entrance_CreateFromSpawn(spawnIndex))"),
 ("En_Box", "getItemId"): (95, "item inside the chest"),
 ("En_Item00", "getItemId"): (90, "item given when the drop is touched"),
 ("En_Kaizoku", "exitIndex"): (70, "exit used after the pirate fight (setupExitList[exitIndex])"),
 ("En_Bomjimb", "unk_2B2"): (70, "exit used by the Bomber (setupExitList[unk_2B2])"),
}
RX = [(r"(^|\.)(getItemId|giId|getItem|itemGiven|itemGetId|giDrawId)\w*$", 70, "item given"),
      (r"(entrance|exitIndex|spawnIndex)", 70, "destination"),
      (r"(switchFlag|switchFlags|chestFlag|treasureFlag|collectibleFlag|collectableFlag|clearFlag)", 60, "which flag is set or read"),
      (r"(weekEventReg|eventFlag)", 60, "which event flag is set"),
      (r"^actor\.textId$|(^|\.)actor\.textId$", 45, "which text box opens"),
      (r"(^|\.)actor\.params$", 50, "actor variant / flags / destination encoded in params"),
      (r"(^|\.)actor\.room$|(^|\.)actor\.category$", 35, "room number: 0xFF makes the actor follow Link through rooms"),
      (r"(rupee|price|cost)", 40, "price or rupee amount"),
      (r"(^|\.)csId\w*$", 25, "which cutscene plays")]
FN = re.compile(r"(Func|func|\(\*\)|update|draw|destroy|init$)")
PTRFUNC = lambda path, ty: bool("Func" in ty or "(*)" in ty)
res = []
for a in A:
    if not a.get("fields") or a["id"] == 0: continue
    leaves = []
    F = a["fields"]
    for i, (off, path, ty) in enumerate(F):
        if i + 1 < len(F) and F[i + 1][1].startswith(path + "."): continue
        s = size(ty)
        if s: leaves.append((off, s, path, ty))
    inst = a["inst"]
    for delta in range(-0xC0, inst + 16, 16):
        hits, good, bad = [], [], []
        for kind, w, n in W + THROW:
            lo, hi = delta + w, delta + w + n
            if hi <= -16 or lo >= inst: continue
            if lo < 0:
                bad.append("heap header of the target"); continue
            for off, s, path, ty in leaves:
                if off < hi and off + s > lo:
                    part = "all" if lo <= off and hi >= off + s else "part"
                    fn = PTRFUNC(path, ty); ptr = ty.endswith("*") or fn
                    thr = kind.startswith("throw")
                    rel = "low half" if n == 4 and s == 2 and off == lo + 2 else "high half" if n == 4 and s == 2 and off == lo else "bytes %d-%d" % (max(off, lo) - lo, min(off + s, hi) - lo - 1) if n == 4 and s < 4 else "low half of field" if n == 2 and s == 4 and lo == off + 2 else "all"
                    hits.append([kind, off, s, path, ty, rel])
                    if ptr and not (kind == "throw_null" and ("parent" in path or "child" in path)):
                        # a pointer: a float there is a crash when used; an angle in the low half redirects it
                        if n == 2 and fn: good.append((55, path, off, kind, rel, "function pointer, low 16 bits = Link's angle: jumps inside the same 64 KB (code execution lead)"))
                        elif not thr or fn: bad.append(f"{kind} overwrites pointer {path}")
                        else: bad.append(f"{kind} overwrites pointer {path}")
                    elif not thr:
                        k = (a["name"], path)
                        sc = KNOWN.get(k)
                        if not sc:
                            for rx, v, txt in RX:
                                if re.search(rx, path): sc = (v, txt); break
                        if sc:
                            v, txt = sc
                            if n == 4 and rel == "high half": v -= 15; txt += " (value limited to the top half of a coordinate float)"
                            if n == 4 and s == 4 and "Id" in path: v -= 40; txt += " (only a whole float fits: usually out of range)"
                            good.append((v, path, off, kind, rel, txt))
        for g in good:
            res.append(dict(actor=a["name"], id=a["id"], delta=delta, score=g[0], field=g[1], offset=g[2], by=g[3], part=g[4], effect=g[5], damage=sorted(set(bad))))
# overlay data target: Door_Ana's entrance table sEntrances at overlay + 0x5EC (see README for how that offset was checked)
for i in range(15):
    for kind, w, n in W:
        for half in ((0, 2) if n == 4 else (0,)):
            d = 0x5EC + 2 * i - w - half
            if d % 16 == 0 and half == 2 or (n == 2 and d % 16 == 0):
                res.append(dict(actor="Door_Ana", id=0x55, delta=d, overlay=True, score=98 if i == 5 else 80, field=f"sEntrances[{i}]", offset=0x5EC + 2 * i, by=kind,
                                part="low half" if n == 4 else "all", effect="raw entrance index used by grotto type %d: warp anywhere" % i, damage=[]))
res.sort(key=lambda r: (-r["score"], len(r["damage"]), r["id"], r["delta"]))
json.dump(res, open(sys.argv[3], "w"), indent=0)
best = {}
for r in res:
    k = (r["id"], bool(r.get("overlay")), r["delta"])
    if k not in best or r["score"] - 25 * bool(r["damage"]) > best[k][0]: best[k] = (r["score"] - 25 * bool(r["damage"]), r)
with open(sys.argv[2], "w") as f:
    f.write("# id kind(I instance, O overlay) delta(P-T, hex, signed) score damage field by   (from tools/gen_targets.py)\n")
    for (i, o, d), (s, r) in sorted(best.items()):
        f.write("%03X %s %s%X %d %d %s %s\n" % (i, "O" if o else "I", "-" if d < 0 else "", abs(d), s, len(r["damage"]), r["field"], r["by"]))
print("target alignments", len(res), "distinct (actor, delta)", len(best), "clean and score>=60:", sum(1 for r in res if r["score"] >= 60 and not r["damage"]))
