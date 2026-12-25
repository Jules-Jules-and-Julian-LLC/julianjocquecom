#!/bin/bash
# Writes every number quoted in ../boss-and-spider.md to results-*.txt. About 15 seconds.
set -e; cd "$(dirname "$0")"
{ ./build/rig knights 60; echo; ./build/rig arrows; for p in 50 200; do echo; echo "=== all guard animations at $p% of the estimated length ==="; ./build/rig knights 60 $p; done; } > results-guards.txt
{ ./build/rig spider; echo; echo "== staying in contact while he spins (one pound, then keep touching him); radius and hearts lost =="; ./build/rig touch; } > results-spider.txt
./build/rig walls > results-walls.txt
