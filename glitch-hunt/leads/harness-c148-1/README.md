# Harness for c148-1: Mikau carried by Link

Runs the game's own Mikau, player, actor, collision and cutscene-manager code on a PC and feeds it controller input.
The findings are in `../c148-1.md`; the raw output is in `results.txt`.

## Run it

    ./build.sh            # needs gcc -m32 and python3; about half a minute, 2 jobs. First argument: path of the decompilation
    ./run_all.sh          # every experiment, writes results.txt; a few seconds, same output every time
    ./build/zog dir=132 water=9999 side=110 turn=1 aim=180 away=24 log=1      # one run, frame by frame
    SAN=1 ./build.sh      # separate build in build-asan/ with AddressSanitizer on Mikau's file

`build/` and `build-asan/` are ignored by git. Nothing from the game is copied here: the build reads the decompilation in place.

Main knobs (`name=value`): `dir` direction of the path in degrees, `slope`, `sea` sea level, `pts` path points, `water` where the water box ends (only with dir=90),
`side` where Link stands to lift (0 behind Mikau, positive on his left, 180 in front), `away` frames he is held before the drop, `aim` where the stick points meanwhile
(0 inland, 180 out to sea), `turn=0` leaves the stick alone, `btn=A`, `keep=1` keeps the stick held to throw, `fwd` and `hand` hand position, `cslen` length of the
ashore scene, `push=2` pushes all the way without lifting, `keepyaw=1` undoes the yaw overwrite (control run), `log`, `tail` frames watched afterwards.

## Files

- `zog.c`: the beach, the path, the draw step, the stick-only autopilot, the log and the verdict at the end of each run
- `glue.c`, `sim.c`, `sim.h`, `tools/`: started as copies of `glitch-hunt/machine/sandbox` on 24 Dec 2026, then changed (real cutscene manager instead of stubs,
  a small text box, sub-camera bookkeeping, Great Bay Coast's collision grid)

## Real and made up

- Real, unchanged source: `z_en_zog.c`, `z_player.c`, `z_player_lib.c`, `z_actor.c`, `z_bgcheck.c`, `z_collision_check.c`, `z_eventmgr.c`, `z_skelanime.c` and the
  maths and support files listed in `build.sh`. Player animation lengths are the real ones, from the decompilation's asset lists.
- Made up: beach, sea level, water box, path points, the scene entry, the camera, where Link's hands are while carrying (52 up, 5 forward unless `hand` or `fwd` is given),
  and the length of Mikau's own animations (stand up 160 frames, walk 48, collapse 61, the rest 20).
- The draw step calls the real `Player_PostLimbDrawGameplay` for both hands. The rest of the drawing code does not run.
- Everything else the linker wanted is an empty stub (`build/stubs.c`, made by `tools/autostub.py`): sound, effects, most of the interface.

## Checked

- 18 small experiments (80 runs) and a sweep of 648 runs. The path counter goes up by one per frame while Link faces away, and Mikau jumps to that point when dropped.
- With only the yaw overwrite undone (section 15) the counter does not move and he stays put.
- In the sweep, Mikau landed with his path used up 374 times and the scene locked all 374 times. He landed with path left 146 times: 145 ended normally, one locked (only 23 units left to walk).
- In the other 128 sweep runs he never landed: 72 times the lift failed, 54 times he was still floating, twice he sank under the beach.
- A normal push finishes as it should: collapse, scene over, Link free again after 873 frames.
- AddressSanitizer on Mikau's file: no reports in the lock-up run.

## Not done

- Nothing was run on a ROM, an emulator or a console.
- Goron, Zora and Deku Link, and carrying him with the Bunny Hood on, were not tried.
- The first talk uses a stand-in text box.
- The reading just past the end of the path (lead c148-3) shows up here only as Mikau's odd final facing. It was not looked into.
