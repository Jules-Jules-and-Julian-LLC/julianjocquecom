#!/bin/bash
# Build and run every scenario; output in results/run.txt
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
"$HERE/build.sh" "$@" | tail -1
mkdir -p "$HERE/results"
{
  echo "# ./run.sh, $(date -u +%F). Real game code in a MADE-UP scene, no game file involved."
  for m in control repair "grotto 0" "grotto 3" "around 0" transparent twohalls bigroom latency; do echo; echo "## twice $m"; timeout 120 "$HERE/build/twice" $m; done
} | sed 's/[[:space:]]*$//' > "$HERE/results/run.txt"
grep -A0 "^##\|RESULT" "$HERE/results/run.txt"
