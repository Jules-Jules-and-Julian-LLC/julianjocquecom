#!/usr/bin/env python3
"""Room lists for EVERY scene, once the owner's own game file is there.
  python3 machine/romdata/extract.py YOUR_FILE.z64          (writes one JSON per scene to a scratch folder)
  python3 machine/heap/tools/from_romdata.py <that folder> <output folder outside the repo> [--layer N]
Turns each scene JSON into this simulator's text format (actor ids and order only; plus a note with each water surface).
Behaviour notes that are not in the room lists (which actors delete themselves, spawners, leaks) come from BEHAVE below.
Keep the output outside the repository: it is derived from the game file."""
import glob, json, os, sys
HOLD = {0x82, 0xB0, 0x90, 0x9, 0x81, 0x11, 0xE7, 0x1F}          # can be picked up
BREAK = {0x82, 0xB0, 0x90, 0x92, 0xFC, 0xED, 0x3B, 0xE}         # a player can remove it
SINGLE = {0x15A, 0x1CA}                                         # only one may exist; later copies delete themselves
KIDS = {0xE8: (7, 0xE), 0xB3: (9, 0x90)}                        # spawners (Obj_Mure3 rupees, Obj_Mure2 grass or rocks)
LEAK = {0xCA: (2, 0xB0)}
src, dst = sys.argv[1], sys.argv[2]; layer = int(sys.argv[sys.argv.index("--layer") + 1]) if "--layer" in sys.argv else 0
os.makedirs(dst, exist_ok=True); n = 0
for p in sorted(glob.glob(os.path.join(src, "*.json"))):
    d = json.load(open(p))
    if not isinstance(d, dict) or "rooms" not in d or not d["rooms"]: continue
    L = d["by_layer"][layer] if layer < len(d.get("by_layer", [])) else d; rooms = d["rooms"][min(layer, len(d["rooms"]) - 1)]
    out = ["# from the owner's own game file via machine/romdata/extract.py; do not commit", "scene " + d["scene"]["name"]]
    for t in L["transition_actors"][:32]:
        a, b = t["sides"][0]["room"], t["sides"][1]["room"]
        same = a == b or b < 0
        out.append("trans %02X %d %d %s@%d,%d,%d" % (t["id"], a, -1 if same else b, t["name"], *t["pos"]))
    for w in d.get("water_boxes", []): out.append("# water " + json.dumps(w))
    for r in rooms:
        out.append("room %d" % r["room"])
        for a in r["actors"][:80]:
            i = a["id"]; k = KIDS.get(i, (0, 0)); l = LEAK.get(i, (0, 0))
            if i == 0xB3 and not a["params"] & 1: k = (8, 0xB0)
            fl = ("s" if i in SINGLE else "") + ("h" if i in HOLD else "") + ("b" if i in BREAK else "")
            out.append("act %03X %s %d %X %d %X %s" % (i, fl or "-", k[0], k[1], l[0], l[1], ("%s_%04X" % (a["name"], a["params"] & 0xFFFF))[:26]))
    open(os.path.join(dst, os.path.basename(p)[:-5] + ".txt"), "w").write("\n".join(out) + "\n"); n += 1
print(n, "scene files written to", dst, "- next: python3 tools/arrow_table.py", os.path.join(dst, "*.txt"))
