# Harness: three clock tricks (c140-1, c036-1, c036-0)

The game's own code, compiled unchanged with `gcc -m32` from the US decompilation, in a **made-up room**. Write-up: `../clock-tricks.md`.
Adapted from `../harness-reward-before-record`.

```
./run.sh             # build, run all scenarios, refresh results/ (under a minute, one core)
./run.sh SCENARIO    # one scenario on the screen
```

| Scenario | What it does |
|---|---|
| `dawn` | dance on night 1, 2, 3, stay past 6 PM, in a room without and with a dawn camera scene |
| `dawn-control` | the same with the watcher's variable set right, or after leaving once; and ordinary dawns without a dance |
| `double-time` | the Song of Double Time instead of waiting, with two controls |
| `box` | clock and a 180 s countdown with each box up, for each way a text can end; area change; the final night |
| `buttons` | which new press closes the box, held buttons, presses while it opens |
| `jinx` | B pressed again whenever the jinx box is gone, for 60 s against a 45 s countdown |

**Real:** scene loop, start of `Play_Init`, clock and lights (`z_kankyo.c`), day watcher, scarecrow, "Dawn of" screen, Song of Double Time,
text boxes, bottles, timers, Link, collision, day counting.

**Made up:** flat floor, texts that say "Hi" (every way of ending is tried), blank poses, camera entries, song notes, a console clock of exactly
1/20 s per frame, normal clock speed, and the part of `Play_Init` that loads a room (`enter` in `clock.c`). The day watcher's "already loaded"
mark is cleared by hand on each load, as reloading its overlay does. Boxes F4 and F6 are opened by hand. The Razor Sword's hit is declared by hand.

The last line of each result lists the stand-in functions that were called (sound, camera, drawing).

**Not done:** no ROM, emulator or console; no real room; no real minigame, only its countdown.
