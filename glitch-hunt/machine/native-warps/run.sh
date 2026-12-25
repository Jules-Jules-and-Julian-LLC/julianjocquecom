#!/bin/bash
# Runs the harnesses that build.sh made and refreshes results/. One core. Usage: ./run.sh [MM_DIR]   (NW_N, NW_F: see README.md)
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd); B=$HERE/build; R=$HERE/results
export ASAN_OPTIONS=halt_on_error=0:detect_leaks=0 NW_N=${NW_N:-20000} NW_F=${NW_F:-1000}
cd $MM   # so sanitizer reports print paths relative to the decomp root
go() { local out=$1; shift; local t=$SECONDS; "$@" > $out 2>&1; echo "$(basename $out): exit $?, $((SECONDS-t)) s, $(grep -cE 'runtime error|AddressSanitizer' $out) sanitizer lines, $(grep -c . $out) lines"; }
go $R/cross_file_run.txt $B/b_cross
go $R/death_run.txt $B/a_race -d
go $R/clock_run.txt $B/a_race -c
go $B/race_out.txt $B/a_race
python3 $HERE/tools/race_digest.py $B/race_out.txt > $R/race_run.txt
cp $B/summary.json $R/entrance_summary.json
go $R/b_sram_run.txt $B/b_sram
