#!/bin/bash
# Progress of the audit workflows: audit results seen per run, verified files written.
W=/root/.claude/projects/-home-user-julianjocquecom/aaba5e25-ea16-5f49-943e-0ee43650224c/subagents/workflows
for d in $(ls -t $W | grep "^wf_" | head -14 | tr "\n" " "); do
  printf "%s results=%s  " "${d:3:4}" "$(grep -c '"type":"result"' $W/$d/journal.jsonl 2>/dev/null)"
done; echo
python3 /home/user/julianjocquecom/glitch-hunt/tools/collect.py ${1:-0}
