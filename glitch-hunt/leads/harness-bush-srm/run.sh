#!/bin/bash
# Build and run everything; output in results/run.txt (about 1 minute after the first build)
set -e
export LC_ALL=C
HERE=$(cd "$(dirname "$0")" && pwd)
"$HERE/build.sh" "$@" | tail -1
mkdir -p "$HERE/results"
{
  echo "# ./run.sh, $(date -u +%F). Real game code in a MADE-UP scene, no game file involved."
  for m in basic load bush forward bow belt black return sunset after; do echo; echo "## bush $m"; timeout 300 "$HERE/build/bush" $m; done
  echo; echo "## find_bushes.py --selftest"; python3 "$HERE/tools/find_bushes.py" --selftest
} | sed 's/[[:space:]]*$//' > "$HERE/results/run.txt"
wc -l "$HERE/results/run.txt"
