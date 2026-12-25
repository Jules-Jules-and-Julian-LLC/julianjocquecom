#!/usr/bin/env python3
"""Empty stand-ins for the pictures and models that sit inside an actor's code file (names from the decomp's XML, no ROM).
usage: gen_ovl_assets.py MM_DIR OUT_DIR overlay..."""
import os, sys, xml.etree.ElementTree as ET
mm, out = sys.argv[1:3]
T = {"Texture": "static u64 %s[1];", "DList": "static Gfx %s[1];", "Array": "static Vtx %s[1];", "Mtx": "static Mtx %s;"}
for o in sys.argv[3:]:
    d = "%s/stubinc/assets/overlays/%s" % (out, o); os.makedirs(d, exist_ok=True)
    with open("%s/%s.c" % (d, o), "w") as f:
        f.write("/* generated stand-in: names only, no game data */\n")
        for el in ET.parse("%s/assets/xml/overlays/%s.xml" % (mm, o)).getroot().iter():
            if el.tag in T and el.get("Name"): f.write(T[el.tag] % el.get("Name") + "\n")
