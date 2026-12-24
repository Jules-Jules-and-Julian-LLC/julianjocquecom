#!/usr/bin/env python3
"""For every global array defined in the compiled game objects whose header declaration has
no size (`extern T name[];`), emit a sized redeclaration so UBSan's bounds check knows the
real table length in every translation unit. Sizes come from `nm -S` on the objects
(i.e. from the compiler, not from us)."""
import sys, re, subprocess, glob, os
MM, out, objs = sys.argv[1], sys.argv[2], sys.argv[3:]
sizes = {}
for o in objs:
    for l in subprocess.run(["nm", "-S", o], capture_output=True, text=True).stdout.splitlines():
        p = l.split()
        if len(p) == 4 and p[2] in "DdBbRrC":
            sizes[p[3]] = int(p[1], 16)
decl = re.compile(r"^extern\s+([\w \*]+?)\s*\b(\w+)\[\]((?:\[[^\]]+\])*)\s*;", re.M)
hdrs = glob.glob(os.path.join(MM, "include/*.h")) + glob.glob(os.path.join(MM, "src/overlays/kaleido_scope/ovl_kaleido_scope/*.h"))
seen, lines = set(), []
for h in sorted(hdrs):
    for m in decl.finditer(open(h).read()):
        ty, nm, rest = m.group(1), m.group(2), m.group(3)
        if nm in sizes and nm not in seen:
            seen.add(nm)
            lines.append("extern %s %s[0x%X / sizeof(%s%s)]%s; /* %s */" % (ty, nm, sizes[nm], ty, " " + rest if rest else "", rest, os.path.basename(h)))
with open(out, "w") as f:
    f.write("/* generated: sized redeclarations of extern tables, for UBSan bounds checks */\n" + "\n".join(lines) + "\n")
print("sized", len(lines), "extern tables:", " ".join(sorted(seen)))
