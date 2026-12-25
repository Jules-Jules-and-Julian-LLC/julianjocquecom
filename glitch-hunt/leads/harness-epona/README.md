# harness-epona: when does Epona jump, and how can she get over a fence she should refuse?

Runs the game's own code for Epona (`z_en_horse.c`), the fence object (`z_bg_umajump.c`), collision (`z_bgcheck.c` and helpers), movement
(`z_actor.c`) and animation (`z_skelanime.c`), compiled unmodified from the decomp in 32 bit. The findings are in `../epona-fences.md`.

## Run
```
./build.sh                       # about 20 seconds, needs gcc with -m32 and python3; output goes to build/ (git-ignored)
build/epona                      # all tests, about 25 seconds; saved output: results.txt
build/epona 11                   # one test (1 to 11)
build/epona selftest build/MADEUP_30GYOSON    # checks the scene reader on a made-up scene; saved output: results-scan-selftest.txt
```
**Once a game file exists** (after the decomp's own extraction step):
```
build/epona scan  extracted/n64-us/baserom/Z2_30GYOSON [grid step, default 40]   # every wall in Great Bay Coast she can be made to jump
build/epona fence extracted/n64-us/baserom/object_umajump                        # height, thickness and marks of the standard fence
```
`scan` works for any scene file; keep the original file name, it selects the scene number. Suspicious walls are listed first: TALL (taller than she
could take on the level), NOTOP (she measured something other than its top), OVER (a "no horses" wall lies in the flight path).

## What is real and what is not
* Real: every decision, speed, collision test and story flag check, called in the game's own update order (`z_actor.c` 2626, 2651, 2743, 2791).
* **Made up:** all ground and fences, and the height curve of both jumps (peaks 50 and 95 units). The curve never influences whether a jump is
  accepted, only whether she gets across. Drawing, sound and memory are stand-ins (`tools/autostub.py`, top of `harness.c`).

## What was verified (numbers in results.txt)
| Test | Result |
|---|---|
| 1 | heights 19-25 / 19-46 / 19-72 for speeds 8.1-12.7 / 12.8-13.7 / 13.9-15; distances 80-159 or 150-229; nothing at 8.0 or exactly 13.8 |
| 2 | under 60 degrees; brakes from 26 degrees when too close; brakes straight on when the landing is 80 lower or marked |
| 3 | fences 3 thick only at 37-59 degrees, 1 or less never |
| 4, 5 | climbing: topless fences read as low; descending: tall fences read as shorter |
| 6 | carrot timing: 50-72 tall needs A pressed 388-920 units out |
| 7 | a marked fence up to 100 behind a legal one: 23/23, but 0/23 when its top is marked (4/23 at 20 units) |
| 8 | without jumping she passes walls under 28 at a walk or trot, under 19 at a gallop |
| 9 | fence object types 4-6: 0/23; type 4 with an object removed at the right moment 23/23; type 6 arriving at 5:30 in a loaded area 23/23, entered at 5:31 0/23 |
| 10 | whole rides for the tricks above, and low jumps without a carrot with the stick fully forward |
| 11 | down a slope at a topless fence just after a carrot: 23/23; level ground 0/23; no carrot 0/23; also beats types 4, 5 and 6 |

## Not done
* No real scene, fence shape or jump curve was available; `scan` and `fence` have only been tried on a made-up file (`fence` not at all).
* `scan` judges her standing still at each spot. In motion her tilt lags one update, which makes trick 1 (test 11) easier than `scan` shows; use a
  finer step below slopes.
* Fence objects placed by the room files are not in `scan`.
* Getting on across a fence, the song's spot and the Gorman Track exceptions were only read, not run.

`build.sh` and `tools/` follow the recipe of `../harness-c014-0`; they are copies so that this folder stands alone.
