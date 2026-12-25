#!/usr/bin/env python3
"""Generate declaration-only stand-in asset headers + linker symbols from the decomp's asset XML.

The real headers/data come from the decomp's extraction step, which needs the ROM. We have
no ROM, so:
  * headers: `extern` declarations only (name + C type + WIDTH/HEIGHT macros from the XML)
  * assets.ld: each asset symbol is an ABSOLUTE symbol equal to its N64 segmented address
    (segment << 24 | offset), exactly what the console build uses. No pixel data exists.
  * _fooSegmentRomStart/End symbols are sized from the XML (sum of texture extents).
"""
import sys, os, glob
import xml.etree.ElementTree as ET

MM, OUT = sys.argv[1], sys.argv[2]
CTYPE = {"Texture": "u64 %s[]", "DList": "Gfx %s[]", "Vtx": "Vtx %s[]", "Array": "Vtx %s[]"}
BPP = {"rgba32": 32, "rgba16": 16, "ia16": 16, "i8": 8, "ia8": 8, "ci8": 8, "i4": 4, "ia4": 4, "ci4": 4}

ld, n = [], 0
xmls = []
for pat in ("interface/*.xml", "archives/*.xml", "misc/story_static.xml", "code/*.xml"):
    xmls += glob.glob(os.path.join(MM, "assets/xml", pat))
for xml in sorted(xmls):
    rel = os.path.relpath(xml, os.path.join(MM, "assets/xml"))
    cat, base = os.path.dirname(rel), os.path.basename(rel)[:-4]
    if base == "kanji":
        continue
    root = ET.parse(xml).getroot()
    lines = ["#ifndef STUB_%s_H" % base.upper(), "#define STUB_%s_H" % base.upper(),
             "/* stand-in generated from %s: declarations only, no game data */" % rel,
             '#include "ultra64.h"']
    for f in root.iter("File"):
        seg = int(f.get("Segment", "0"))
        extent = 0
        for el in f:
            name = el.get("Name")
            if el.tag not in CTYPE or not name:
                continue
            off = int(el.get("Offset", "0"), 16)
            lines.append("extern " + CTYPE[el.tag] % name + ";")
            size = 0x100
            if el.tag == "Texture":
                w, h = int(el.get("Width")), int(el.get("Height"))
                lines.append("#define %s_WIDTH %d" % (name, w))
                lines.append("#define %s_HEIGHT %d" % (name, h))
                size = w * h * BPP[el.get("Format")] // 8
            if cat != "code":
                ld.append("%s = 0x%08X;" % (name, (seg << 24) | off))
            else:
                ld.append("%s = 0x%08X;" % (name, 0x0F000000 | (off & 0xFFFF)))
            extent = max(extent, off + size)
            n += 1
        if cat != "code":
            extent = (extent + 15) & ~15
            for nm in ([base, base + "_syms", base + "_yar"] if cat == "archives" else [base]):
                ld.append("_%sSegmentRomStart = 0x01000000;" % nm)
                ld.append("_%sSegmentRomEnd = 0x%08X;" % (nm, 0x01000000 + extent))
    lines.append("#endif")
    suffix = "_yar" if cat == "archives" else ""
    d = os.path.join(OUT, "assets", cat, base)
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, base + suffix + ".h"), "w") as fh:
        fh.write("\n".join(lines) + "\n")
with open(os.path.join(OUT, "assets.ld"), "w") as fh:
    fh.write("/* generated: asset symbols as N64 segmented addresses; no game data */\n" + "\n".join(ld) + "\n")
print("generated", n, "asset declarations")
