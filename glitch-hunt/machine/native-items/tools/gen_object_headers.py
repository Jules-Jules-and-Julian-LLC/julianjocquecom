#!/usr/bin/env python3
"""Declaration-only stand-in headers for assets/objects/*, from the decomp's asset XML (no ROM, no data).

Each symbol becomes an ABSOLUTE linker symbol equal to its N64 segmented address, as on the console.
Also writes player_anims.txt: the offsets of every PlayerAnimation header inside gameplay_keep, so the harness
can put an INVENTED frame count there (real animation lengths only exist in the ROM)."""
import sys, os, glob
import xml.etree.ElementTree as ET
MM, OUT = sys.argv[1], sys.argv[2]
T = {"Texture": "u64 %s[]", "DList": "Gfx %s[]", "Animation": "AnimationHeader %s", "PlayerAnimation": "PlayerAnimationHeader %s",
     "Collision": "CollisionHeader %s", "Array": "Vtx %s[]", "Vtx": "Vtx %s[]", "Blob": "u8 %s[]",
     "TextureAnimation": "AnimatedMaterial %s[]", "Mtx": "Mtx %s", "KeyFrameAnimation": "KeyFrameAnimation %s",
     "KeyFrameSkel": "KeyFrameSkeleton %s", "CurveAnimation": "CurveAnimationHeader %s", "PlayerAnimationData": "s16 %s[]"}
ld, anims, n = [], [], 0
for xml in sorted(glob.glob(os.path.join(MM, "assets/xml/objects/*.xml"))):
    base = os.path.basename(xml)[:-4]
    root = ET.parse(xml).getroot()
    out = ["#ifndef STUB_%s_H" % base.upper(), "#define STUB_%s_H" % base.upper(),
           "/* stand-in generated from objects/%s.xml: declarations only, no game data */" % base,
           '#include "ultra64.h"', '#include "z64animation.h"', '#include "z64bgcheck.h"', '#include "z64scene.h"', '#include "z64keyframe.h"', '#include "z64curve.h"']
    for f in root.iter("File"):
        seg = int(f.get("Segment", "0")); limbs = []
        for el in f:
            name = el.get("Name"); tag = el.tag
            if tag == "Limb" and el.get("EnumName"):
                limbs.append(el.get("EnumName"))
            if tag == "Skeleton" and el.get("LimbMax"):
                out.append("typedef enum %s {\n    %s," % (el.get("EnumName", name + "Limb"), el.get("LimbNone")))
                out.append("    " + ", ".join(limbs + [el.get("LimbMax")]) + "\n} %s;" % el.get("EnumName", name + "Limb")); limbs = []
            if not name or el.get("Offset") is None:
                continue
            if tag == "Skeleton":
                d = {"Flex": "FlexSkeletonHeader %s", "Curve": "CurveSkeletonHeader %s"}.get(el.get("Type"), "SkeletonHeader %s")
            elif tag == "Limb":
                d = {"LOD": "LodLimb %s", "Skin": "SkinLimb %s", "Curve": "SkelCurveLimb %s"}.get(el.get("LimbType"), "StandardLimb %s")
            elif tag == "Array":
                kids = [c.tag for c in el]
                d = "Vec3s %s[]" if kids == ["Vector"] else "s16 %s[]" if kids == ["Scalar"] else "Vtx %s[]"
            elif tag == "Vector":
                d = ("Vec3f %s" if el.get("Type") == "f32" else "Vec3s %s")
            elif tag == "Scalar":
                d = el.get("Type", "s16") + " %s"
            elif tag in T:
                d = T[tag]
            else:
                continue
            off = int(el.get("Offset"), 16); n += 1
            out.append("extern " + d % name + ";")
            if tag == "Texture":
                out.append("#define %s_WIDTH %s\n#define %s_HEIGHT %s" % (name, el.get("Width"), name, el.get("Height")))
            ld.append("PROVIDE(%s = 0x%08X);" % (name, (seg << 24) | off))
            if tag == "PlayerAnimation":
                anims.append((off, name))
    out.append("#endif")
    d = os.path.join(OUT, "assets/objects", base); os.makedirs(d, exist_ok=True)
    open(os.path.join(d, base + ".h"), "w").write("\n".join(out) + "\n")
open(os.path.join(OUT, "objects.ld"), "w").write("/* generated: object asset symbols as segmented addresses; no game data */\n" + "\n".join(ld) + "\n")
open(os.path.join(OUT, "player_anims.txt"), "w").write("".join("%d %s\n" % a for a in anims))
print("generated", n, "object asset declarations;", len(anims), "player animations")
