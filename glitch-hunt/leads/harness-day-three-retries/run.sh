#!/bin/bash
# Build and run every scenario; output in results/hideout.txt and results/postman.txt
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
"$HERE/build.sh" "$@" | grep "^built"
mkdir -p "$HERE/results"
{ echo "# ./run.sh, $(date -u +%F). Real game code in MADE-UP rooms, no game file involved."
  for m in retry finish lost loop void voidin kept nevermet town soar soarout fairy otherdoor pit bombs; do echo "## retry $m"; timeout 120 "$HERE/build/retry" $m; echo; done; } | sed 's/[[:space:]]*$//' > "$HERE/results/hideout.txt"
{ echo "# ./run.sh, $(date -u +%F). Real clock, postman and schedule code; walking, pictures and text not run."; timeout 120 "$HERE/build/postman"; } > "$HERE/results/postman.txt"
grep "^##\|RESULT" "$HERE/results/hideout.txt"; grep "RESULT\|LATEST\|SLOWED" "$HERE/results/postman.txt"
