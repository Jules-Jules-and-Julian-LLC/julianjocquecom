#!/usr/bin/env python3
"""Limb-count constants the ROM-extracted asset headers would define, taken from the decomp's asset XML.
usage: gen_limbs.py MM_DIR > limbs.h"""
import glob, re, sys
import xml.etree.ElementTree as ET
seen = set()
for p in sorted(glob.glob(sys.argv[1] + '/assets/xml/**/*.xml', recursive=True)):
    try: root = ET.parse(p).getroot()
    except ET.ParseError: continue
    for f in root.iter('File'):
        limbs = []
        for el in f:
            if el.tag == 'Limb': limbs.append(el.get('EnumName'))
            if el.tag in ('Skeleton', 'LimbTable'):
                if limbs and all(limbs) and el.get('LimbMax'):
                    names = [el.get('LimbNone')] + limbs + [el.get('LimbMax')]
                    for i, n in enumerate(names):
                        if n and n not in seen:
                            seen.add(n); print('#define %s %d' % (n, i))
                limbs = []
