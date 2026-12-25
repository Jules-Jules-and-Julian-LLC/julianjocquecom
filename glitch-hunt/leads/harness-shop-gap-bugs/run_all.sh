#!/bin/bash
# Rebuild every file in results/ (about half a minute).
cd "$(dirname "$0")"; mkdir -p results; X=./build/shopgap
$X mode=1 seeds=1000 > results/1-how-long.txt; $X mode=2 seeds=200 > results/2-talk-speed.txt; $X mode=3 seeds=200 > results/3-what-link-does.txt
$X mode=4 > results/4-leftover-button.txt; $X mode=5 > results/5-one-frame.txt
{ echo "One run told frame by frame (made-up room). act 0: do nothing; act 1: press the emptied fish bottle's C button; act 2: START and move the sold bottle."
  for w in 1 0; do for a in 0 1 2; do echo "--- who=$w act=$a"; $X who=$w thing=1 act=$a delay=20 v=2; done; done; } | grep -v "^   \. " > results/0-one-run.txt
