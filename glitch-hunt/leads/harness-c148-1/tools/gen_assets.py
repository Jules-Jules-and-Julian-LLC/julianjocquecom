#!/usr/bin/env python3
"""Stand-in asset headers + definitions, generated from the decomp's asset XML (no ROM needed).

usage: gen_assets.py MM_DIR OUT_DIR
Writes OUT_DIR/stubinc/assets/objects/<obj>/<obj>.h (declarations) and OUT_DIR/assets.c (storage).
What is real here: symbol names, limb enums, and the FRAME COUNT of every player animation
(assets/xml/misc/link_animetion.xml carries it). What is synthetic: everything else. All
poses, textures, display lists are zero bytes."""
import sys, os, glob, re
import xml.etree.ElementTree as ET
MM, OUT = sys.argv[1], sys.argv[2]
OBJS = """gameplay_keep gameplay_dangeon_keep gameplay_field_keep object_bdoor object_gi_hearts object_link_boy object_link_goron object_link_zora
object_link_nuts object_link_child object_zog""".split()
OBJS += [os.path.basename(p)[:-4] for p in glob.glob(MM + "/assets/xml/objects/object_mask_*.xml")]
DEFINED = set(OBJS)   # storage is only emitted for these; the rest get declarations (autostub.py gives storage if used)
OBJS += [os.path.basename(p)[:-4] for p in sorted(glob.glob(MM + "/assets/xml/objects/*.xml")) if os.path.basename(p)[:-4] not in DEFINED]
frames, offs = {}, {}
# SYNTHETIC lengths for Mikau's animations (the real ones are in the ROM). Lower bounds come from the source:
# stand-up plays footsteps at frames 136/155, walk at 12/37 with a move window from 24 to 35, collapse lands at 43.
# The values below also match the size of each animation block (XML offsets) at about 54 animated channels.
ZOG = {"object_zog_Anim_014B10": 160, "object_zog_Anim_018600": 48, "object_zog_Anim_01A06C": 61}
for el in ET.parse(MM + "/assets/xml/misc/link_animetion.xml").getroot().iter("PlayerAnimationData"):
    frames[el.get("Name")[:-5]] = int(el.get("FrameCount"))
    offs[el.get("Name")[:-5]] = int(el.get("Offset"), 16)   # real offset inside the ROM's link_animetion file
CT = {"Texture": "u64 %s[]", "DList": "Gfx %s[]", "Animation": "AnimationHeader %s", "Collision": "CollisionHeader %s",
      "TextureAnimation": "AnimatedMaterial %s[]", "Mtx": "Mtx %s", "Array": "Vtx %s[]", "Blob": "u8 %s[]",
      "PlayerAnimation": "PlayerAnimationHeader %s", "Limb": "u8 %s[]", "KeyFrameSkel": "KeyFrameSkeleton %s",
      "KeyFrameAnimation": "KeyFrameAnimation %s"}
defs, seen, nanim = ['#include "global.h"', '#include "z64animation.h"', '#include "z64keyframe.h"', '#include "z64scene.h"'], set(), 0
for o in OBJS:
    p = "%s/assets/xml/objects/%s.xml" % (MM, o)
    if not os.path.exists(p):
        print("no xml for", o); continue
    root = ET.parse(p).getroot()
    h = ["#ifndef S_%s_H" % o, "#define S_%s_H" % o, "/* generated stand-in, declarations only */",
         '#include "ultra64.h"', '#include "z64animation.h"', '#include "z64bgcheck.h"', '#include "z64scene.h"', '#include "z64keyframe.h"']
    here, D = set(), (defs if o in DEFINED else [])
    for f in root.iter("File"):
        limbs = []
        els = list(f)
        for el in els:
            n = el.get("Name")
            if el.tag == "Limb":
                limbs.append(el.get("EnumName"))
            if el.tag == "Skeleton" and el.get("EnumName") and limbs and all(limbs):
                h.append("typedef enum %s { %s = 0, %s, %s } %s;" % (el.get("EnumName"), el.get("LimbNone"), ", ".join(limbs), el.get("LimbMax"), el.get("EnumName")))
            nl = len(limbs)
            if el.tag == "Skeleton":
                limbs = []
            if not n or n in here or el.tag in ("ExternalFile", "PlayerAnimationData"):
                continue
            here.add(n)
            if o in DEFINED:
                if n in seen: continue
                seen.add(n)
            if el.tag == "Skeleton":
                flex = el.get("Type") == "Flex"
                h.append("extern %s %s;" % ("FlexSkeletonHeader" if flex else "SkeletonHeader", n))
                D.append("static void* %s_segs[%d];" % (n, nl + 1))
                D.append("%s %s = %s;" % ("FlexSkeletonHeader" if flex else "SkeletonHeader", n,
                    ("{ { %s_segs, %d }, %d }" if flex else "{ %s_segs, %d }") % ((n, nl, nl) if flex else (n, nl))))
                continue
            t = CT.get(el.tag)
            if not t:
                continue
            if el.tag == "Array" and len(el) and el[0].tag in ("Vector", "Scalar"):
                t = "Vec3s %s[]" if el[0].tag == "Vector" else "u8 %s[]"
            h.append("extern " + t % n + ";")
            if el.tag == "Texture":
                h.append("#define %s_WIDTH %s\n#define %s_HEIGHT %s" % (n, el.get("Width"), n, el.get("Height")))
            if el.tag == "PlayerAnimation":
                fc = frames.get(n)
                if fc is None:
                    fc = 20   # unnamed duplicates the player code never plays
                nanim += 1
                D.append("PlayerAnimationHeader %s = { { %d }, { (void*)0x%08X } };" % (n, fc, 0x07000000 | offs.get(n, 0)))
            elif el.tag == "Animation":
                D.append("static s16 %s_f[4]; static JointIndex %s_j[64]; AnimationHeader %s = { { %d }, %s_f, %s_j, 2 };" % (n, n, n, ZOG.get(n, 20), n, n))
            elif t.endswith("[]"):
                D.append((t % n).replace("[]", "[4]") + ";")
            else:
                D.append(t % n + ";")
    h.append("#endif")
    d = "%s/stubinc/assets/objects/%s" % (OUT, o)
    os.makedirs(d, exist_ok=True)
    open("%s/%s.h" % (d, o), "w").write("\n".join(h) + "\n")
open(OUT + "/assets.c", "w").write("\n".join(defs) + "\n")
print("asset stand-ins:", len(seen), "symbols,", nanim, "player animations with real frame counts")
