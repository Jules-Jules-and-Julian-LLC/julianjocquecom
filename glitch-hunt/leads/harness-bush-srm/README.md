# Harness: lifting a bush while its room unloads

For `leads/bush-srm.md` (lead c152-0). The game's own code, read from the decomp, unmodified, compiled as a 32-bit PC program. The scene is **made up**; no game file is used.

- `build.sh [MM_DIR]` builds `build/bush` (gcc-multilib, python3, one core); `run.sh` builds, runs everything and writes `results/run.txt`.
- `harness/bush.c`: made-up scene, stand-in cartridge, one frame of the game loop, the runs. `harness/glue.c`, `harness/sim.h`, `tools/gen_*`, `tools/autostub.py`: copies from `../harness-room-loads-twice`.
- `harness/list0.inc`, `list1.inc`: actor numbers of Ikana Graveyard from `../../machine/heap/data/scenes` (Project Oceanside), used by the run `after` only.
- `tools/find_bushes.py YOUR_FILE.z64`: lists real bushes close enough to a plane. Only its `--selftest` (three made-up scenes) has run.

Real: Link, `Obj_Grass`, `Obj_Grass_Carry`, `Obj_Grass_Unit`, `En_Holl`, rooms, scene headers, actor lists, collision, the actor heap and the draw step that moves what Link holds.
Made up: floor, positions, load time (a setting), camera, hand position, "everything with a draw function is on screen", animation poses (their lengths are real).
`Obj_Grass_Unit`'s global variables are reset by hand when its code is loaded, as loading it from the cartridge would do.

| run | what it answers |
|---|---|
| `basic` | the recipe frame by frame, and three controls |
| `load`, `bush`, `forward`, `return` | which frames work, by load time and by where the bush stands |
| `bow`, `belt`, `black`, `sunset` | item in hand plus R, moving floor, black opening, half-day change (with a check that the test can fail) |
| `after` | what the memory holds, what carrying and throwing change |
| `one K LOAD Z0 B BOW R BELT TALK FWD TYPE` | a single run |

Checked 25 December 2026: two runs of `run.sh` gave the same file; actor sizes match the console's. Not done: holes, doors, streams, any real room, any console or emulator.
