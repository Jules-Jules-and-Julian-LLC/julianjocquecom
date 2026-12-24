#!/usr/bin/env python3
"""Compile one whole decomp file natively although the ROM-extracted asset headers are missing.
usage: build_tu.py HERE MM FILE.c OUT.o [extra gcc args...]
Missing headers become empty stand-ins in build/stubinc; names that only those headers declare (textures, models,
animations) are declared as opaque byte arrays (or as int constants when the compiler needs a constant), so their contents are never real data.
Prints how many of each were needed."""
import os, re, subprocess, sys
here, mm, src, out = sys.argv[1:5]
out = os.path.abspath(out)
extra = sys.argv[5:]
B = here + '/build'
CC = 'gcc -m32 -malign-double -funsigned-char -fno-builtin -std=gnu99 -g -O1 -w -fno-common -fno-omit-frame-pointer'.split()
DEF = ('-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include %s/include/versions.h' % mm).split()
INC = ['-I' + p for p in (B + '/stubinc', B, here + '/harness', mm + '/include', mm + '/include/libc', mm + '/src', mm, os.path.dirname(os.path.join(mm, src)))]
decl = '%s/decl_%s.h' % (B, os.path.basename(src)[:-2])
open(decl, 'w').write('')
arrays, consts, hdrs = {}, {}, 0
def write():
    with open(decl, 'w') as f:
        for n in sorted(arrays): f.write('extern unsigned char %s[];\n' % n)
        for n, v in sorted(consts.items()): f.write('#define %s %d\n' % (n, v))
args = CC + DEF + INC + ['-include', here + '/harness/prelude.h', '-include', decl] + extra
for it in range(200):
    p = subprocess.run(args + ['-fsyntax-only', '-fmax-errors=0', src], cwd=mm, capture_output=True, text=True)
    if p.returncode == 0: break
    m = re.search(r'fatal error: ([^:]+): No such file', p.stderr)
    if m:
        h = m.group(1); os.makedirs(os.path.dirname('%s/stubinc/%s' % (B, h)), exist_ok=True)
        open('%s/stubinc/%s' % (B, h), 'w').close(); hdrs += 1; continue
    new = set(re.findall(r"error: [‘'](\w+)[’'] undeclared", p.stderr)) - set(arrays) - set(consts)
    if new:
        for n in new: arrays[n] = 1
        write(); continue
    moved = False
    for line in p.stderr.split('\n'):
        m = re.search(r'^([^:\s]+):(\d+):\d+: error: (.*(constant|integer|case label|array size|enumerator|bit-field).*)', line)
        if m:
            t = open(os.path.join(mm, m.group(1)) if not m.group(1).startswith('/') else m.group(1)).read().split('\n')[int(m.group(2)) - 1]
            for n in re.findall(r'\w+', t):
                if n in arrays: del arrays[n]; consts[n] = 1; moved = True
    if moved: write(); continue
    sys.stderr.write('\n'.join(l for l in p.stderr.split('\n') if 'error' in l)[:3000]); sys.exit(1)
r = subprocess.run(args + ['-c', src, '-o', out], cwd=mm)
print('%s: stand-in headers %d, opaque asset names %d, asset constants set to 1: %d (%s)' % (src, hdrs, len(arrays), len(consts), ' '.join(sorted(consts))))
sys.exit(r.returncode)
