# Harness: three Epona tricks (c103-0, c103-3, c102-1)

For `../epona-tricks.md`. The game's own code, read from the decomp and compiled unchanged as a 32-bit PC program, moves Link and Epona
through a **made-up field**. There is no game file in it, and nothing was run on a console or emulator.

- `run.sh` builds, runs everything and writes `results.txt` (gcc with 32-bit support and python3, one core, about 1 minute).
- `build/tricks NAME` runs one test: items, teleport, control, exits, damage, moving, reach, fence, park, ranch, stored, extra, plan.
- `harness/tricks.c`: the field, one frame of play, the stick autopilot. `harness/scenarios.inc.c`: the tests.
- `harness/glue.c`, `sim.c`, `sim.h`, `tools/`: stand-ins and generators, started as a copy of `../harness-c022-2`.

Real: frame loop (`z_play.c`), Link, Epona, horse spawning (`z_horse.c`), C and B button rules (`z_parameter.c`), cutscene manager
(`z_eventmgr.c`), collision, pushes and damage, exit floors.
Made up: ground, walls, trench, ramp, fences and exit strips; Epona's skeleton (her seat is fixed 70 units up, the value her own set-up
code assumes); Link's poses (their lengths are real); the ocarina's text window; the attack in `damage`; the camera.

Set by hand, not played: the state after the owl save (B holds the bow, C buttons on, "arrived mounted" set). The code that produces it was read.
A scene change is stopped when it triggers; the arrival is a fresh start with the stored state carried over.
In `fence`, Epona is put 35 to 36 units from the wall; `park` shows that riding along a wall leaves her at 35.0.

Checked on 25 December 2026: two runs give the same `results.txt`. The controls (normal ride, normal dismount, saddle link cut by hand,
nothing stored, normal ride over an exit, attack on Link on foot) all behave normally.
