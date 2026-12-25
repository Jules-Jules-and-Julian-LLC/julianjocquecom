# machine/search: RAM map, snapshots, oracles and the search driver

Status in one line: everything here runs and is unit-tested on a **made-up RAM image**
and (for the emulator adapter only) on the emulator wrapper's own homebrew plumbing ROM.
The owner's own game file arrived on 25 December 2026. Since then the RAM map here (`ramap.py`) is used on the real game
by `../real/lab.py`. The search driver itself (`hunt.py`) has not been run on the game. The first
thing to do for that: `python3 hunt.py --rom <rom> --state <in-game savestate> selfcheck`.

## What exists

| File | What it is |
|---|---|
| `ramio.py` | The 6-method interface everything is written against (`read`, `write`, `step`, `save_state`, `load_state`, optional `crashed`), the `Pad` input type, and `FakeRam` (sparse in-memory RAM for tests). |
| `emu_adapter.py` | `MupenAdapter`: the adapter onto `../emu/emu.py` (class `Emu`). About 70 lines. Converts button layout, reports emulator and CPU-exception crashes. |
| `layout.py` | Compiles the decomp headers with `clang -target mips-linux-gnu -mabi=32` and parses clang's record-layout dump. Also parses the `/* 0x1234 */` comments in the headers for cross-checking. |
| `ramap.py` + `ramap.json` | The generated map (228 KB) and its loader `RamMap`. `python3 ramap.py --generate` rebuilds it from `/home/user/zeldaret/mm` (needs clang). The runtime only needs the JSON. |
| `snapshot.py` | `Snapshotter(ram).take()` -> `GameSnapshot`: save context, game state, PlayState, Player (with the action function *named*), every live actor, scene flags, both heaps node by node, fault manager, and the scene's collision mesh and exit list read out of RAM. |
| `diff.py` | `describe(a, b)` -> plain-language list of what changed; `summarize(seq)` for a whole run. |
| `oracles.py` | 8 detectors, `run_all(seq)` -> list of `Hit(oracle, frame, severity, summary, evidence)`. |
| `explore.py` | Go-Explore driver (`Explorer`), 7 pluggable input generators, and `confirm_lead()` for written leads. |
| `selfcheck.py` | 17 checks of the map's assumptions against live RAM. Run this first on the real game. |
| `hunt.py` | Command line: `selfcheck`, `snapshot`, `explore`, `lead`, each with `--rom/--state` or `--fake`. |
| `fakegame.py` | The made-up RAM image and toy world used by the tests. Not game data. |
| `tests/` | 27 tests, `tests/example_lead.json`. |

## How to run

```
cd machine/search
python3 -m pytest tests -q                 # 27 passed in ~7 s
python3 ramap.py --generate                # rebuild ramap.json from the decomp (clang needed)
python3 hunt.py --fake selfcheck           # plumbing demo on the made-up image
python3 hunt.py --fake explore --iterations 200
python3 hunt.py --fake lead tests/example_lead.json

# once you have your own ROM and a savestate taken in normal gameplay (Emu.save_state_file):
python3 hunt.py --rom mm_us.z64 --state in_game.state selfcheck
python3 hunt.py --rom mm_us.z64 --state in_game.state explore --iterations 500 --out findings.json
python3 hunt.py --rom mm_us.z64 lead my_lead.json
```

## The RAM map

**352 fields** in `ramap.json`, each with base, struct, path, byte offset, C type, size and
decode format:

| Group | Fields | Found how |
|---|---|---|
| `save.*` (SaveContext) | 68 | fixed: `gSaveContext` = 0x801EF670 |
| `play.*` (PlayState) | 78 | pointer: `sEffectContext.play` at 0x801E3FB0, accepted only if `state.main == Play_Main` |
| `player.*` (Player) | 67 | pointer: `play->actorCtx.actorLists[2].first` |
| `actor.*` (any Actor) | 32 | template applied to every node of the 12 actor lists |
| heaps: `zelda_arena.*`, `system_arena.*`, `arena_node.*`, `gamestate.*` | 26 | fixed: `sZeldaArena` 0x801F5100, `malloc_arena` 0x8009CD20; game-state arena inside the game state |
| collision: `colheader.*`, `poly.*`, `surface.*`, `waterbox.*`, `bgactor.*` | 23 | templates, via `play->colCtx.colHeader` |
| tables and misc: `respawn`, `camera`, `actor_overlay`, `gamestate_overlay`, `kaleido_overlay`, `scene_entrance`, `entrance_entry`, `actor_entry`, `list_entry`, `fault`, `thread` | 58 | templates / fixed (`gFaultStruct` 0x8009C480) |

It covers everything in the brief: entrance, day, time, cutscene index, inventory
`items[48]` (24 items + 24 masks), quest items, upgrades, health, magic, rupees,
playerForm, weekEventReg, eventInf, respawn data; game state and PlayState pointer; scene
id and room; Player position, velocity, yaw, stateFlags1/2/3, actionFunc, heldActor,
talkActor, currentMask, transformation, invincibility timer, floor poly, bgCheckFlags;
the actor lists; switch/chest/clear/collectible flags; arena headers; transitionTrigger
and nextEntrance.

Also in the JSON, all extracted from the decomp's source text, none from a ROM: 16 symbol
addresses, 21 function addresses, enums (113 scenes, 690 actors, 212 items, 110 entrance
scenes, masks, forms, quest bits, slots, game states), the 96 `PLAYER_STATE*` flags, the
full entrance table (110 scenes, 454 spawns, 790 rows), the 221 distinct `ENTRANCE(...)`
destinations written anywhere in the game's C code, and the 642 function names of the
Player code overlay (so a relocated `actionFunc` is reported as e.g. `Player_Action_...`).

### How each offset was verified

No offset is hand-typed. Four independent checks, all recorded in
`ramap.json["verification"]`:

1. **Computed by a compiler.** The headers are compiled for a 32-bit big-endian MIPS ABI and
   offsets come from clang's own layout dump. Three generated headers that need a ROM to
   exist (`text/message_data.h`, `text/message_data_staff.h`, `assets/code/sub_s/sub_s.h`)
   are replaced by empty files; they declare no structs.
2. **Asserted by the compiler a second way.** For every one of the 352 fields the generator
   emits `offsetof(Root, path) == N` and `sizeof(field) == S` as compile-time asserts in a
   second clang run: **704 of 704 pass**. This checks my dump parser and path resolution.
3. **Compared with the decompilers' own comments.** Across the 297 structs that carry
   `/* 0x.. */` comments and were laid out, **2302 of 2316 commented fields agree**. For the
   mapped fields, 276 of 352 sit in a top-level member whose comment matches (the other 76
   are in structs the comment parser skips because they contain `#if` or nested
   definitions, e.g. `SaveContext`; checks 1, 2 and 4 still cover them). The 14
   disagreements are not in any mapped field: 8 are `__OSThreadContext` lines that declare
   several registers on one line (my comment parser takes the last name; the mapped
   `thread.context.pc/sp/ra` are covered by check 2), and 6 are comments in the headers
   that do not match the layout (`CutsceneContext.unk_1C`, `PlayerAnimationFrame`,
   four camera parameter structs). All 14 are listed in the JSON.
4. **Compared with sizes from the ROM's symbol table** (`variables.txt`): `sizeof(SaveContext)`
   = 0x48E8 = size of `gSaveContext`; `sizeof(ActorOverlay)` x 690 actors = 0x5640 = size of
   `gActorOverlayTable`; `sizeof(GameStateOverlay)` x 7 = 0x150; `FaultMgr` and `Arena`
   rounded to 16 match `gFaultStruct` and `sZeldaArena`. 5 of 5 equal.

A unit test also hand-lists 28 offsets as they are printed in the headers (e.g. `fileNum`
0x3CA0, `respawn` 0x3CB4, `nextEntrance` 0x1887A, `stateFlags1` 0xA6C) and compares.

**One derived address, not in the symbol table:** `sSceneEntranceTable` = 0x801C5720. It is
computed as `gSceneTable` + scene table + all entrance rows and pointer arrays. The parts
sum to 0x1FA8, which rounds to the 0x1FB0 the symbol table gives for `gSceneTable`, so the
address and the parsed row counts are consistent, but it is unverified until `selfcheck`
compares the table in RAM with the parsed one.

## Snapshot and diff

`GameSnapshot` holds: `save` (dict, items and masks split, respawn decoded), `game_state`
(Play, or another state identified by matching its `destroy` pointer against
`gGameStateOverlayTable`), `play`, `player`, `actors` (address, category, id, name, params,
position, update/init pointers, parent/child, health), `scene` (`SceneData`), `arenas`
(every node, plus any inconsistency found while walking), `fault`, `crashed`, `notes`.

Scene data the ROM would normally be needed for is **read from RAM at run time**: the
collision header (bounds, vertices, polygons, surface types) through
`play->colCtx.colHeader`, whose pointers the game converts to RAM addresses in place, and
the exit list through `play->setupExitList`. The exit list has no stored length; it is
bounded by the next data block the scene header points to, else by the highest exit index
used by a collision surface. That rule is a guess to check on real scenes.

Example `diff.describe` output (from the tests): `day changed from 1 to 2`, `item slot
bow: empty -> bow`, `player state 1 set: PLAYER_STATE1_DEAD`, `switch flag 35 set`,
`weekEventReg[12] bit 3 set`, `player jumped 900 units in 1 frame(s)`, `actor spawned:
ACTOR_EN_BOM (params 0x0000) at 0x80600F00`.

## Oracles

| Oracle | Reports | Needs from RAM |
|---|---|---|
| `transition` | A transition starting (`transitionTrigger` = 20) to an entrance that is not in the entrance table (bad scene index, spawn, or layer past the row), or that is in the table but in neither the scene's exit list, the respawn data, nor the 221 destinations written in game code. Illegal `nextCutsceneIndex`; a cutscene layer requested with no cutscene or text running; saved entrance changing with no transition; loaded scene not matching the saved entrance. | exit list |
| `unexplained_gain` | An item or mask slot filled, quest bit (song, remains, notebook), heart piece, heart container, magic, double defense, upgrade or sword/shield level gained with no get-item id, get-item state, text box, cutscene or debug editor in the 40 frames before. | |
| `out_of_bounds` | Player outside the collision bounding box, below every static floor under them, or over no floor at all, for 20+ frames, unless voiding out, dead, in a transition or cutscene, or standing over a moving platform. | collision mesh |
| `stale_actor_pointer` | A Player actor pointer (held, talk, ride, focus, interact-range, cutscene, auto lock-on, boomerang, Tatl, parent, child) that points at a free heap block, into the middle of a block, at an allocated block that is not a live actor, or at an address where a *different* actor now lives. | ZeldaArena walk |
| `arena_corruption` | Bad node magic, isFree, prev/next or size in either heap; game-state arena head/tail out of order; broken or looping actor lists. | both heaps |
| `crash` | Emulator-reported crash or fatal CPU exception; the game's fault manager recording a faulted thread; the game-state frame counter frozen for 120 frames. | |
| `time_day` | Day outside 0-3, time speed offset other than 0 or -2, night flag not 0/1 or disagreeing with the clock for 120 frames. | |
| `incompatible_states` | 13 rules, e.g. riding and swimming, riding with no ridden actor, carrying flag with no held actor, pause menu open during a transition or game over, form differing from the saved form, transformation mask not matching the form. | |

Each has a test that plants the violation in the fake image and sees it caught, and the
clean 200-frame fake run produces no hit from any oracle. Flag meanings used: riding
(0x800000), swimming (0x8000000) and climbing ledge (0x4) are confirmed by named functions
in the decomp (`Player_MountHorse`, `Camera_IsSwimming`, `Camera_IsClimbingLedge`);
carrying, talking, dead and void-out are named or documented in the header; get-item
(0x400), hanging (0x2000) and climbing (0x200000) are my reading of how the code uses them.

## Explorer and leads

Cell key: (scene, room, x/y/z in 100-unit boxes, 9 player state bits, form, day, hash of
items + masks + quest bits + upgrades + heart capacity). Each cell stores a savestate and
the full input path from the root. Cells are picked with weight 1/sqrt(visits + 1).

Generators (register more with `@explore.generator("name")`): `random_walk`,
`held_direction_moves` (rolls, backflips, sidehops, jump-slashes, shield),
`c_button_items` (B and every C-button, tapped and held), `pause_buffer`, `frame_perfect`
(single-frame presses), `toward_nearest_actor`, `toward_nearest_wall`.

Every trajectory is snapshotted each frame and passed through all 8 oracles. A finding is
stored with the run-length-encoded input script from the root state, which replays it.

Lead format (see `tests/example_lead.json`): `start_state` (savestate path or null),
either `inputs` (`[buttons, stick_x, stick_y, frames]` rows) or `goal` (`budget`,
`generators`) to search for it, and `confirm`: RAM conditions on any `save.*`, `play.*`,
`player.*` field (`==`, `!=`, `<`, `>`, `&`, `changed`, optional `index`) and/or
`{"oracle": name}`. `confirm_lead` returns confirmed yes/no with each condition's value.

## Test results

`python3 -m pytest tests -q` -> **27 passed** (about 7 s), run on this machine:

- map: 4 (hand-listed offsets, encode/decode, entrance table and enums, regeneration from the decomp gives the identical JSON)
- snapshot and diff: 6 (including garbage RAM and a pointer at the very end of RAM: no exceptions)
- oracles: 9 (one per oracle plus the clean run)
- explorer: 3. The loop finds the glitch planted in the fake world (an item written with no
  get-item state when B is pressed in one corner) and the stored inputs replay it from the
  root state; scripted and searched leads confirm, a wrong lead does not.
- selfcheck and command line: 2
- emulator adapter: 3. One of them drives the **real emulator wrapper** with its homebrew
  plumbing ROM (`ghtest.z64`, not a game): buttons and stick arrive bit-exact in the N64
  layout, RAM write and read, savestate round trip, a null-pointer crash is reported and
  cleared by loading a state. It is skipped where that wrapper is not built.

Also run by hand: `hunt.py --rom ghtest.z64 selfcheck` correctly fails with "not function
starts ... wrong ROM version", and `hunt.py --rom ghtest.z64 explore --iterations 3` runs
without error (nothing to find; it is not the game).

## What is not done, and what to tune once a ROM runs

Not done:

- No run on Majora's Mask. No finding in this folder is about the real game.
- No starting savestates. `explore` needs one taken in normal gameplay.
- Floors of moving platforms (dynamic collision) are not computed; the out-of-bounds oracle
  skips frames where the game says the player is over one.
- Dangling parent/child links between non-player actors are off by default
  (`report_actor_links`), because the real game leaves many.
- Non-Play game states are only identified, not snapshotted in detail.

To check or tune, in this order:

1. `selfcheck` must pass 17/17 in gameplay. It tests the code addresses, the PlayState and
   Player lookups, both heap walks, the Player overlay relocation, the derived
   `sSceneEntranceTable` address and table contents, floor height against the game's own
   value, the exit list, and that input reaches `play.state.input[0]`.
2. **Snapshot timing.** `step()` advances one video frame; the game updates at 20 Hz, so a
   snapshot can land in the middle of a game update. All persistence thresholds
   (`oracles.DEFAULT_TUNE`) are counted in snapshots and were chosen with that in mind but
   never measured. If mid-update snapshots cause false hits, step until
   `play.state.frames` changes instead.
3. **Exit-list length rule** on a few real scenes (see above), and whether exits always
   have a zero low nibble.
4. **`transition` whitelist.** Destinations set by cutscene scripts or scene data rather than
   C code are not in the 221-entry list and would be reported. Expect to add an allowlist
   after the first runs.
5. **`unexplained_gain`** window (40 snapshots) and whether pickups that give items without
   a text box (e.g. dropped collectibles filling an empty slot) need an exemption.
6. **`time_day`**: whether day 4 or other values appear legitimately for a moment at the
   end of the third day, and whether the night flag lags the clock in some scenes.
7. **`incompatible_states`** thresholds (60 / 180 snapshots) against normal play, mainly the
   form-mismatch and dead-flag rules.
8. **Stick direction** in the two actor/wall-targeted generators uses the player's facing
   as a stand-in for the camera yaw; replace it with the active camera's yaw.
9. **Speed.** A snapshot does one RAM read per heap node (hundreds per frame). If reads are
   slow, raise `Explorer(arena_every=N)` or read the heap in one block.
10. Cell size (100 units) and the 9 state bits in the cell key, once real cell counts are seen.
