#!/bin/bash
# Builds the rig, runs every scenario and writes results/run.txt (a few seconds).
cd "$(dirname "$0")" && ./build.sh "$@" | tail -1 || exit 1
F=./build/flip
{ echo "Made-up room, real game code. Units are game units; 20 frames = 1 second. Frame 0 = C-left let go."
  echo; echo "##### normal: shoot at the door and wait"; $F normal
  echo; echo "##### the trick: R on frame 2, A on frame 4, then back in"; $F story 2 4
  echo; echo "##### control: same buttons, but the saved flag is held back until the shaking starts"; $F story 2 4 1
  echo; echo "##### aim: where the switch above the door can be hit from"; $F aim
  echo; echo "##### grid: R (row) and A (column), switch above the door. D = door opens and the flag stays flipped, d = door opens, no flip, . = no door"; $F grid 45 -90 0 76 16
  echo; echo "##### same with B instead of R"; $F grid 45 -90 0 76 16384
  echo; echo "##### windows with the block at rest, moving, falling"; $F windows
  echo; echo "##### the easy aim: back to the door, far switch"; $F far
  echo; echo "##### what the flipped room is like"; $F inside
  echo; echo "##### can it lock up?"; $F lockup
  echo; echo "##### one locked run: the next room takes 30 frames to load"; $F slow 0 30
} > results/run.txt 2>&1
wc -c results/run.txt
