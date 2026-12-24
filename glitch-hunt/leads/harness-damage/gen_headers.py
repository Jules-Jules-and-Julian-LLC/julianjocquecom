#!/usr/bin/env python3
"""Declaration-only stand-in headers for the decomp's asset includes (no ROM, no game data).

Usage: gen_headers.py MM_DIR OUT_DIR
For every asset XML the decomp ships, write a header with `extern` declarations (names and C types come from the XML)
plus the limb enums. The symbols themselves are zero-filled buffers made by build.sh; nothing here is game content.
"""
import glob, os, sys
import xml.etree.ElementTree as ET

MM, OUT = sys.argv[1], sys.argv[2]
SKEL = {"Flex": "FlexSkeletonHeader", "Normal": "SkeletonHeader", "Curve": "CurveSkeletonHeader"}
LIMB = {"Standard": "StandardLimb", "LOD": "LodLimb", "Skin": "SkinLimb", "Curve": "SkelCurveLimb", "Legacy": "LegacyLimb"}


def decl(el):
    t, n = el.tag, el.get("Name")
    if not n:
        return None
    if t in ("DList",): return "extern Gfx %s[];" % n
    if t == "Texture": return "extern u64 %s[];" % n
    if t in ("Vtx", "Array"): return "extern Vtx %s[];" % n if t == "Vtx" else "extern u8 %s[];" % n
    if t == "Skeleton": return "extern %s %s;" % (SKEL.get(el.get("Type", "Normal"), "SkeletonHeader"), n)
    if t == "Limb": return "extern %s %s;" % (LIMB.get(el.get("LimbType", "Standard"), "StandardLimb"), n)
    if t == "LimbTable": return "extern void* %s[];" % n
    if t == "Animation": return "extern AnimationHeader %s;" % n
    if t == "CurveAnimation": return "extern CurveAnimationHeader %s;" % n
    if t == "PlayerAnimation": return "extern PlayerAnimationHeader %s;" % n
    if t == "LegacyAnimation": return "extern LegacyAnimationHeader %s;" % n
    if t == "Collision": return "extern CollisionHeader %s;" % n
    if t == "Mtx": return "extern Mtx %s;" % n
    if t == "TextureAnimation": return "extern AnimatedMaterial %s[];" % n
    if t == "Cutscene": return "extern CutsceneData %s[];" % n
    if t == "Path": return "extern Path %s[];" % n
    return "extern u8 %s[];" % n


count = 0
for pat in ("objects/*.xml", "overlays/*.xml", "scenes/*.xml", "misc/*.xml", "code/*.xml", "interface/*.xml", "archives/*.xml"):
    for xml in sorted(glob.glob(os.path.join(MM, "assets/xml", pat))):
        rel = os.path.relpath(xml, os.path.join(MM, "assets/xml"))
        cat, base = os.path.dirname(rel), os.path.basename(rel)[:-4]
        lines = ["#ifndef STUB_%s_H" % base.upper(), "#define STUB_%s_H" % base.upper(), '#include "global.h"']
        seen = set()
        for f in ET.parse(xml).getroot().iter("File"):
            limbs = [e for e in f if e.tag == "Limb" and e.get("EnumName")]
            for el in f:
                if el.get("Name") in seen: continue
                seen.add(el.get("Name"))
                d = decl(el)
                if d: lines.append(d); count += 1
                if el.tag == "Skeleton" and el.get("EnumName") or el.tag == "LimbTable" and el.get("EnumName"):
                    off = int(el.get("Offset", "0"), 16)
                    mine = [l.get("EnumName") for l in limbs if int(l.get("Offset", "0"), 16) <= off]
                    limbs = [l for l in limbs if int(l.get("Offset", "0"), 16) > off]
                    lines.append("typedef enum { %s } %s;" % (", ".join([el.get("LimbNone")] + mine + [el.get("LimbMax")]), el.get("EnumName")))
        lines.append("#endif")
        d = os.path.join(OUT, "assets", cat, base)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, base + ".h"), "w").write("\n".join(lines) + "\n")
print("declared", count, "asset symbols")
