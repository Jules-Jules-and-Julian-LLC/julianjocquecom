#!/bin/bash
# build, then run with the given arguments; on a crash show where
cd "$(dirname "$0")"; ./build.sh 2>&1 | grep -v "^empty" | grep -E "error|FAILED|built|undefined|multiple" | head -12
timeout 300 ./build/clock "$@"; rc=$?; [ $rc -ne 0 ] && echo "rc=$rc" && gdb -batch -ex run -ex bt --args ./build/clock "$@" 2>&1 | grep -E "^#" | head -9
