#!/usr/bin/env python3
"""Turn Project Oceanside's hand-written room tables (kyleburnette/Project-Oceanside, GPL-3.0) into this
simulator's scene text format. Only actor ids, their order, and the community's behaviour notes are kept.
usage: import_oceanside.py <scene.json> <out.txt> [--trans-door ROOM:ID:A:B ...]"""
import json, sys, re
HOLD = {0x82, 0xB0, 0x90, 0x9, 0x81}
BREAK = {0x82, 0xB0, 0x90, 0x92, 0xFC, 0xED, 0x3B}
d = json.load(open(sys.argv[1]))
rooms = {int(r): [a if "actorID" in a else list(a.values())[0] for a in rm["actorList"]] for r, rm in d["rooms"].items()}
trans = {}
for r, L in rooms.items():
    for a in L:
        if isinstance(a.get("transition"), list) and a["transition"]:
            trans[a.get("sceneTransitionID", 0)] = (int(a["actorID"], 16), *a["transition"], "plane%d" % a.get("sceneTransitionID", 0))
out = ["# room tables transcribed from Project Oceanside (https://github.com/kyleburnette/Project-Oceanside, GPL-3.0)",
       "# act <id> <flags> <kids> <kid id> <leaks> <leak size> <note>   flags: s singleton, h can be held, b breakable, l spawns after the rest, - none",
       "scene " + d["sceneName"]]
n = len(trans)
doors = []
for r, L in sorted(rooms.items()):
    for a in L:
        i = int(a["actorID"], 16)
        if i in (0x5, 0x1E): doors.append((i, r, r, "door_room%d" % r))
# scene-wide order: a door listed before the planes of its room comes before them in the scene's list
first = {}
for r, L in rooms.items():
    ids = [int(a["actorID"], 16) for a in L]
    for d_ in (0x5, 0x1E):
        if d_ in ids: first[r] = 0x18 in ids and ids.index(d_) < ids.index(0x18)
for i, a, b, tag in doors:
    if first.get(a): out.append("trans %02X %d %d %s" % (i, a, -1, tag))
for t in sorted(trans): out.append("trans %02X %d %d %s" % trans[t])
for i, a, b, tag in doors:
    if not first.get(a): out.append("trans %02X %d %d %s" % (i, a, -1, tag))
for r, L in sorted(rooms.items()):
    out.append("room %d" % r)
    seen = {}
    for a in L:
        i = int(a["actorID"], 16)
        if (isinstance(a.get("transition"), list) and a["transition"]) or i in (0x5, 0x1E): continue
        fl = ""
        if a.get("isSingleton"): fl += "s"
        if i in HOLD: fl += "h"
        if i in BREAK or a.get("isDeallocatable") or a.get("isClearable"): fl += "b"
        if i in (0x15B, 0x212) and seen.get(i): fl += "l"
        seen[i] = seen.get(i, 0) + 1
        leak = (2, 0xB0) if i == 0xCA else (0, 0)
        tag = re.sub(r"[^A-Za-z0-9]+", "_", a["description"]).strip("_") or "x"
        kid = a.get("offspringActorID") or 0
        if isinstance(kid, str): kid = int(kid, 16)
        out.append("act %03X %s %d %X %d %X %s" % (i, fl or "-", a.get("numberOfOffspring") or 0, kid, leak[0], leak[1], tag[:26]))
open(sys.argv[2], "w").write("\n".join(out) + "\n")
print(sys.argv[2], "rooms", len(rooms), "actors", {r: len(L) for r, L in rooms.items()})
