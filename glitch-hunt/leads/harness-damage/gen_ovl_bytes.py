#!/usr/bin/env python3
"""First 0x240 bytes of each bottle-content overlay, from the IDO objects, as a C table (goes to build/, never committed)."""
import re, subprocess, os
print("typedef struct { const char* name; unsigned char b[0x240]; } OvlBytes;\nstatic const OvlBytes sOvlBytes[] = {")
for a in "Obj_Aqua En_Elf En_Fish En_Mushi2 En_Ot En_Dnp En_Zoraegg En_Torch2 Eff_Change".split():
    o = "build/ido/%s.o" % a
    if not os.path.exists(o): continue
    for l in subprocess.check_output(["mips-linux-gnu-readelf", "-SW", o], text=True).splitlines():
        m = re.search(r"\] \.text\s+PROGBITS\s+\w+ (\w+) (\w+)", l)
        if m: t = open(o, "rb").read()[int(m[1], 16):][:0x240]
    print('{ "%s", { %s } },' % (a, ",".join(str(x) for x in t)))
print('{ 0 } };')
