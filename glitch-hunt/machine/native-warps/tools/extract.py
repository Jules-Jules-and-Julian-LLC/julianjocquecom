#!/usr/bin/env python3
"""Cut a line range out of a decomp source file at build time (nothing is copied into the repo).
usage: extract.py FILE START_REGEX END_REGEX [AFTER_REGEX] > out.inc
Emits `#line N "FILE"` first, so compiler and sanitizer messages keep the original file:line.
The range starts at the first line matching START_REGEX found after AFTER_REGEX (if given) and ends at the
first later line matching END_REGEX (inclusive)."""
import re, sys
f, a, b = sys.argv[1], sys.argv[2], sys.argv[3]
after = sys.argv[4] if len(sys.argv) > 4 else None
L = open(f).read().split('\n')
i0 = 0
if after:
    i0 = next(i for i, l in enumerate(L) if re.search(after, l))
s = next(i for i in range(i0, len(L)) if re.search(a, L[i]))
e = next(i for i in range(s, len(L)) if re.search(b, L[i]))
sys.stdout.write('#line %d "%s"\n' % (s + 1, f))
sys.stdout.write('\n'.join(L[s:e + 1]) + '\n')
sys.stderr.write('extract %s:%d-%d\n' % (f, s + 1, e + 1))
