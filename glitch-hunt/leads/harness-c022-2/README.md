# Harness for lead c022-2: Epona's head pushes Link several times over

It runs the game's own frame loop (`Play_Main`) natively and counts how often Epona's head sphere is in the push list
when the push is finally applied. The write-up a runner should read is `../c022-2.md`.

## Run it

```
./build.sh            # needs gcc-multilib and python3; about 15 seconds, 2 jobs
./build/horse table   # every trigger, side by side
./build/horse         # lists the other scenarios
SAN=1 ./build.sh      # the same with AddressSanitizer, in build-san/ (about 30 seconds)
```

| file | what it is |
| --- | --- |
| `harness/horse.c` | the scenarios (written for this lead) |
| `harness/glue.c` | stand-ins for OS, camera, textures and similar; no game logic |
| `harness/sim.c`, `sim.h`, `tools/` | copied from `../../machine/sandbox` on 2026-12-24, then `gen_assets.py` and `autostub.py` lightly edited |
| `build.sh` | compiles the decomp files unchanged from `/home/user/zeldaret/mm` |
| `results.txt` | saved output of every scenario |

## Real and made up

**Real, compiled unchanged:** frame loop, pause menu open/close logic, black bars, freeze on an enemy's death, Epona,
Link, collision lists and pushes, wall and floor checks, and the powder keg boulder.

**Made up:**
- Epona's skeleton. It comes from the ROM, so her head is one joint placed 45 units forward and 45 up.
- Link's body height (45), the flat room, the wall and the hole.
- The camera is not run. The harness asks for the black bar sizes that `z_camera.c` asks for.
- The enemy is not simulated. The harness calls the game's own `Enemy_StartFinishingBlow` at the point where enemies update.
- In `nod`, the head's movement. The real idle animation is in the ROM.
- The menu's picture is not drawn, and loading takes no time.

## Verified (2026-12-24)

- Copies applied in one frame: 1 normally, 5 after an enemy's death, 3 for one menu visit, 5 with black bars at 26 or 27,
  6 with bars at 32, 9 for an enemy's death plus a menu visit with bars at 27.
- Back-to-back menu visits give 1 + 2 per visit, up to 47 copies, where the 50-entry list is full.
- START one frame late each time never gives more than 3 copies, even over 20 visits.
- A wall stops Link; a 120-unit hole does not; the boulder is passed with 8 visits and not with 7.
- `../c022-2.plan.json` replayed as fixed frame counts (`plan`) also passes the boulder.
- AddressSanitizer: 0 reports in `base`, `blow`, `pause 27`, `table`, `wall 8`, `gap 9`, `boulder 8`, `late 20` and `nod 3`,
  with the same output as the normal build.

## Not done

- Nothing was run on a ROM, an emulator or a console.
- Where Epona's head really is during her idle animation, and so how far it can overlap Link.
- How long the menu's closing frame lasts on a console.
