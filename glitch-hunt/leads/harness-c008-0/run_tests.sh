#!/bin/bash
# Runs every measurement quoted in ../c008-0.md and checks the ones that must hold. Build first: ./build.sh
cd "$(dirname "$0")/build" || exit 1
fail=0
run() { # label | expected dropped updates (or -) | arguments
  local out n; out=$(timeout 100 ./c008 $3 | grep '^updates'); n=$(sed -E 's/.*not submitted ([0-9]+).*/\1/' <<<"$out")
  printf '%-66s %s' "$1" "$(sed -E 's/^updates [0-9]+ +//; s/ +max opaque pool [0-9]+ of 13184//; s/ +submitted: mean [0-9.]+ ms each//; s/ +mean [0-9.]+ ms each//; s/gained -0/gained 0/; s/ +RCP tasks.*//' <<<"$out")"
  if [ "$2" != - ]; then if [ "$n" = "$2" ]; then printf '  [ok]'; else printf '  [EXPECTED %s]' "$2"; fail=1; fi; fi; echo
}
echo "== 1. the rule itself: extra translucent commands on updates 20-59 (18 more are always there)"
run "2030 extra = exactly 2048 in the buffer" 0 "throttle n=2030 frames=80"
run "2031 extra = 2049, one too many" 40 "throttle n=2031 frames=80"
echo "== 2. real bombs on a sand/snow floor, almost empty scene"
run "3 dropped bombs + Blast Mask, floor type 4 (sand)" 5 "chain n=3 floor=4 frames=110"
run "3 dropped bombs + Blast Mask, floor type 14 (snow)" 5 "chain n=3 floor=14 frames=110"
run "same on an ordinary floor (type 0)" 0 "chain n=3 floor=0 frames=110"
echo "== 3. falling snow (real Object_Kankyo, 128 flakes), floor type 14"
for r in 30 45 60; do
run "3 bombs + Blast Mask, RDP busy $r ms per frame" - "chain n=3 snow=1 floor=14 rdp=$r frames=120"
run "2 bombs + Blast Mask, RDP busy $r ms per frame" - "chain n=2 snow=1 floor=14 rdp=$r frames=120"
run "3 bombs, no mask,     RDP busy $r ms per frame" - "chain n=3 mask=0 snow=1 floor=14 rdp=$r frames=140"
done
echo "== 4. Song of Storms rain (real Environment_DrawRain), floor type 4"
run "3 bombs + Blast Mask" - "chain n=3 rain=1 floor=4 frames=120"
run "2 bombs + Blast Mask" - "chain n=2 rain=1 floor=4 frames=120"
run "3 bombs, no mask" - "chain n=3 mask=0 rain=1 floor=4 frames=140"
echo "== 5. final-night fireworks (real En_Hanabi)"
run "3 bombs + Blast Mask, ordinary floor" - "chain n=3 hanabi=1 start=305 mask=350 floor=0 frames=420"
run "2 bombs + Blast Mask, ordinary floor" - "chain n=2 hanabi=1 start=305 mask=350 floor=0 frames=420"
run "2 bombs + Blast Mask, snow or sand" - "chain n=2 hanabi=1 start=305 mask=350 floor=14 frames=420"
run "1 bomb + Blast Mask, snow or sand" - "chain n=1 hanabi=1 start=305 mask=350 floor=14 frames=420"
echo "== 6. how close the bombs must be (distance from the Blast Mask blast), a bomb every 20 updates"
run "95 units" 8 "chain n=3 gap=20 mask=62 spread=95 snow=1 floor=14 frames=130"
run "110 units (no chain)" 0 "chain n=3 gap=20 mask=62 spread=110 snow=1 floor=14 frames=130"
echo "== 7. ocarina pulled out during the overflow and held 60 updates, falling snow"
run "3 bombs + Blast Mask" - "chain n=3 snow=1 floor=14 hold=ocarina holdat=55 holdlen=60 frames=160"
echo "== 8. Goht's six death-scene kegs (Goht himself not drawn), floor type 14 and falling snow assumed"
run "nothing added by the player" - "goht floor=14 snow=1 frames=90"
echo "== 9. a steady stream of 20 bombs, kept 260 units apart so they do not chain, game's limit of 3 at once applied"
run "fireworks, snow or sand, a bomb every 20 updates" - "stream n=20 gap=20 spread=150 hanabi=1 floor=14 start=305 frames=1000"
run "fireworks, snow or sand, a bomb every 25 updates" - "stream n=20 gap=25 spread=150 hanabi=1 floor=14 start=305 frames=1000"
run "same with an update costing 35 ms of CPU" - "stream n=20 gap=20 spread=150 hanabi=1 floor=14 start=305 frames=1000 cpu=35"
run "fireworks, ordinary floor" 0 "stream n=20 gap=20 spread=150 hanabi=1 floor=0 start=305 frames=1000"
run "falling snow only, floor type 14" 0 "stream n=20 gap=20 spread=150 snow=1 floor=14 start=20 frames=700"
[ $fail = 0 ] && echo "all checks passed" || { echo "SOME CHECKS FAILED"; exit 1; }
