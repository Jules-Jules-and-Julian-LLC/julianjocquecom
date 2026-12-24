#!/bin/bash
# Progress of the audit workflows: audit results seen per run, verified files written.
W=/root/.claude/projects/-home-user-julianjocquecom/aaba5e25-ea16-5f49-943e-0ee43650224c/subagents/workflows
for d in wf_0c9a4157-ce4 wf_0488351f-09e wf_7189ad8a-b68 wf_e97505a4-539 wf_87276178-c3f wf_a774da95-602 wf_52a63838-c90; do
  printf "%s results=%s  " "${d:3:4}" "$(grep -c '"type":"result"' $W/$d/journal.jsonl 2>/dev/null)"
done; echo
python3 /home/user/julianjocquecom/glitch-hunt/tools/collect.py ${1:-0}
