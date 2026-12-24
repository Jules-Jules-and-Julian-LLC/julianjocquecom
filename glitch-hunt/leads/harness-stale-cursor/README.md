# harness-stale-cursor

Runs the game's real code (from /home/user/zeldaret/mm, US version) on this computer to test the findings in `../stale-cursor.md`. No ROM, no game data. Every save state used is made up.

## Run it

```
./build.sh && ./build/stale               # pause menu, saves, fairies: 56 checks, 0 failed
./window/build.sh && ./window/build/window # Kotake and Curiosity Shop: frame sweep
./window/build/letter                      # Postman and Madame Aroma message scripts
```

Both builds take a few seconds and need `gcc -m32`. Outputs of the last run are in `results/`. `build/` folders are git-ignored.

## What is here

| Path | What it is |
|---|---|
| `harness/scenarios.inc.c` | 16 scenarios for the pause-menu bug. `harness/stale.c` is the driver |
| `harness/stubs.c`, `harness/harness.h`, `tools/` | Copied from `../../machine/native-items` |
| `window/window.c` | Whole real `z_player.c` with the two shops, pressing one button on each of 10 frames |
| `window/letter.c` | Real message scripts of the Postman and Madame Aroma |
| `window/host.c`, `window/tools/`, build recipe | Copied from `../harness-c144-0` |

## Verified

- Stale item: works on 1 of 24 tested frames; reaches slots 0 to 5 and 18 to 23 only; survives 1200 frames; wiped by a scene load.
- Shop gap: frame 4 after the last A press, for a C press or START; frames 4 and 5 with R held; never B. Same in both shops.
- Letter: the Postman ignores a phantom letter. Madame Aroma gives the Chateau bottle for one.

## Stand-ins to keep in mind

- The menu background is prerendered instantly, so count from the first frame the cursor can move.
- `window`: flat floor, made-up camera cutscene, a small text-box model with the real 4-frame closing time. While paused, the program writes the new C item directly.
- `letter`: the camera callback always says "ready", and A is always pressed.
- Functions not under test are automatic stubs that return 0. `./window/build/window v` lists the ones that were called.

## Not done

Nothing was tried in the real game. The letter variant ran in pieces, not end to end. Only US code was built.
