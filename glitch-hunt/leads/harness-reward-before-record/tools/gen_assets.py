#!/usr/bin/env python3
"""Stand-in asset headers for the c144-0 harness, generated from the decomp's asset XML (no ROM data).

usage: gen_assets.py MM_DIR OUT_DIR header1.h header2.h ...   (headers as the game includes them)
  * one declaration-only header per requested asset header (names, C types, limb enums, texture sizes)
  * OUT_DIR/player_anims.c: every gPlayerAnim_* header with the REAL frame count listed in
    assets/xml/misc/link_animetion.xml (the pose data itself is ROM data and is NOT available)
"""
import os, sys
import xml.etree.ElementTree as ET

MM, OUT, HDRS = sys.argv[1], sys.argv[2], sys.argv[3:]
T = {"Texture": "u64 %s[]", "DList": "Gfx %s[]", "Animation": "AnimationHeader %s",
     "PlayerAnimation": "PlayerAnimationHeader %s", "TextureAnimation": "AnimatedMaterial %s[]",
     "Collision": "CollisionHeader %s", "Array": "Vtx %s[]", "Blob": "u8 %s[]", "Mtx": "Mtx %s"}
LIMB = {"Standard": "StandardLimb", "LOD": "LodLimb", "Skin": "SkinLimb", "Curve": "SkelCurveLimb", "Legacy": "LegacyLimb"}
SKEL = {"Normal": "SkeletonHeader", "Flex": "FlexSkeletonHeader", "Curve": "CurveSkeletonHeader"}

def decls(root):
    lines = []
    for f in root.iter("File"):
        limbs = []
        for e in f:
            n = e.get("Name")
            if not n:
                continue
            if e.tag.startswith("KeyFrame"):   # added: keyframe skeletons and animations used by the Song of Soaring actor
                lines.append("extern %s %s;" % ("KeyFrameSkeleton" if "Skel" in n else "KeyFrameAnimation", n))
            elif e.tag in T:
                lines.append("extern " + T[e.tag] % n + ";")
                if e.tag == "Texture":
                    lines.append("#define %s_WIDTH %s\n#define %s_HEIGHT %s" % (n, e.get("Width"), n, e.get("Height")))
            elif e.tag == "Limb":
                lines.append("extern %s %s;" % (LIMB.get(e.get("Type"), "StandardLimb"), n))
                limbs.append(e.get("EnumName"))
            elif e.tag == "Skeleton":
                lines.append("extern %s %s;" % (SKEL.get(e.get("Type"), "SkeletonHeader"), n))
                if e.get("LimbNone") and all(limbs) and limbs:
                    lines.append("typedef enum %s { %s, %s, %s } %s;" %
                                 (e.get("EnumName"), e.get("LimbNone"), ", ".join(limbs), e.get("LimbMax"), e.get("EnumName")))
                limbs = []
    return lines

for h in HDRS:                                    # assets/objects/foo/foo.h or assets/overlays/ovl_X/ovl_X.c
    p = h.split("/")
    xml = os.path.join(MM, "assets/xml", p[1], os.path.splitext(p[-1])[0] + ".xml")
    if not os.path.exists(xml): xml = xml.replace("_yar.xml", ".xml")   # added: icon archives
    d = os.path.join(OUT, os.path.dirname(h)); os.makedirs(d, exist_ok=True)
    body = decls(ET.parse(xml).getroot()) if os.path.exists(xml) else ["/* no XML: empty stand-in */"]
    if h.endswith(".c"):                          # overlay assets are #included as definitions: tentative arrays
        body = [l.replace("extern u64 ", "static u64 ").replace("extern Gfx ", "static Gfx ").replace("[];", "[64];") for l in body]
        if "assets/code/" in h: body = [l.replace("static ", "") for l in body]   # added: z_sub_s.c declares these as extern
    g = "STUB_" + "".join(c if c.isalnum() else "_" for c in h).upper()
    with open(os.path.join(OUT, h), "w") as fh:
        fh.write("#ifndef %s\n#define %s\n#include \"global.h\"\n%s\n#endif\n" % (g, g, "\n".join(body)))

counts = {e.get("Name")[:-5]: int(e.get("FrameCount"))
          for e in ET.parse(os.path.join(MM, "assets/xml/misc/link_animetion.xml")).getroot().iter("PlayerAnimationData")}
with open(os.path.join(OUT, "player_anims.c"), "w") as fh:
    fh.write('/* generated: real frame counts, no pose data */\n#include "global.h"\nstatic s16 sNoPose[1];\n')
    n = miss = 0
    for e in ET.parse(os.path.join(MM, "assets/xml/objects/gameplay_keep.xml")).getroot().iter("PlayerAnimation"):
        nm = e.get("Name"); c = counts.get(nm)
        if c is None:
            miss += 1; c = 1
        fh.write("PlayerAnimationHeader %s = { { %d }, sNoPose };\n" % (nm, c)); n += 1
print("asset stand-ins: %d headers, %d player animations (%d without a listed frame count)" % (len(HDRS), n, miss))
