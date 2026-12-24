#!/bin/bash
# Run every proof. "./run.sh scan" adds the search over stick and button frames (a few seconds more).
cd "$(dirname "$0")"
ulimit -c 0
qemu-mips build/hotwater "$@" || exit 1
qemu-mips build/melt || exit 1
qemu-mips build/racetrack || exit 1
echo "-- her real Update with state 1; a crash is the expected result --"
qemu-mips build/racetrack crash 2>&1; echo "exit code $? (139 = crashed)"
