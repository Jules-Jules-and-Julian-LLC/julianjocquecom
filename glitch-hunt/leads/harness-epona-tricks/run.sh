#!/bin/bash
# builds, runs every test and saves the output (about 1 minute the first time, one core)
set -e
cd "$(dirname "$0")"; ./build.sh > build.log 2>&1 || { tail build.log; exit 1; }; rm -f build.log
build/tricks all > results.txt; wc -l results.txt
