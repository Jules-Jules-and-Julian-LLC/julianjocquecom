# native-warps

Searches the entrance, save and three-day code of Majora's Mask (N64, US version) for glitches without a ROM. The game's own C files are compiled for a PC and run,
and the console's memory layout is rebuilt from the source. Nothing was run on a console or emulator.

Results: `findings.md` (start here) and `findings.json` (per finding: player actions, lines, how it was checked). Leads from this folder, in `../../leads/`:
`fourth-day-window`, `new-file-rupees`, `moon-masks-carry-over` (not usable).

## Build and run

```
./build.sh [MM_DIR]    # about 1 minute, one core. Needs gcc-multilib, python3 and the source at /home/user/zeldaret/mm. Fills build/ (git-ignored)
./run.sh [MM_DIR]      # about 25 seconds. Refreshes results/ and prints exit code and sanitizer lines per harness
```

`NW_N` (20000) is the number of random save histories, `NW_F` (1000) the histories per path for the field table. `build/a_race -v` prints every single timing.
`build/a_probe 0003` runs one entrance value. The source is only read; the harness includes it from MM_DIR and copies nothing into this repo.

With a ROM later: `tools/console_model.py --mem FILE:HEXADDR` overlays raw memory (the decompressed `code` file at 800A5AC0, or an 8 MB RAM dump at 80000000)
and resolves the rows marked `NEEDS_RAM`.

## What is here

| Path | What |
|---|---|
| `tools/console_model.py`, `layer_rules.py` | the entrance table at its console addresses, all 65536 values; every number the game can add to every designed entrance |
| `tools/extract.py`, `build_tu.py`, `autostub.py` | cut one function out of the source at build time; compile a whole game file; generate stand-ins for what is not linked |
| `tools/race_digest.py` | merges the lines of the race table that differ only in starting conditions |
| `harness/a_entrance.c`, `a_probe.c`, `a_playinit.c` | the real table lookup; one value; the real entrance rules of `Play_Init` |
| `harness/a_race.c` | two events racing for the destination of one scene change. `-d` deaths, `-c` clocks and owl saves |
| `harness/b_sram.c` | the real save, file-select load and new-cycle code: random histories, power cuts, damage, every field and flag |
| `harness/b_cross.c` | what one save file leaves behind for the next: real save, load, title set-up, rupee counter and moon-child code |
| `results/` | `race_run`, `death_run`, `clock_run`, `b_sram_run`, `cross_file_run` (from `run.sh`), `a_native_run`, `a2_playinit_run` (24 Dec), the entrance tables as CSV |

## What was verified (25 Dec 2026)

| Harness | Cases | Outcome |
|---|---|---|
| `a_entrance` | 790 designed values, 3160 calls | same scene, spawn and flags as the model |
| `a_playinit` | 75,497,472 (24 Dec, not repeated) | one miss: 54E5 |
| `a_race` | 44,256 histories, 1568 outcome lines | no entrance outside the table; the 22-frame window of the 4th Day |
| `a_race -d` / `-c` | 8 deaths / 157 clock histories | always the same place again / the hot water rule |
| `b_sram` | 20,000 random histories, 3000 field histories, 800 flags, 643 power cuts, 1237 damages | 0 rule violations, no file lost |
| `b_cross` | 97 | rupee and mask carry-over |

- 0 sanitizer reports in all of them. Sanitizers (ASan, UBSan) cover the harness, `z_sram_NES.c`, `z_common_data.c`, `z_inventory.c`, `z_scene_table.c` in harness A and the
  cut-out functions. The whole game files inside `a_race` and `b_cross` are compiled **without** them.
- Stand-ins generated at link time: 204 for A (data only), 126 for B (5 functions), 122 for A2 (4), 1645 for A3 = `a_race` (499), 315 for B2 = `b_cross` (98). 41 headers that only
  exist after ROM extraction are empty.
- **A stand-in can fake a result.** The first `a_race` had no text boxes and showed the Curiosity Shop peephole as a fourth-day place. With text boxes stopping the
  clock, as in the real code, it does not work. That is why each finding says what was run and what was only read.

## Not done

- No console or emulator test of anything.
- Scene files, text and exit lists are not in the source, so no real room was used. What depends on them is listed in `findings.md`.
- The search for actions that set a cutscene number, and for unguarded scene changes, was reading plus the pairs in `a_race`. Not examined: dying on a blue warp.
- The random save histories cover inventory, flags, day, time, form and scene flags by value range. They do not follow the rules for obtaining items.
- The title demo and the file-select screens were not run, only the functions they call to load a file.
- Code bytes behind the entrance table need the ROM: 1104 values read the cartridge, 4288 need a RAM dump.
- The save harness is little-endian. Copies and checksum are byte-wise, so the results carry over, but its fake save chip is not a console save file.
