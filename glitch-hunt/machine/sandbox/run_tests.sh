#!/bin/bash
# Builds everything and checks that the real code behaves as known. Exit code 0 = all checks passed.
cd "$(dirname "$0")"; [ -x build/validate ] && [ -z "$REBUILD" ] || ./build.sh | tail -4
./build/validate | tee results/validate.txt; exit ${PIPESTATUS[0]}
