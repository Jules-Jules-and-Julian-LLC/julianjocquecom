# Harness: the rotating room that is left before it turns

For `leads/flipped-room.md` (c056-0). The game's own code (US decomp, read-only) compiled as a 32-bit PC program, in a **made-up room**. No game file.

- `run.sh` builds and runs everything into `results/run.txt` (under a minute, gcc-multilib and python3, one core). `build.sh [MM_DIR]` only builds; `SAN=1` adds AddressSanitizer.
- `harness/flip.c`: the made-up shell, rooms 0 to 2, two sliding doors, aiming by stick. `harness/scenarios.inc.c`: the runs.
- `harness/glue.c`, `sim.c`, `sim.h`, `tools/`: stand-ins and generators, started as a copy of `../harness-c074-0`.

Real: rotating room, its block, sliding door, Link, bow, light arrow and its glow, cutscene manager, room change, actor lists and heap, collision, magic.
Made up: walls, floor, ceiling (`gCeil`), next rooms, load time (`gLoadDelay`, 0), length (-1) and priority (10) of the turning scene, the point where
the arrow leaves the bow, all animations. The door camera is only a counter of 35 updates (`Camera_Special9`, read). For the block-moving runs the rig
places and pushes the block itself.

| Command (`build/flip ...`) | Shows |
|---|---|
| `normal` | shoot and wait |
| `story 2 4` / `story 2 4 1` | the trick, frame by frame / control with the flag held back |
| `grid 45 -90 0 76 16` | which R and A frames win |
| `windows` | block at rest, pushed, falling |
| `far` | far switch, back to the door; the falling-rock room |
| `aim`, `inside`, `lockup`, `slow CAMERA LOAD` | aim limits, the turned room, lock-up table, one slow load |

Verified 25 December 2026: all of `run.sh`; `story`, `inside` and `far` ran without AddressSanitizer errors. Not done: real room shapes, a push by Link
himself, the real camera, the other places listed in the lead, any ROM, console or emulator.
