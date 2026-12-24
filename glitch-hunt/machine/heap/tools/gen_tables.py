#!/usr/bin/env python3
"""actors_full.json (from gen_actors.py) -> data/actors.txt, the table the C simulator reads."""
import json, sys
A = json.load(open(sys.argv[1]))
with open(sys.argv[2], "w") as f:
    f.write("# id overlay_ram_size instance_size alloc_type name   (from the decompilation source; see tools/gen_actors.py)\n")
    for a in A:
        ovl = a["ovl"] or ((a.get("file", 0) + 15) & ~15)
        f.write("%03X %X %X %s %s\n" % (a["id"], ovl, a["inst"], a["alloc"], a["name"]))
