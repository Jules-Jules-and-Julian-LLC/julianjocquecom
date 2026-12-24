# harness-c008-0

Shows, with the game's own code on a PC, that a frame with more than 2048 translucent draw commands is never sent to the graphics chip
and that the game then stops waiting. The write-up is `../c008-0.md`.

    ./build.sh [MM_DIR]   # default /home/user/zeldaret/mm, read-only; about 70 s; needs gcc-multilib and python3; at most 2 jobs
    ./run_tests.sh        # every number quoted in the write-up, with checks; about 3 s

Single runs: `build/c008 chain n=3 floor=14 snow=1 v=1` prints one line per game update. Scenarios: `throttle`, `burst`, `bombs`,
`chain`, `stream`, `goht`, `fireworks`; options are parsed at the end of `scenarios.inc`. `v=2` also lists the stand-ins that were called.

Files
- `real_files.txt`: the decomp files compiled unchanged (graphics loop, scheduler, actors, collision, effects, bombs, fireworks, snow, rain).
- `harness.c`: virtual clock, message queues, video interrupt, graphics chip timing, flat floor, camera, start-up. Not game code.
- `scenarios.inc`: the test setups. Link is a placeholder; bombs are placed by the test.
- `tools/gen_limbs.py`, `tools/autostub.py`: constants from the asset XML, and stand-ins for everything not compiled.

Verified
- 2048 commands: frame sent. 2049: frame dropped and the update returns after its CPU cost instead of 50 ms.
- Three normally fused bombs set off by a Blast Mask bomb: 5 updates dropped on floor types 4 and 14 (most commands: 2138), 0 on type 0.
- The chain works at 95 units from the mask blast and not at 110.

Not done
- No ROM data: real floors, scenes, Link's own code and console timing are not covered. CPU cost (20 ms) and chip time (30 ms) are assumptions.
- `Play_GetScreenPos` is retyped in `harness.c` because `z_play.c` is not compiled.
- Not run under AddressSanitizer. The overflow stays inside one big struct, so it would not be reported anyway.
