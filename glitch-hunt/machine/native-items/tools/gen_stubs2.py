#!/usr/bin/env python3
"""Stubs for every function the compiled game code calls but nobody defines.
i386 returns floats on the x87 stack, so functions declared f32/f64 in the game headers get a float stub.
usage: gen_stubs2.py <mm> <undefined functions> <out.c>"""
import sys, re, glob
mm, undef, out = sys.argv[1:4]
hdr = "\n".join(open(h, errors="replace").read() for h in glob.glob(mm + "/include/**/*.h", recursive=True))
hdr += "\n".join(open(h, errors="replace").read() for h in glob.glob(mm + "/src/overlays/**/*.h", recursive=True))
flt = set(re.findall(r"\b(?:f32|f64|float|double)\s+(\w+)\s*\(", hdr))
structs = set(re.findall(r"^(?:extern )?(?:Vec3f|Vec3s|Vec2f|Color_RGBA8|Color_RGB8|MtxF)\s+(\w+)\s*\(", hdr, re.M))
names = [l.strip() for l in open(undef) if l.strip()]
bad = [n for n in names if n in structs]
if bad: print("WARNING struct-returning functions stubbed as int:", bad)
with open(out, "w") as f:
    f.write("/* generated no-op stubs: graphics, audio, camera, collision, effects, OS */\nunsigned gStubCalls;\n")
    for n in names:
        f.write(("float %s() { gStubCalls++; return 0.0f; }\n" if n in flt else "int %s() { gStubCalls++; return 0; }\n") % n)
print("auto-stubbed %d functions (%d returning float)" % (len(names), sum(n in flt for n in names)))
