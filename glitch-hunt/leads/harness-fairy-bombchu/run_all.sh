#!/bin/bash
# Runs every experiment quoted in ../fairy-bombchu.md and writes results/run.txt. Build first with ./build.sh. About 20 seconds, one core.
cd "$(dirname "$0")"; F=build/fairy; mkdir -p results
say() { echo; echo "## $1"; shift; for a in "$@"; do echo "\$ fairy $a"; timeout 120 $F $a; done; }
{
echo "# Real game code in a MADE-UP square (see README.md). 20 frames = 1 second. No game file, no console."
say "1. Text left open, pot with 10 nuts (hands 52 and 45 above his feet)" "drop=19 tail=40" "drop=19 hand=45 tail=40"
say "2. CONTROL: same, but the pot is empty / there is no pot" "drop=0 tail=30" "pot=0 tail=30"
say "3. CONTROL: same, but the text is closed before the blast / there is no fairy" "drop=19 early=30 tail=30" "drop=19 fairy=0 tail=30"
say "4. Every kind of pot content, text closed 1 second after the blast" "drops=1 hand=52" "drops=1 hand=45"
say "5. Does the hand height matter? Pot with a red rupee" "drop=4 hands=1"
say "6. Hands at 45: when to close the text, red rupee" "drop=4 hand=45 timing=24 tail=60"
say "7. How near must the pot be?" "drop=9 dist=1 tail=5"
say "8. Made-up neighbours in memory (200 lists)" "drop=4 heap=200 fill=40 tail=3" "drop=9 heap=200 fill=40 tail=3" "drop=0 boe=1 heap=200 fill=40 tail=3"
say "9. Put it down with A" "drop=4 after=1" "drop=9 after=1" "drop=0 boe=1 after=1"
say "10. ReDead stare instead of the fairy" "fairy=0 redead=1 pot=0 tail=40" "fairy=0 redead=1 drop=0 boe=1 pot=50 tail=40"
say "11. TWO ROOMS (not Clock Town): walk through an opening with it. rupee; mushroom, not drawn as in the game; mushroom, forced to be drawn (control)" "rooms=1 drop=4 tail=400" "rooms=1 drop=9 tail=400" "rooms=1 drop=9 seen=1 tail=400"
say "12. TWO ROOMS: Boe on screen, Boe not drawn" "rooms=1 drop=0 boe=1 tail=400" "rooms=1 drop=0 boe=1 seen=0 tail=400"
say "13. A larger thing (0x274 bytes) made 5 / 12 / 40 frames after the memory is free, while he is still frozen" "pot=0 late=16 wait=5 close=140 tail=20" "pot=0 late=16 wait=12 close=140 tail=20" "pot=0 late=16 wait=40 close=140 tail=20"
} > results/run.txt 2>&1
wc -c results/run.txt
