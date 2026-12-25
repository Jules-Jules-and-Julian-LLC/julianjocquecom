#!/usr/bin/env python3
"""Shorten the table printed by harness/a_race.c: lines that differ only in the starting conditions are merged.
usage: race_digest.py race_out.txt
cs = the area has a day-change scene, oc = Link owns the Ocarina of Time, inv = slowed clock. Offsets are game frames (20 per second) between
the first event's scene change starting and the second event; the first event alone leaves the scene 22 frames after it starts."""
import re, sys, collections
pat = re.compile(r'^(PAIR|BASE) (.+?) day(\d) cs(\d) oc(\d) inv(\d)(?: \+ |: )(.*)$')
groups, other = collections.OrderedDict(), []
for line in open(sys.argv[1]):
    m = pat.match(line)
    if m: groups.setdefault((m[1], m[2], re.sub(r' time \w+', '', m[7])), []).append(tuple(int(x) for x in m.groups()[2:6]))
    elif line.strip(): other.append(line.rstrip())
def cond(l):
    sets = [sorted({t[i] for t in l}) for i in range(4)]; n = 1
    for s in sets: n *= len(s)
    if n == len(l): return ', '.join('%s %s' % (a, '/'.join(map(str, s))) for a, s in zip(('day', 'cs', 'oc', 'inv'), sets))
    return ' '.join('d%dc%do%di%d' % t for t in l)
print(__doc__.split('usage:')[0].strip() + ' ' + __doc__.split('race_out.txt\n')[1].strip()); print()
for (k, first, rest), l in groups.items(): print('%s %s | %s | when %s' % (k, first, rest, cond(l)))
print('\n%d lines merged into %d' % (sum(map(len, groups.values())), len(groups)))
for o in other: print(o)
