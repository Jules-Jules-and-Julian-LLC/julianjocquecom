#!/bin/bash
cd /home/user/julianjocquecom/glitch-hunt
tools/keep.sh; python3 tools/extract_raw.py; tools/progress.sh ${1:-0} | cut -c1-${2:-230}
echo -n "VERIFY "; python3 tools/next_verify.py
echo -n "TRIAGE "; python3 tools/next_triage.py 4 8
python3 tools/next_dive.py 5 2>&1 | cut -c1-170
python3 tools/page.py; date -u +%H:%M
