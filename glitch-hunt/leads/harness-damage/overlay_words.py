#!/usr/bin/env python3
"""What a frozen victim reads if a bottle item's OVERLAY CODE (not its instance) lands on the freed attacker block.

Input: objects built with the decomp's own matching compiler (IDO 7.1, build/ido/*.o). Each object is first checked
against the US symbol table: every function must sit at its console address, otherwise it is not used.
"""
import re, struct, subprocess, sys
MM = sys.argv[1] if len(sys.argv) > 1 else "/home/user/zeldaret/mm"
sym = dict((m[0], int(m[1], 16)) for m in re.findall(r"^(\w+) = (0x[0-9A-F]+);", open(MM + "/tools/disasm/n64-us/functions.txt").read(), re.M))
OFFS = [(0x24, "ac->world.pos.x"), (0x28, "y"), (0x2C, "z"), (0x15C, "dmgFlags (wave/fins/hook)"), (0x160, "effect,damage"), (0x1C0, "dmgFlags (arrow)"), (0x1C4, "effect,damage (arrow)")]
for a in "Obj_Aqua En_Elf En_Fish En_Mushi2 En_Ot En_Dnp En_Zoraegg En_Torch2 Eff_Change".split():
    o = "build/ido/%s.o" % a
    text = None
    for l in subprocess.check_output(["mips-linux-gnu-readelf", "-SW", o], text=True).splitlines():
        m = re.search(r"\] \.text\s+PROGBITS\s+\w+ (\w+) (\w+)", l)
        if m: text = open(o, "rb").read()[int(m[1], 16):][: int(m[2], 16)]
    funcs = []
    for l in subprocess.check_output(["mips-linux-gnu-nm", "-n", o], text=True).splitlines():
        p = l.split()
        if len(p) == 3 and p[1] in "tT" and p[2] in sym: funcs.append((int(p[0], 16), p[2]))
    base = min(sym[n] for _, n in funcs)
    bad = [n for off, n in funcs if sym[n] - base != off]
    rel, call = {}, {}
    cur = None
    for l in subprocess.check_output(["mips-linux-gnu-readelf", "-rW", o], text=True).splitlines():
        if "Relocation section" in l: cur = l
        m = re.match(r"^([0-9a-f]{8})\s+\w+\s+(R_MIPS_\w+)\s+\w+\s+(\S+)", l)
        if m and cur and ".rel.text" in cur: rel[int(m[1], 16)] = m[2]; call[int(m[1], 16)] = m[3]
    print("%-11s %d/%d functions at their US addresses%s" % (a, len(funcs) - len(bad), len(funcs), "" if not bad else "  MISMATCH " + str(bad[:3])))
    for off, what in OFFS:
        w = struct.unpack(">I", text[off:off + 4])[0]
        fixed = rel.get(off) == "R_MIPS_26" and call[off] in sym
        if fixed: w = 0x0C000000 | (sym[call[off]] & 0x0FFFFFFF) >> 2
        ins = subprocess.check_output("mips-linux-gnu-objdump -d --start-address=%d --stop-address=%d %s | tail -1 | cut -f3-" % (off, off + 4, o), shell=True, text=True).strip().replace("\t", " ")
        extra = "  as float %.4g" % struct.unpack(">f", text[off:off + 4])[0] if off < 0x30 else "  bit31(keg)=%d fire=%d ice=%d light=%d bomb=%d punch/pound=%d" % (w >> 31, w >> 11 & 1, w >> 12 & 1, w >> 13 & 1, w >> 3 & 1, bool(w & 0x500)) if "dmgFlags" in what else "  damage byte=%d" % (w >> 16 & 0xFF)
        print("   +0x%03X %-26s %08X %-26s%s%s" % (off, what, w, ins, extra, "  (call to %s, fixed US address)" % call[off] if fixed else "  (relocated: %s)" % rel[off] if off in rel else ""))
