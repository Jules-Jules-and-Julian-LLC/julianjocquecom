# Harness for c074-0 (magic arrow deletes what took its glow's place)

The game's own code (US decomp, read-only) compiled for a PC: arrow, Fire and Ice glow, player, magic, collision, actor lists, room change, loading plane,
sliding door, chest, switch, bomb, and the real memory allocator with the console's block sizes. No game file is used. Rooms, models and animations are stand-ins.

    ./build.sh [MM_DIR]        # gcc-multilib and python3, 2 jobs, about 20 seconds
    ./build/arrow proof        # deletion of five real actors, and the controls
    ./build/arrow windows      # which frames work: straight shot, bounced shot
    ./build/arrow aim          # aim angle against water depth
    ./build/arrow frozen       # arrow hanging during a forced scene
    ./build/arrow door         # real sliding door behind Link, stick and buttons
    ./build/arrow held         # second arrow on the string, up to a full run with stick and buttons (d5)
    ./build/arrow walk         # run through a loading plane, stick and buttons; clear flag; water per room
    ./build/second_arrow SCENE.txt FROM TO 264|164 0|1   # odds in a scene list of ../../machine/heap/data/scenes
    SAN=1 ./build.sh           # same with AddressSanitizer (build-san/); ./dbg.sh ARGS prints the stack of a crash

| Path | What it is |
|---|---|
| `harness/arrow.c` | the scenarios |
| `harness/sim.c`, `sim.h`, `glue.c` | frame loop, room builder, stand-ins; started as a copy of `../harness-c022-2` |
| `tools/` | generators for stand-in assets and overlay sizes; `second_arrow.c` (state walk adapted from `machine/heap/src/holes.c`) |
| `results/` | saved output of every command above |

**Verified (2026-12-25):** all commands run; `proof`, `held`, `walk`, `door` give identical output with AddressSanitizer and no errors; native actor sizes match the console sizes
(the build would print SIZE MISMATCH); every deletion has a control run in which the arrow forgets the glow and the actor survives.

**Stand-ins to keep in mind:** the arrow on the string is placed 44 units up and 20 ahead of Link instead of at his hand; the camera always allows aiming; everything counts as on screen; actors
whose code is not compiled in (guard, pot, item, enemy) have the right size and category but do nothing; the time a room needs to load is a setting.

**Not done:** no real room geometry, no knob door (`En_Door`), no test of program code landing on the spot, no console or emulator run.
