# native-warps: findings

Nothing here has been tried on a console or emulator. "Native" means the game's own C file compiled for
x86 (`-m32`, ASan + UBSan). "Model" means the console's big-endian memory layout rebuilt from the source and
the US address tables. Source lines are from zeldaret/mm at commit c632c7a. Details per finding are in `findings.json`.

## Worth a console test

**B-1. File 2's owl save leaks into File 1.** While the file select screen is built, the game copies each owl
slot (0x3CA0 bytes) into the live save context; the slot-2 copy is the last one. Opening File 1 from an
ordinary save then overwrites only the first 0x100C bytes and clears a few fields. What stays from File 2:
the pending rupee count, the jinx timer, the timed-bottle timers, the pictograph image and two status bytes.

- Player actions: on File 2, confirm an owl save while rupees are still counting up (or while jinxed). At the
  file select screen open File 1 (ordinary save, no owl save of its own). File 1 receives the rest of the count.
  It repeats after every reset until File 2 itself is loaded.
- Native run: File 2 saved with 150 pending and jinx 1000; File 1 loaded with 150 pending and jinx 1000, twice
  in a row; 0 once File 2's owl save was used up; 0 in the other direction (File 1 owl save, load File 2).
- Lines: `z_sram_NES.c:1544-1546, 1634, 1643` (copy), `:1256` (short copy on load), `:1264-1284` (what is
  reset), `z_file_choose_NES.c:2156-2198`, `z_parameter.c:6953-6981` (count paid into the loaded file).
- Reachable in normal play: yes. Not byte-order dependent. Open question: how much of a count is still
  pending when the owl prompt is confirmed.

**A-3. Termina Field spawn 14 with an empty ocarina slot.** Play_Init forces scene layer 5 on every Termina
Field spawn except 10 when the Ocarina of Time is not in the inventory (`z_play.c:2139-2145`). Spawn 14 has
one layer (`z_scene_table.c:919`). Entrance 0x54E5 then reads a pointer as an entry: scene id 128 (the scene
table has 113 rows), spawn 28. It is the only miss among the 10 layer rules Play_Init applies on its own.
Reachability unknown: no C file uses that spawn, so its user is in scene or cutscene data (needs the ROM).

## The table (A-1, A-2)

`Entrance_GetTableEntry` (`z_scene_table.c:2686-2692`) checks none of its three indexes. All 65536 values:

| class | values | on console |
|---|---|---|
| designed | 790 | as intended (native accessors and model agree on all 790) |
| layer past the end | 6474 | all resolve to some other entry |
| spawn past the end | 44960 | 16368 resolve, 27008 crash (TLB miss), 1104 read the cartridge, 288 open bus, 192 need a RAM dump |
| scene index with no table (8 of them) | 4096 | NULL pointer, crash |
| scene index past the table (0x6E-0x7F) | 9216 | 3072 crash (TLB miss), 512 address error, 5632 need a RAM dump (pointers into code, or data the model does not hold) |

The game adds a scene layer to the entrance itself: cutscene index 0xFFF0-0xFFFF becomes +1..+16
(`z_play.c:2214, 2225`). Of the 454 designed spawns x 16 layers = 7264 sums, 688 are designed. 3483 land on a
real scene and spawn that was not asked for (for example Mayor's Residence spawn 1 + layer 5 gives Majora's
Lair spawn 0), 2991 on scene id 128, 102 do not resolve. `results/designed_plus_layer.csv` lists every one.
What is missing is the player side: which exits can be taken while a cutscene index of 0xFFF0 or more is
still pending. That audit was not done.

**A-4.** Nine actors compute "spawn N of the scene I came in through" from the entrance value, not from the
scene they are in (`z_scene.c:610`; list in `findings.json`). After any wrong entry above they send the
player, or set the void-out point (`z_en_test4.c:454` on day change), to the other scene. Source reading only.

## Checked and clean (B)

20000 random legal histories through the real save code (new file, first-cycle save, then song of time /
owl save / moon crash with reset and reload in between): 0 sanitizer reports, 0 oracle failures.

- Song of time always cleared rupees, ammo, bottle contents, dungeon keys, stray fairies, boss keys, the rupee
  count and the jinx; main and backup copies matched; reload returned what was written.
- Owl save, reset, reload: all 0x3CA0 saved bytes equal the moment of saving, apart from entrance, owl flag,
  checksum, magic level and the scene-flag copy.
- Power lost after k flash pages, every k: no file lost, no mixed file (old state kept at 33 cut points, new
  state at the rest).
- B-2: power lost during the first half of the erase that follows loading an owl save brings the owl save
  back (129 of 257 cut points). No gain found.
- B-3: the checksum is a byte sum; 223 of 237 sum-preserving damages were accepted. Needs a damaged save.
- B-4, B-5: two unchecked indexes found by reading; one is dead code, the other needs ROM scene data.

## Byte order

The entrance model is big-endian like the console; native out-of-table reads are never used for console
claims. The save findings do not depend on byte order (byte copies and a byte-sum checksum); struct layout was
matched with `-m32 -malign-double` and asserted (Save 0x100C, fileNum at 0x3CA0).
