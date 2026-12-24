# native-warps

Searches Majora's Mask (N64 US) entrance, save and three-day-reset logic for glitches without a ROM, by
compiling the game's own C files natively and by rebuilding the console's memory layout from source.
Findings: `findings.md` (short) and `findings.json` (per finding: actions, lines, reachability, byte order).
Nothing was run on a console or emulator.

## What exists

| path | what |
|---|---|
| `build.sh [MM_DIR]` | builds everything into `build/` (git-ignored). Needs `gcc-multilib`, python3. About 1 minute, 1 core. |
| `tools/console_model.py` | parses `z_scene_table.c`, lays its data out at the console addresses (big-endian), walks `Entrance_GetTableEntry` for all 65536 values |
| `tools/layer_rules.py` | adds every scene layer the game can add (Play_Init) to every designed entrance |
| `tools/autostub.py` | generates link stand-ins for game symbols the harness does not build |
| `harness/a_entrance.c` | includes the real `z_scene_table.c`; runs the real accessors on all designed values, asks ASan about each step of the others |
| `harness/a_probe.c` | runs one entrance value through the real accessors to get the sanitizer's file:line |
| `harness/b_sram.c` | drives the real `z_sram_NES.c` + `z_common_data.c` + `z_inventory.c` with the call sequences of their real callers; flash chip, clock and 3 small helpers are glue |
| `harness/prelude.h` | works around one stale prototype so `z_sram_NES.c` compiles unmodified |
| `results/` | outputs of the run described below |

The decomp is only read. No game source is copied here: the harness `#include`s it from `MM_DIR`, so sanitizer
reports carry the original `src/code/...:line`.

## Run

```
./build.sh /home/user/zeldaret/mm
cd /home/user/zeldaret/mm
B=<this folder>/build
$B/a_entrance | tail -1
ASAN_OPTIONS=halt_on_error=1 $B/a_probe 0003        # any hex entrance value
NW_N=20000 ASAN_OPTIONS=halt_on_error=0:detect_leaks=0 $B/b_sram
python3 <this folder>/tools/layer_rules.py $B $B
```

With a ROM later: `tools/console_model.py --mem FILE:HEXADDR` overlays raw big-endian memory (the decompressed
`code` file at 800A5AC0, or an 8 MB RAM dump at 80000000) and resolves the rows marked `NEEDS_RAM`.

## What was verified (numbers from this run)

Build: `-m32 -malign-double -funsigned-char`, ASan + UBSan, `MM_VERSION=N64_US`. Compiled unmodified:
`z_scene_table.c`, `z_sram_NES.c`, `z_common_data.c`, `z_inventory.c`. 41 asset headers that only exist after
ROM extraction are empty stand-ins; 125 link stand-ins for B (4 of them functions: audio setting, horse reset,
item icon load, equipment model), 204 for A (all data: scene ROM segment symbols).

A, entrances:
- Layout check: 558 objects of `z_scene_table.c` placed from 801C3CA0 end at 801C5C48; the next file starts at
  801C5C50 (8 bytes of padding). Strings end at 801DE5B4 against 801DE5C0. `sSceneEntranceTable` = 801C5720.
- All 65536 values walked in the model. 790 designed; the real accessors (3160 calls) return the same scene,
  spawn and flags as the model for all 790.
- ASan flagged 44570 of the 51434 not-designed values that have a table at the first out-of-bounds step; the
  others land inside another native global, which is why console results come from the model, not from native.
- 454 designed spawns x 16 layers = 7264 sums classified; 74 spawn x forced-layer rows for Play_Init's 10 rules;
  4 scene-swap pairs.

B, saves:
- Layout asserted: `sizeof(Save)` 0x100C, `fileNum` at 0x3CA0, `respawn` at 0x3CB4.
- 20000 random legal histories, 473239 flash writes, 1133143 flash reads: 0 ASan, 0 UBSan, 0 oracle failures.
  Song of time changed 895 of 4108 `Save` bytes at least once.
- Targeted runs: cross-file leak (found), power cut at every page of 3 operations (644 cut points), 237 + 1000
  checksum damages, `Sram_IncrementDay` for day -2..11.

## Not done

- No console or emulator confirmation of anything.
- `Play_Init` itself was not executed: its entrance rules (`z_play.c:2105-2226`) were transcribed into
  `tools/layer_rules.py`. `z_play.c`, `z_demo.c`, `z_player.c` and the kaleido map pages were read, not run.
- Who writes `nextCutsceneIndex`, and with which exits it can be combined, was not audited; so the 6474
  wrong-entry sums have no player-level recipe yet. Same for stale `respawn[]` data, Song of Soaring cursor
  tables, dungeon-exit and grotto-return paths, and cutscene destination commands: not examined.
- Time update code (`z_kankyo.c`, `En_Test4`), the day-transition game state, and the weekEventReg / eventInf
  index arithmetic in actors were not exercised. `z_kankyo.c` needs extracted assets to compile.
- Scene ids the wrong entries lead to were not followed into `Play_SpawnScene` (needs the scene table's ROM
  addresses and the scene files).
- Memory after the table is modelled only where the source gives it (schedule handler table, identity matrix,
  path day flags). The 8 padding bytes, `sScheduleCmdSizes` and `z_skelanime` data are not, so 5632 + 192 values
  are `NEEDS_RAM`; code bytes need the ROM.
- The fuzz generator covers inventory, flags, day/time, form, stolen items and scene flags; it does not model
  item-giving rules, so "legal" is by value range only.
- Endianness: the native save harness is little-endian. Checksums and copies are byte-wise so results carry
  over; multi-byte values written to the fake flash are in host order and are not console save files.
