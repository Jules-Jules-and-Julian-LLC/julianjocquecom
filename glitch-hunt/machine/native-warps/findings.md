# native-warps: findings

Updated 25 Dec 2026. Nothing here has been tried on a console or emulator. **Run** = the game's own C code, compiled for a PC and executed. **Read** = only
read. **Model** = the console's memory layout rebuilt from the source. Lines are from zeldaret/mm at commit c632c7a. Details per finding are in
`findings.json`, outputs in `results/`.

## In short

- **No new wrong warp that a player can use was found.** Every line that sets a cutscene number of 0xFFF0 or more was checked against everything that can change
  the destination at that moment (A-6).
- **Best one to try (A-5): the known 4th Day trick, now with its exact second.** On the last morning B in a telescope view works for 22 frames, while the screen turns
  white. Four more areas might allow the same as Deku Link. Steps: `../../leads/fourth-day-window.md`.
- **Saves:** uncounted rupees really do move from file 2 to file 1 (B-1, `../../leads/new-file-rupees.md`). Masks given on the moon would carry over too, but no
  player can get there (B-6, `../../leads/moon-masks-carry-over.md`).

## A-5. Fourth day: the second after 6:00 on the last morning

At 6:00 on day 3 the game sets day 4 and fades to the moon crash for 22 frames (1.1 seconds). Whatever changes the destination in that time without
checking wins, and day 4 stays. That is why the known trick works. Run:

| Frames after 6:00 | Result |
|---|---|
| before 0 | ordinary exit, still day 3 |
| 0 to 21 | the other destination, on day 4 |
| 22 or later | moon crash |

| What changes the destination | Lands on | Verdict |
|---|---|---|
| B in the Astral Observatory telescope | Observatory, 4C20 | works (run), known |
| B in the Pirates' Fortress telescope | Pirates' Fortress inside, 4080 | works (run), known |
| Deku Link sinks at Great Bay Coast, Zora Cape, outside Pirates' Fortress | start of the area: 6800, 6A00, 7000 | works only without a sunrise scene (run) |
| Deku Link sinks in the poisoned Southern Swamp | Tourist Information, A810 | the same |
| a Deku Shrine door shuts Link out | start of the shrine, 9E00 | the same |
| a room timer runs out | start of the same area | the same, and pure luck |
| B in the peephole behind the Curiosity Shop | - | ruled out (run): the clock stands still while Link looks |
| Deku Link sinks anywhere else, temples included | - | ruled out (read): he is only put back in the room |

- Where an area plays a sunrise scene, Link is frozen at 6:00 and those rows fail at every timing. By the code the same setting brings up the black "Dawn of the ... Day"
  screen on the other mornings, so a player can see which areas have one.
- The clock in a view: an open text box stops it. The game keeps it going by hand, but only for the telescopes' help text (0x5E6), not for the peephole's (0x2A00).
  It is assumed that this text stays open until B.
- The rooftop timer reaching 0:00 starts the same crash (window: frames 0 to 20), but the rooftop has no telescope, water or door.
- `catalog/known-b.md` says the known trick works because the day-change object does not act in a telescope view. In the run it does act, and B then
  overwrites its destination.

## A-6. Taking an exit while a cutscene number is pending

Some scene changes carry a cutscene number (`nextCutsceneIndex` 0xFFF0 or more). The game adds 1 to 16 to whatever destination is loaded with it.

**One-frame rule (read).** An exit's destination is stored when its fade ends (`z_play.c:703-714`), and all actors still update once in that same frame (`:965`,
`:1003`). A scene change that sets a destination and a number gives a wrong warp only in that single frame: earlier it replaces the exit completely, later
the area is gone. The run shows the same thing in another pair (offset 22 in `results/race_run.txt`: the late event's flag goes through, its destination does not).

| Player action | Adds | Lands on | Verdict |
|---|---|---|---|
| Owl save while an exit or a void is under way | 1 | another spot of the same area, its second version, or a crash; never another area | known |
| Romani Ranch, night 1: an alien reaches the barn while Link leaves for Milk Road | 4 | Milk Road spot 5 (where Cremia's cart enters) instead of 1 | known, one frame, no gain |
| Goron Racetrack after Snowhead is cleared: a racer has crossed the line and Link leaves (the scene ends 55 frames later) | 1 | next spot of Twin Islands; from spot 2 a crash | not in the catalogue, one frame, no gain |
| Blue warp | 1 to 3 | none found | listed as known; by reading, Link is held and no other exit can be under way |

What the added number does to the 454 designed exits (model):

| Adds | A designed version | Same area, other spot | Another area | Crash (scene 128) |
|---|---|---|---|---|
| 1 | 116 | 251 | 0 | 87 |
| 2 | 63 | 237 | 22 | 132 |
| 3 | 52 | 202 | 35 | 165 |
| 4 | 33 | 183 | 59 | 179 |
| 6 | 19 | 141 | 97 | 197 |
| 8 | 16 | 99 | 113 | 226 |

The table does hold spectacular sums: Mayor's Residence +6 is Majora's Lair, the Observatory +6 the Deku trial on the moon, Tourist Information +6 Stone Tower. No
action that adds 4 or more happens near those exits. All sums: `results/designed_plus_layer.csv`.

**Open disagreement.** The catalogue also names the Clock Tower opening as a source. The run found no frame where the first-cycle midnight scene change combines
with anything. Either another scene is meant or an order of events is missing here.

## Ruled out

| Idea | Why not | Checked |
|---|---|---|
| Fourth day from the Curiosity Shop peephole | the clock stands still in that view | run |
| Fourth day by sinking as Deku Link in temples and elsewhere | nothing is loaded, he is put back in the room | read |
| Fourth day by Wallmaster, rotating room, temple warp, scarecrow, astronomer, Song of Soaring, Deku playground | none checks for a running scene change, but each holds Link in a scene or text first, which stops the clock; the playground is closed from 23:30 to 6:00 | read |
| First-cycle midnight (+2) plus any exit | Link is frozen in the frame that writes the number; no offset from -12 to 45 changed the destination | run |
| Song of Time (+8) plus any exit | checks for a running scene change, and Link is held | read |
| Romani's horseback game (+1), her "describe them" scene (+6) | follow a conversation; Link stands still | read |
| End of the milk run (+4), text after the Ocarina of Time (+3), giants' scene (+3), ending (+8), scripted scenes | Link is held | read |
| Rooftop timer (+1) | the rooftop has no other way out | read |
| Barn, house, cucco shack, dog track during the alien attack | locked: the barn from 2:30, the others from 20:00 (barn +4 would have been Honey and Darling's Shop) | read |
| Dying to swap the destination while a number is pending | death cannot start during a scene change; nearly everything that writes a number is frozen while Link dies | 8 deaths run, combination read |
| Dying and answering No to reach the title | the question is dead code; Link always restarts in the same place | run, read |
| Exits, falls, doors, holes during another scene change | they check for it, or need input that is switched off | read |
| Pirate guards, scene changes from text | Link is held or the clock stands still | read |
| Start during the title demo's scene change | refused, and it clears the number | read |
| A number surviving file select, or an old one carried through ordinary exits | nothing leaves one pending; loading an area clears it | read |
| Skipping the dawn card to repeat a day | no timing kept the old day | run |
| Dying on a blue warp while it starts (would add 1 to 3 to the boss room's return point) | the warp only takes Link outside cutscene mode, and a dying Link counts as in it (`z_door_warp1.c:359, 459, 617`; `z_player_lib.c:647-651`). Once it holds him, no death can start (`z_player.c:12590-12598`) | read |

## The entrance table (A-1 to A-4, A-7)

`Entrance_GetTableEntry` (`z_scene_table.c:2686-2692`) checks none of its three indexes. All 65536 values (model; the 790 designed ones also run):

| Class | Values | On console |
|---|---|---|
| designed | 790 | as intended |
| layer past the end | 6474 | all land on some other entry |
| spawn past the end | 44960 | 16368 land somewhere, 27008 crash, 1104 read the cartridge, 288 open bus, 192 need a RAM dump |
| scene index without a table | 4096 | crash (NULL pointer) |
| scene index past the table | 9216 | 4608 crash, 512 address error, 4096 need a RAM dump |

- **A-7.** 10105 of these values lead to scene id 128. Its row is other table data that describes an empty file outside the cartridge, so the loader stops the game: a
  certain crash.
- **A-3.** Without the ocarina the game adds 5 on every Termina Field spawn except 10. Spawn 14 has one version only, so 54E5 crashes (scene 128). It is the only miss
  in 75,497,472 runs of the rules the game applies by itself. No C code uses that spawn.
- **A-4.** Nine actors build "spawn N of the scene I came in through" from the entrance value. After a wrong entry they send Link to the other scene (read).

## Saves

- **B-1. Rupees from file 2 to file 1 (run).** File 2 is owl-saved with 140 rupees still to count. File 1 then receives them: a new file 99 (wallet full), a Song of
  Time file 140, a first-cycle file 20 to 160, also after a console reset. File 1 to file 2: nothing in 8 runs.
- **B-6. Moon masks (run).** With 20 given and no reset, the next file gets the Fierce Deity's Mask. With 19, after a reset or after a Song of Time it does not. No
  way for a player to get from the moon to file select.
- **B-7. Per-day records on day 4 and day 0.** They fall outside their arrays: the Deku playground score of day 4 is the pictograph flags, its name 2 spare bytes and the start of
  the scene flags, the lottery code of day 4 the Ocean Spider House mask order. Addresses computed from the real layout; the actors were read, not run.
- **B-8. Hot spring water after an owl save (run, 157 cases).** It stays hot for 60 seconds minus (load time minus scoop time), both counted from power-on, whatever had been used.
  Loaded before the scoop time it is cold at once. See `../../leads/never-cooling-water.md`.
- **B-9. What survives (run).** 154 of 800 week-event bits survive the Song of Time and none disturbs another. The day stops at 4, and day 4 survives an owl save. The
  Song of Time counter stops at 999. Table of 120 fields in `results/b_sram_run.txt`.
- **B-2, B-3.** Power lost while an owl save is being erased brings it back (129 of 257 cut points). 223 of 237 damages that keep the byte sum were accepted.
- **B-4** is dead code. **B-5** (unchecked statue index) needs scene data.
- **Clean:** 20000 random histories, 0 sanitizer reports, 0 rule violations. No file lost or mixed at any of 643 power cuts.

## What only the game file can settle

1. Which areas play a sunrise scene at 6:00 (the Deku Link and shrine rows of A-5).
2. The exit list of each area, to turn "exit + number" into real landings (A-6), and who uses Termina Field spawn 14 (A-3).
3. The 1104 entrance values that read the cartridge; another 4288 need a RAM dump.
4. Whether an area entered at a wrong spot or in a wrong version runs or crashes.
5. Whether the help text in the peephole view really stays open until B.

## Byte order

The entrance model is big-endian like the console, and native out-of-table reads are never used for console claims. The save findings do not depend on byte
order (byte copies, byte-sum checksum); the struct layout was matched with `-m32 -malign-double` and asserted (Save 0x100C, fileNum at 0x3CA0).
