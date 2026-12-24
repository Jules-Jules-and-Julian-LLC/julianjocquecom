#!/bin/bash
# Re-runs every experiment quoted in ../c148-1.md and writes results.txt. Needs ./build.sh first. One core, about 5 seconds.
cd "$(dirname "$0")"; B=./build/zog; S="water=9999 turn=1 aim=180 tail=1100"; C="dir=132 side=130 $S log=0"
R() { $B "$@" | grep RESULT | cut -c8-; }
{
echo "Everything below is the game's own code on a SYNTHETIC beach. Frames are game updates (20 per second)."
echo; echo "== 1. Normal play: push him all the way, watch the scene"; R dir=132 water=9999 push=2 tail=1100 log=0
echo; echo "== 2. Path of 12 points: the 'next' counter runs +1 per frame while Link, holding him, faces the sea; then the drop"
$B dir=110 side=90 $S away=40 pts=12 log=1 | grep -E "CARRY|after|RESULT|path points" | awk '/RESULT|path points/ || ($1>=331 && $1<=344)' | sed -E 's/ +anim[0-9].*cs=/ cs=/' | cut -c1-235
echo; echo "== 3. Frames spent facing the sea before the drop, path of 8 points"; for a in 0 10 16 18 20 21 22 23 24 26 30; do echo -n "away=$a: "; R $C pts=8 away=$a; done
echo; echo "== 4. Same, path of 5 points"; for a in 0 10 16 18 20 21 22 24 30; do echo -n "away=$a: "; R $C pts=5 away=$a; done
echo; echo "== 5. The stuck state over 40 s (path of 5 points, away=24)"; $B dir=132 side=130 $S away=24 log=1 | grep -E "^ *[0-9]+ (after|final)" | awk 'NR%4==1' | cut -c1-250
echo; echo "== 6. Same with an ashore cutscene of fixed length (300 frames) instead of open-ended: Link gets control back, Mikau still walks on the spot"; $B dir=132 side=130 $S away=24 cslen=300 log=0 | tail -2 | cut -c1-250
echo; echo "== 7. Height of the last path point above the sea"; for s in 60 50 45 40 38 36 34 30; do echo -n "$((80-s)) above: "; R $C away=24 sea=$s; done
echo; echo "== 8. Speed: shove while holding him, stick untouched, by how far the hands are in front of Link; and plain running"
for f in 0 5 10 20 30; do echo -n "hands $f forward "; $B $C turn=0 away=10 fwd=$f | grep "while holding"; done; $B $C away=0 run=1 | grep YARD
echo; echo "== 9. Lifting from the sea side (behind him), by beach slope"; for l in 0.05 0.08 0.1 0.15; do echo -n "slope $l: "; R dir=132 side=0 slope=$l $S log=0 away=16; done
echo; echo "== 10. Other beach headings, lifted from his side"; for d in 90 110 150 170; do echo -n "heading $d: "; R dir=$d side=90 $S log=0 away=24; done
echo; echo "== 11. Lifting from the shore side (in front of him): A talks instead"; for x in 170 180; do echo -n "side=$x: "; R dir=132 side=$x $S log=0 away=24; done
echo; echo "== 12. Thrown instead of dropped (stick held), and A instead of B"; echo -n "throw: "; R $C keep=1 away=24; echo -n "A: "; R $C btn=A away=24
echo; echo "== 13. Where to stand when lifting (path heading 132; 0 = behind him, + = his left, 180 = in front), away=24"; for x in -65 -45 0 45 70 80 90 100 110 120 130 140; do echo -n "side=$x: "; R dir=132 side=$x $S log=0 away=24; done
echo; echo "== 14. Other beach slopes and hand positions, lifted from his left (side=110), away=24"; for l in 0.05 0.08 0.1 0.2 0.3; do echo -n "slope $l: "; R dir=132 side=110 slope=$l water=9999 turn=1 aim=180 tail=2400 log=0 away=24; done
for f in -5 0 10 20 30; do echo -n "hands $f forward: "; R dir=132 side=110 $S log=0 away=24 fwd=$f; done
echo; echo "== 15. Control: same run, but the draw step is not allowed to overwrite his direction (keepyaw=1)"; R dir=132 side=110 $S log=0 away=24 keepyaw=1; echo -n "and with the overwrite: "; R dir=132 side=110 $S log=0 away=24
echo; echo "== 16. The gentle version: run up the beach with him (stick 30 degrees off straight inland) for N frames, then drop"; for a in 16 18 20 22 24 26 28 30 32 34; do echo -n "N=$a: "; R dir=132 side=110 water=9999 turn=1 aim=-30 tail=1200 log=0 away=$a; done
echo; echo "== 17. The same run, frame by frame"; $B dir=132 side=110 water=9999 turn=1 aim=-30 tail=60 log=1 away=30 | grep -E "CARRY|after" | sed -E 's/ +anim[0-9].*cs=/ cs=/' | awk '{print} /after/ && ++n==2 {exit}' | cut -c1-235
echo; echo "== 18. Water box that stops short of the last path point (heading 90): distance from the end of the path to the edge of the water box"; for w in 100 -50 -150; do echo -n "edge at $w: "; R dir=90 side=90 water=$w turn=1 aim=180 tail=600 log=0 away=24; done
echo; echo "== 19. 648 runs (3 headings, 6 places to lift from, 3 stick directions, 6 hold times, 5 or 8 points): had the path run out when Mikau landed (done=1), and how it ended"
for d in 110 132 150; do for sd in 80 90 100 110 120 130; do for ai in 180 -30 60; do for aw in 16 20 22 24 28 32; do for n in 5 8; do
  $B dir=$d water=9999 side=$sd turn=1 aim=$ai pts=$n tail=1300 log=1 away=$aw | awk '/ashore=1/ && !f {f=1; match($0,/done=[01]/); d=substr($0,RSTART,6)} /RESULT/ {v=$0; sub(/.* : /,"",v); if (!f) d="never landed"; if ($0 ~ /lift failed/) v="lift failed"; print d " | " v}'
done; done; done; done; done | sort | uniq -c
} > results.txt
wc -c results.txt
