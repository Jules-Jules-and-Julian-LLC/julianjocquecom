#!/usr/bin/env python3
"""Print one audit chunk's files. Usage: assignment.py c012"""
import json, os, sys
c = {x["id"]: x for x in json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "chunks.json")))}[sys.argv[1]]
for f in c["files"]:
    if f["start"] == 1 and f["end"] == f["total"]:
        print(f"- {f['path']} (all {f['total']} lines)")
    else:
        print(f"- {f['path']} lines {f['start']}-{f['end']} of {f['total']} (other agents cover the rest; grep the rest when you need a definition)")
