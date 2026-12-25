#!/usr/bin/env python3
"""First 0x240 bytes of each bottle-content overlay, from the IDO objects, as a C table (goes to build/, never committed)."""
import re, struct, subprocess, os, sys
MM = sys.argv[1] if len(sys.argv) > 1 else "/home/user/zeldaret/mm"
sym = dict((m[0], int(m[1], 16)) for m in re.findall(r"^(\w+) = (0x[0-9A-F]+);", open(MM + "/tools/disasm/n64-us/functions.txt").read(), re.M))
def link(o, t):  # "jal game_function" words become the console's real words
    cur = ""
    for l in subprocess.check_output(["mips-linux-gnu-readelf", "-rW", o], text=True).splitlines():
        if "Relocation section" in l: cur = l
        m = re.match(r"^([0-9a-f]{8})\s+\w+\s+R_MIPS_26\s+\w+\s+(\w+)", l)
        if m and ".rel.text" in cur and m[2] in sym and int(m[1], 16) + 4 <= len(t): t[int(m[1], 16):int(m[1], 16) + 4] = struct.pack(">I", 0x0C000000 | (sym[m[2]] & 0x0FFFFFFF) >> 2)
    return t
print("typedef struct { const char* name; unsigned char b[0x240]; } OvlBytes;\nstatic const OvlBytes sOvlBytes[] = {")
for a in "Obj_Aqua En_Elf En_Fish En_Mushi2 En_Ot En_Dnp En_Zoraegg En_Torch2 Eff_Change".split():
    o = "build/ido/%s.o" % a
    if not os.path.exists(o): continue
    for l in subprocess.check_output(["mips-linux-gnu-readelf", "-SW", o], text=True).splitlines():
        m = re.search(r"\] \.text\s+PROGBITS\s+\w+ (\w+) (\w+)", l)
        if m: t = open(o, "rb").read()[int(m[1], 16):][:0x240]
    print('{ "%s", { %s } },' % (a, ",".join(str(x) for x in link(o, bytearray(t)))))
print('{ 0 } };')
