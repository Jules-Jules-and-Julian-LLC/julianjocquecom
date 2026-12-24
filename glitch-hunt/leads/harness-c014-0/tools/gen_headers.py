#!/usr/bin/env python3
"""Declaration-only stand-ins for the asset headers the decomp normally extracts from the ROM.
usage: gen_headers.py MM_DIR OUT_DIR header [header ...]     (headers as named in #include lines)
Names, types and limb enums come from the decomp's assets/xml/*.xml. No game data is involved."""
import glob, os, sys
import xml.etree.ElementTree as ET

mm, out, wanted = sys.argv[1], sys.argv[2], sys.argv[3:]
SKEL = {"Flex": "FlexSkeletonHeader", "Normal": "SkeletonHeader", "Curve": "CurveSkeletonHeader"}

def decl(el):
    n, t = el.get("Name"), el.tag
    if not n: return None
    if t == "PlayerAnimation": return "extern PlayerAnimationHeader %s;" % n
    if t == "Animation": return "extern AnimationHeader %s;" % n
    if t == "CurveAnimation": return "extern CurveAnimationHeader %s;" % n
    if t == "DList": return "extern Gfx %s[];" % n
    if t == "Texture":
        return "extern u64 %s[];\n#define %s_WIDTH %s\n#define %s_HEIGHT %s" % (n, n, el.get("Width"), n, el.get("Height"))
    if t == "Skeleton": return "extern %s %s;" % (SKEL.get(el.get("Type"), "SkeletonHeader"), n)
    if t == "Collision": return "extern CollisionHeader %s;" % n
    if t == "TextureAnimation": return "extern AnimatedMaterial %s[];" % n
    if t == "Array": return "extern Vtx %s[];" % n
    if t == "Mtx": return "extern Mtx %s;" % n
    if t in ("Blob", "Cutscene", "Path"): return "extern u8 %s[];" % n
    return None

for h in wanted:
    dst = os.path.join(out, h)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    parts = h.split("/")
    base = os.path.basename(h)[:-2]
    xmls = []
    if parts[0] == "assets":
        cat = parts[1]
        for name in dict.fromkeys([parts[-2], base]):
            xmls += glob.glob(os.path.join(mm, "assets/xml", cat, name + ".xml"))
            xmls += glob.glob(os.path.join(mm, "assets/xml", cat, "*", name + ".xml"))
        xmls = xmls[:1]
    guard = "STANDIN_" + "".join(c if c.isalnum() else "_" for c in h).upper()
    if not xmls:  # message text, sub_s: nothing in the harness needs their contents
        open(dst, "w").write("/* empty stand-in */\n")
        continue
    L = ["#ifndef " + guard, "#define " + guard, "/* stand-in, declarations only */", '#include "z64animation.h"', '#include "z64bgcheck.h"', '#include "z64scene.h"']
    for x in xmls:
        for f in ET.parse(x).getroot().iter("File"):
            limbs = [el.get("EnumName") for el in f if el.tag == "Limb" and el.get("EnumName")]
            for el in f:
                d = decl(el)
                if d: L.append(d)
                if el.tag == "Skeleton" and el.get("EnumName") and el.get("LimbMax"):
                    L.append("typedef enum %s { %s } %s;" % (el.get("EnumName"), ", ".join([el.get("LimbNone")] + limbs + [el.get("LimbMax")]), el.get("EnumName")))
                    limbs = []
    L.append("#endif")
    open(dst, "w").write("\n".join(L) + "\n")
print("stand-in headers:", len(wanted))
