# Harness for the Milk Bar door trick (c086-0)

Runs the game's own wooden door, door timetable and player code on a PC and feeds it controller input. The findings are in `../milk-bar-door.md`, the raw output is in `results.txt`.

## Run it

    ./build.sh                      # needs gcc -m32 and python3; under a minute, 1 job. First argument: path of the decompilation (only read)
    ./build/door all > results.txt  # every experiment, about 2 seconds, same output every time
    ./build/door demo               # or: timing closing five search window spots order behind height forms hours reload

`build/` is ignored by git. Nothing from the game is copied here: the build reads the decompilation in place and compiles its door timetables with its own tool (`schc.py`).

## Files

- `door.c`: the made-up town, the frame log and the experiments
- `glue.c`, `sim.c`, `sim.h`, `tools/`: started as copies of `../harness-c148-1` (which came from `glitch-hunt/machine/sandbox`), then changed: text box closing by the game's own
  functions, the game's own overlay loader, a made-up walk through doors
- `results.txt`: saved output

## Real and made up

- Real, unchanged: `z_en_door.c`, its schedule scripts, `z_schedule.c`, `z_player.c`, `z_player_lib.c`, `z_actor.c`, `z_bgcheck.c`, `z_eventmgr.c`, `z_skelanime.c`, `loadfragment2.c` and the support files listed in `build.sh`.
  Five single functions are cut out of their files at build time, unchanged: `Message_GetState`, `Message_ShouldAdvance`, `Message_CloseTextbox`, `Play_InCsMode`, `Environment_UpdateTime`. Player animation lengths are the real ones.
- Made up: where the seven doors stand and their order in the list, walls, floors and roofs, a fixed camera behind Link as he faces the bar, the text box itself (types for 8 frames, then waits), the doors' own
  animations (80 frames), the overlay file in the `reload` test, and the walk through a door (60 units forward, spread over the real animation length).
- The poses are stand-ins, so Link is about 12 units up on the first frame of the door animation. Ignore that number.
- Everything else the linker wanted is an empty stub (`build/stubs.c`, made by `tools/autostub.py`): sound, effects, most of the interface.
- "Link is placed by the harness" in the output means his position was written, not walked to. The `demo` runs use the controller only.

## Checked

- `demo`: control (flag clear): A far from every door does nothing. Three controller-only runs of the trick (A + mask, shield + Deku Stick, shield + sword) end in the Inn's upper door from 2,150 to 2,760 units away, exit taken on frame 1.
- `spots`: 100 places and facings at the bar door. Normal talk: pulled in 100 of 100. A + mask on the same frame: free 100 of 100. Shield + Deku Stick: free 100 of 100 for each offset from -4 to +1, 0 of 100 at -5 and +2. Sword: -1 to +1.
- `search`: 22,968 short input sequences after a normal talk. Every way out that works from more than one moment needs R held first and then a change of the item in hand.
- `order`: the last fitting door in the scene's list wins. `behind`, `height`: closed doors open from behind but Link ends in front of them; he keeps his height unless he is less than 50 units below the floor there (tried 40 and 80).
- `hours`: what each of the seven doors answers, every 10 minutes for three days, with and without the mask or the Room Key.
- `reload`: with the game's own loader, a flag in the zero-initialised part survives more doors in the same scene and is 0 again in the next scene.
- A clean rebuild gives the same `results.txt`, byte for byte.

## Not done

- No console, no emulator, no real scene data. The real door order, positions, heights and the length of the walk are unknown.
- The change of day at 06:00 (which reloads the town) and falling out of the world after a door were only read.
- For Goron, Zora and Deku the flag was written by the harness: they cannot set it themselves.
- Fierce Deity was left out.
