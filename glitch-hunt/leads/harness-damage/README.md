# harness-damage: the bottle damage overwrite, run natively

Runs the game's own code on a PC to show why a bottle can change what kind of attack a target thinks hit it. No game file is used, and nothing
here was tested on a console or emulator. The findings are in `../damage-overwrite.md`.

## Run it

```
./build.sh          # big-endian MIPS build, about 2 minutes on one core
./build_full.sh     # the version with the real Link (needs ../../machine/sandbox/build.sh to have been run once)
./build_link.sh     # only Link's button timing

./build/full_run            > results-full.txt     # whole trick, real Link, buttons only
qemu-mips build/harness     > results.txt          # memory gaps, all targets, all bottle contents
./build/link_timing         > results-link.txt     # when a bottle press is accepted
```

Needs: the decomp at `/home/user/zeldaret/mm` (or set `MM`), `gcc-multilib`, a MIPS cross gcc, `qemu-user`, and the IDO 7.1 recompilation in
`/home/user/ext/ido-recomp/`. Build output goes to `build/`, which git ignores.

## What is in here

| File | What it does |
|---|---|
| `full_run.c` | Real Link, spin wave, arrow, Deku bubble, heap, water, giant boulder, torch and waterfall. Tries every bottle frame. |
| `harness.c` | Simplified Link, but more targets and contents. Compiled for the console's processor and byte order. |
| `link_timing.c` | Real Link alone: on which frame does a bottle press start the action? |
| `build_ido.sh`, `gen_ovl_bytes.py`, `overlay_words.py` | Build the bottle contents with the console's compiler, to get the exact instruction words a target reads. |
| `gen_headers.py` | Writes empty headers for art files that need the game file. |
| `results*.txt`, `overlay-words.txt` | Saved output. |

## Verified (2026-12-25)

- Known trick, real Link: quick spin works on bottle frames 14 and 15, partly charged spin on 14, 15 and 16. Boulder broken on frame 135.
- It did not work with: no bottle, an empty bottle, any other frame from 0 to 22, a big spin, the Great Fairy's Sword, or a gap that is too large.
- New, real Link: plain arrow + fish lights a torch, Deku bubble + fish freezes a waterfall, plain arrow + bugs kills a fallen Igos knight. Each worked
  on one bottle frame only, and each failed with a different bottle content.
- Gap sizes: spin + water needs 0x1D0 to 0xDCF bytes (giant boulder). Arrow or bubble needs 0x28C0 (fish) or 0x37F0 (bugs).
- Instruction words: 271 of 271 functions in the nine content files landed on their known US addresses.

## Stand-ins

- Flat room, camera and cutscene manager that always say yes, full magic meter, no sound or effects. Animation lengths are real, poses are not.
- The height of the arrow or bubble in Link's hand is set by hand, because it comes from his drawn pose.
- The knight, Gyorg and Goht are small host objects around their real hit data and damage functions.
- Released fish, bugs and the like run their real set-up code but are then left idle.
- In `harness.c` Link only sets the flags and creates the objects that `z_player.c` would, on the same frames.
- `harness.c` part I uses made-up shots. Its arrow rows agree with the real arrow in part L. Its sword beam rows are a rough guide only.
- The "giant" and "ordinary boulder: YES" cells for the first Elegy statue in part L are not real: they only pass because the test boulder
  stands close to the centre of the map.

## Mistakes found and fixed on the way

- An early "Zora fin" result came from a simplified fin. The real one hangs in the air during a bottle action, so it never works.
- `harness.c` moved shots at two thirds of their real speed. Only hit frames and distances changed when this was fixed.
- `full_run.c` first had no magic, which cancelled every charged spin.

## Not done

- Real rooms: how their memory is laid out, and where the targets stand. This needs the game file.
- The bronze boulder, snowballs, thawing, Elegy and Gyorg cases with the real Link.
