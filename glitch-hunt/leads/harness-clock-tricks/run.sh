#!/bin/bash
# ./run.sh            build, run every scenario, save results/*.txt (about 1 minute)
# ./run.sh SCENARIO   build and run one; on a crash show where
cd "$(dirname "$0")"; ./build.sh 2>&1 | grep -v "^empty" | grep -E "error|FAILED|built|undefined|multiple" | head -12
if [ $# -eq 0 ]; then mkdir -p results; for s in dawn dawn-control double-time box buttons jinx; do timeout 300 ./build/clock $s > results/$s.txt; echo "$s: exit $?"; done; exit; fi
timeout 300 ./build/clock "$@"; rc=$?; [ $rc -ne 0 ] && echo "rc=$rc" && gdb -batch -ex run -ex bt --args ./build/clock "$@" 2>&1 | grep -E "^#" | head -9
