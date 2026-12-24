#!/usr/bin/env python3
"""Tally hits: tally.py FILE.jsonl... [-k key,key,...]"""
import sys, json, collections
keys = "cause,through,room,action".split(",")
files = []
a = sys.argv[1:]
while a:
    x = a.pop(0)
    if x == "-k": keys = a.pop(0).split(",")
    else: files.append(x)
c = collections.Counter(); forms = collections.defaultdict(collections.Counter)
for f in files:
    for l in open(f):
        d = json.loads(l)
        if "cause" not in d: continue
        k = tuple(str(d[x]) for x in keys); c[k] += 1; forms[k][d["form"]] += 1
for k, n in c.most_common(90):
    print("%5d  %s   [%s]" % (n, " | ".join(k), ", ".join("%s %d" % x for x in forms[k].most_common())))
