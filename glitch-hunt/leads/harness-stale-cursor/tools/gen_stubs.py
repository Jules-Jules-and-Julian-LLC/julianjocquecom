#!/usr/bin/env python3
"""Emit no-op stubs for every undefined function symbol not provided by harness/stubs.c."""
import sys, re
undef, manual_c, out = sys.argv[1], sys.argv[2], sys.argv[3]
manual = set(re.findall(r"^\w[\w \*]*?\b(\w+)\s*\([^;{]*\)\s*\{", open(manual_c).read(), re.M))
names = [l.strip() for l in open(undef) if l.strip()]
with open(out, "w") as f:
    f.write("/* generated no-op stubs (graphics, audio, actors, OS). Each counts calls. */\n")
    f.write("unsigned gStubCalls;\n")
    for nm in names:
        if nm in manual or nm.startswith("__"):
            continue
        f.write("int %s() { gStubCalls++; return 0; }\n" % nm)
print("auto-stubbed", len([n for n in names if n not in manual]), "functions")
