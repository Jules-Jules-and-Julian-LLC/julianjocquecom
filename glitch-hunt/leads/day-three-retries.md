# Day three: a second try at Sakon's Hideout, and a faster postman

Status, 25 Dec 2026: **the hideout retry works in the real game** (US version in an emulator, buttons only). Not tried on a console.
The postman part **works in the real game** too (same version, buttons only).
Reader's finds c005-1 (`audit/raw/c005.json`) and c126-0 (`audit/raw/c126.json`). Neither is in our list of about 300 known glitches; web searches on 25 December 2026 turned up neither;
the guides we found say a failed hideout means starting the whole quest again.
An old FAQ glitch, "Sakon's Hideout at any time", also gets Link in outside opening hours. We only have its name. If it works after 19:30, it does the same job.

## In the real game

Tried on 25 Dec 2026 with `machine/real/play_day-three-retries.py`. Result: `machine/real/results/day-three-retries.json`.

- Link followed Kafei in, let the Sun's Mask fall down the hole and stayed in the room. Game over inside: he wakes up outside the shut door. Game over there: he wakes up
  **inside**, with Kafei, belt and blocks back at the start. The hideout was then played to the end and won. Kafei had his mask at 1:16 at night.
- Control: the same game over without having been inside leaves Link in the canyon. So does walking out by the hideout's door before the game over.
- **Losing the mask does not throw you out.** You can fail completely, then get the game over inside. Just do not leave by the door.
- **Hold bombs** until they go off: half a heart every 4.3 s. 3 hearts cost 6 bombs, 26 s and 35 game minutes. The Blast Mask needs 78 s and 1 h 48.
- You wake up right in front of the exit, about half a Link height away. Walk forward before anything else, or a blast can push you out, and then the way back in is gone.
- Setup by memory: the day, the quest up to the hideout, items and 3 hearts. The wedding afterwards was not played.

**The postman** (`machine/real/play_postman-reset.py`, result in `machine/real/results/postman-reset.json`)

| Run | Letter handed over | Hat ready |
|---|---|---|
| Owl save at 18:28, then RESET | 18:11 | **18:51** |
| Owl save, back to the title by itself | 18:11 | 20:13 |
| No owl save | 18:11 | 20:13 |

- 23 game minutes after loading he stands outside the Milk Bar, as written. Link had the hat at 18:53.
- The real gain is about 40 seconds: 70 s from letter to hat instead of 111 s, with saving, the restart and the menus counted.
- Setup by memory: items, the time, the quest marks and Link's place in the post office. Not tried again: loading between 0:00 and 1:39, and the 4:36 deadline.

## Short version

**1. Hideout retry (c005-1).** Get a game over inside the hideout and Link wakes up outside its door, which then stays shut. Normally the Kafei quest is over for this
cycle. But the game forgot to update where the *next* game over sends him. Get a second game over in Ikana Canyon, before going anywhere else, and he wakes up
**inside the hideout again**, with Kafei there and the belt back at its start. In the run this worked four times in a row, and Kafei got his mask on the
second visit, even after it had been lost down the hole on the first.
*Worth:* nothing in a clean run. After a failure it saves the rest of the quest: a little over 1 minute with 3 hearts, plus 9 s and 2 bombs per extra heart, instead of a whole new three-day cycle.

**2. Fast postman (c126-0).** The time at which the postman set out with the Letter to Mama is not stored in the save. Owl save, press RESET and load, and the game thinks
he left hours ago. His hat is ready **23 game minutes after loading instead of 122 after the letter**.
*Worth:* 17.5 s of waiting instead of 92.5 s, about 40 s in the real game once the owl save and reset are counted. With the slowed clock: 52 s instead of 277 s.
**Nothing at all if you do the hideout the same night**, because the clock then jumps to midnight and he is done anyway.

## Try it: the hideout

1. Final Day, 19:00: follow Kafei into Sakon's Hideout as usual. **No fairy in a bottle.** Bring bombs or the Blast Mask.
2. When it is going wrong, get a game over inside. It does not matter if the Sun's Mask has already dropped into the hole. Pull out a bomb, keep it in your hands until it
   goes off, and repeat. Do **not** walk out of the door and do **not** play the Song of Soaring to leave.
3. You wake up outside the shut door with 3 hearts. Stay in the canyon: no door, no cave, no hole, no Song of Soaring, no owl save and reset.
4. Lose the 3 hearts the same way: 6 bombs held in your hands, 26 s. With the Blast Mask it is 6 blasts, one every 15.5 s.
5. You wake up just inside the hideout's entrance. Walk forward, not back. Kafei is behind the inner door. Play the hideout from the start.
6. Failed again? Repeat from step 2, there is no limit.
7. Won: go to the inn. By Kafei's own timetable he needs you there between 4:30 and 6:00.

**If you see the canyon again after step 4**, something in step 3 reset the point.
No timing or aim is needed. It should work every time by hand.

## Try it: the postman

1. Final Day after 18:00, give the Letter to Mama to the postman in the post office.
2. Go to the owl statue in South Clock Town and save.
3. Press the console's **RESET** button. Letting the game go back to the title by itself does nothing.
4. Load the file. Do not load between 0:00 and 1:39 at night, or he walks the route by the clock.
5. Go to East Clock Town and wait until 23 game minutes (17.5 s) after loading. He stands there with the hat.

It moves the deadline too: the letter can be handed over until 4:36 instead of 2:57 (save and load at once; his offer ends at 5:00).
Where to use it: a cycle in which you want the hat but do not go to the hideout. The Japanese N64 version has no owl save.

## What makes the hideout retry fail

| Between the two game overs | Second game over puts Link |
|---|---|
| nothing, stayed in the canyon | in the hideout |
| fell into a pit in the canyon | in the hideout |
| walked to another area and back | in the canyon |
| Song of Soaring, even to the canyon's own owl | in the canyon |
| fairy in a bottle at the second death | no game over, he is revived. Without the fairy the next one still counts |
| left the hideout with the Song of Soaring or by its door, not by a game over | in the canyon |

A fall or a time-out inside the hideout works like the first game over, so then one game over is enough.

## What the native run showed

Link walked by stick input, was hurt by a made-up attack, and died, faded and woke up through the game's own code.

- First game over: canyon, spot 6, 3 hearts. The game-over point still says "hideout".
- Second: the hideout, at exactly the place and in the room where he first came in, 3 hearts. From health 0 to the new scene: 78 frames (3.9 s), loading not counted.
- Kafei's own timetable says "inside the hideout" at any hour of day three. His steps restart at 0. The Sun's Mask is back at 1110 units from the hole (it had moved 34).
- Mask lost first: the "lost" flag is set and the clock jumps to midnight. On the second visit the last switch clears that flag and sets "Kafei has the mask".
  The last switch was set by the test, not played.
- Control: a game over in the canyon without having been inside leaves Link in the canyon.
- Postman, letter at 18:10. No save: bar at 19:08, hat at 20:12 (1851 frames). Save, back to the title by itself: the same 20:12. Save and reset at 18:15: hat at 18:38
  (350 frames). Mask won at 19:30, clock jumps to 0:00, no save: hat at 0:23.

He skips the walk through town and his 40 minutes in the Milk Bar. Madame Aroma counts as served.

## Is there another place like this?

The return point is only refreshed when an area is loaded with "respawn number" 0. We went through every line that sets another number:

- **-7: only the hideout** (`z_play.c:1909`), reached by a game over, a fall or a time-out there. This is the only case where the old point is a place that has closed.
- **-2: leaves the old point too.** Exits whose floor is marked "effect 2" (`z_player.c:6382`), the moon children's exits (`z_en_js.c:516`), one kind of blue warp
  (`z_door_warp1.c:785`), the telescopes and the peephole, the pirates' and the scrub's exits (`z_en_warp_uzu.c:108`, `z_en_lift_nuts.c:908`, `z_en_bji_01.c:346`). A death
  behind them puts Link back at the way into the area before. That looks intended for boss rooms.
- **1, 2, 4, -1, -3, -4, -5, -6, -8:** falls, day change, songs, grotto exits. The area stays the same, or the one that contains the grotto.

The point is always a place where Link has already come in since power-on. So it can bring back a **closed** place, never open a **new** one.

**A side find.** If Link falls to the *ground* of a pit inside the hideout, line 6505 overwrites -7 with -5. In the run he then stood in the canyon at the hideout's
coordinates, in the canyon room with the hideout's room number: probably outside the map. We do not know if the hideout has such a floor.

## Code trace

1. Coming in: plain exit, `respawnFlag` 0, so `z_player.c:11307-11308` copies the entry point into `respawn[TOP]`.
2. Game over: `z_game_over.c:78` calls `func_80169F78` (`z_play.c:1932`). `func_80169ECC` (1909) changes the target to `ENTRANCE(IKANA_CANYON, 6)` and the number to -7.
   `z_game_over.c:79` keeps the -7.
3. Canyon: `z_room.c:536` and `z_player.c:11271` ignore the point for -7, and 11307 does not refresh it. It still says hideout.
4. Second game over: `func_80169F78` loads `respawn[TOP].entrance`. The canyon is not the hideout, so nothing changes it, and `z_game_over.c:80` sets -6.
5. Hideout: `z_room.c:542` takes the stored room, `z_player.c:11281-11293` the stored place. Entry cutscenes that need number 0 are skipped (`z_demo.c:1558`).
6. Kafei: `scheduleScripts.schl:76-77`, no time limit. Belt: `z_obj_nozoki.c:266-365`; its memory is part of the actor's file and is loaded afresh.
7. The door: opened by Sakon's flag `58_80`, shut after 19:30 (`z_bg_iknv_obj.c:167`).
8. Fairy: `z_player.c:4651`. Soaring out of the hideout: `z_en_test7.c:658`, number 0.

Postman: start time `D_801F4E78` is a plain variable (`z_kankyo.c:39`), set at `z_en_pm.c:410`, used at `z_kankyo.c:1752-1764` (1:09, 1:39, then 0:23 minutes) and
`z_en_pm.c:1838`. `EnPm_Init` (1909) restores only his stage. RESET clears it: `src/boot/idle.c:89`. The midnight jump: `z_en_test3.c:931`, applied at the next scene start (`z_kankyo.c:580`).

## What needs the game file

- Answered: the hideout's door is a plain exit. Its switches are not remembered, so the second try starts fresh. The scene after losing the mask lets Link stay.
- Whether anything in the canyon is quicker than held bombs. A fall of 400 units (9 Link heights) costs half a heart, 800 (18 heights) a whole one (read, not run).
- Everything around the wedding, and the time an owl save plus reset takes on a console.

Rig: `leads/harness-day-three-retries/` (`run.sh`, `results/hideout.txt`, `results/postman.txt`).
