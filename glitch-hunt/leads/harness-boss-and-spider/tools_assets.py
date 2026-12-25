#!/usr/bin/env python3
"""Stand-in animations for the knights and the cursed man. Their real lengths are in the game file. Here a length is estimated from the distance
between two neighbouring animations in the community's address list (about 90 bytes per frame). rig.c can stretch or shrink them all.
usage: tools_assets.py MM_DIR OUT.c"""
import re, sys
mm, out = sys.argv[1:3]
o = ['#include "global.h"', 'static s16 z[4096]; static JointIndex j[64];', 'static StandardLimb l0 = { { 0, 0, 0 }, 0xFF, 0xFF, NULL }; static void* ls[] = { &l0 };']
for obj in ('object_knight', 'object_ssh'):
    prev = None
    for line in open(f'{mm}/assets/xml/objects/{obj}.xml'):
        m = re.search(r'<(Animation|Skeleton|\w+) Name="(\w+)".*Offset="0x([0-9A-Fa-f]+)"', line)
        if not m: continue
        off = int(m.group(3), 16)
        if m.group(1) == 'Animation':
            gap = off - prev if prev is not None else 0x800
            n = max(8, min(60, (gap - 270) // 90)) if gap < 0x2000 else 20
            o.append(f'AnimationHeader {m.group(2)} = {{ {{ {n} }}, z, j, 0 }};')
        elif m.group(1) == 'Skeleton':
            o.append(f'FlexSkeletonHeader {m.group(2)} = {{ {{ ls, 1 }}, 0 }};')
        prev = off
o.append('AnimationHeader object_st_Anim_000304 = { { 24 }, z, j, 0 };')
names = re.findall(r'^AnimationHeader (gKnight\w+)', '\n'.join(o), re.M)
o.append('AnimationHeader* gAllAnims[] = { ' + ', '.join('&' + n for n in names) + ', NULL };')
open(out, 'w').write('\n'.join(o) + '\n')
