# Three clock tricks: dawn at 6 PM, and message boxes that stop the clocks

Status, 25 Dec 2026, played in the real game (N64 US, emulator; not on a console):

- **Jinx box against a countdown (c036-0): works**, buttons only.
- **Hot water and Razor Sword boxes (c036-1, c036-0): hardly worth anything.** They fade by themselves after 2.7 to 3.6 seconds.
- **Dawn at 6 PM (c140-1): does not work.** Both places where the scarecrow dances have the dawn camera scene.

## In the real game

**The jinx, at the Ghost Hut in Ikana Canyon.** Good for up to about 30 extra seconds in the 3 minute fight.

1. Come at night, because the Blue Bubbles are only out then. Touch the one on the ledge near the hut. The jinx lasts 60 seconds from the touch.
2. Go straight into the hut, pay, and press A quickly through the texts. In the test 31 seconds of jinx were left when the fight began.
3. Whenever no message is on the screen, tap B. The "jinxed" message comes up and the countdown stops. It fades after 2.7 seconds, so tap B again.
4. The bow on a C button keeps shooting all the while. A or C-up would close the message.

In 30 seconds the countdown lost **0.57 s** while Link shot 11 arrows. Control, the same fight without B: 31.14 s. Over a full minute (jinx written into memory at the start): 1.15 s against 62.29 s.

**Hot spring water**, scooped in the hot spring grotto: 53 updates (2.7 s) of message, and the day clock stood still only for those. **Broken Razor Sword:** 72 updates.

**Dawn at 6 PM:** danced on night 1 and night 2 in the Trading Post and in the Astral Observatory, then stayed until 6 PM. Each time the camera scene ran
after the dance (Link locked for 58 updates, about 3 seconds) and 6 PM brought a normal night. The bug itself is real: when Southern Swamp, which has no such scene, was loaded at exactly 6:00
by writing the time into memory, 6 PM on day 2 jumped to 6 AM on day 3. No natural way to load a place at exactly 6:00 was found.
The Song of Double Time does not reload the place.

**Rerun:** `python3 machine/real/play_clock-tricks.py`, result in `machine/real/results/clock-tricks.json`.

## Short version

*Written before the game file was available. What the real game says is above.*

- **Dawn at 6 PM** (does not happen, see above). Dance with the scarecrow until dawn, then stay in the room. The game forgets to note that dawn has passed. At 6 PM it
  does dawn again: day 2 jumps straight to the final day, and on the final day the moon falls at 6 PM. The Song of Double Time does it at
  once. It is a curiosity: dancing twice skips a night just as well, and an early moon crash helps nobody.
- **Stopped day clock.** When bottled hot spring water cools, a message comes up but Link can still move. The three-day clock stands still
  until the message goes away, which in the real game takes under 3 seconds. The message for a broken Razor Sword does the same.
- **Stopped minigame timers.** The same messages stop every countdown on the screen. So does the "jinxed" message, which can be opened again
  and again for a minute. This is the most useful of the three, and it works.

## Try it (both answered, see "In the real game")

### Test 1: dawn at 6 PM (about 3 minutes, night 1)

1. On the **first night** go to the Astral Observatory with the ocarina. Talk to the scarecrow and choose to dance.
2. The black "Dawn of" screen comes up. That is normal, it always does.
3. Watch what comes next. If the camera shows a view for about 3 seconds while Link cannot move, this place has the dawn scene and **the
   trick is dead here**. If the scarecrow talks at once, go on.
4. Say no to him. **Do not leave the room and do not dance again.**
5. Play the Song of Double Time and say yes.
   *Works:* it turns 6 PM and, as Link gets control back, the cock crows and a small caption says "Dawn of" the final day.
   *Does not work:* the caption says "Night of" the second day, or the room loads again.
6. In the Trading Post that song is not allowed. Dance there, then wait: about 9 minutes 15 seconds at normal clock speed.

### Test 2: does the box wait? (about 2 minutes, anywhere)

1. Fill a bottle with hot spring water. Note the clock when the "cooled" message comes, 60 seconds later (time in menus and talks does not count).
2. Do not touch **A, B or C-up**. Run in circles with the stick for a full minute.
3. If the message is still there, both box tricks work. Press A: the clock should not have moved.
4. If it went away by itself, the water box is worth only the seconds it was up. The jinx box may still be useful, see below.

(A fresh Razor Sword needs 100 hits to break, `z_parameter.c:2593`, so hot water is the quicker test.)

## What makes it fail

**Dawn at 6 PM**
- A dawn camera scene in the room. In the run that room behaved normally every time.
- Leaving the room once, or dancing again by day. Both load the room afresh and repair it.
- Night 3. The scarecrow refuses to dance and digs himself in.

**The boxes**
- A new press of **A, B or C-up** closes the box, 3 frames (0.15 s) later. A press in the first 13 frames, while it opens, does nothing.
- So no rolling, no sword, no opening doors or chests. Taking out the ocarina replaces the box.
- Going to another area removes the box, and the clock runs again.
- START does nothing while the box is up.

**What still works while it is up:** the stick, Z, R, the bottle and the Deku Stick on C (other C items were not tried). **A button held
since before the box does not close it**; it stayed up for 600 of 600 frames with A held. From reading only: that should let a Zora keep
swimming and a Goron keep rolling.

## Which one can a player use, and for what?

| Trick | Use | Worth |
|---|---|---|
| Hot water or jinx against a timer | More time in a timed game where Link only has to move. Candidates by the source: Treasure Chest Shop (45 s, a walking maze; ruled out since, B is off indoors), the Beaver race (100 to 120 s, hold A from before), timed rooms, the Clock Tower roof (300 s) | Best of the three. Works with the jinx in the Ghost Hut. Hot water gives under 3 seconds |
| Hot water or Razor Sword against the day clock | Stay in one area as long as you like. In the run the final night stood at 5:19 for 10 minutes, and could have gone on | Small. The known Time Stop glitch also stops the clock, and the box ends with the area |
| Dawn at 6 PM | Showing that it exists | A curiosity |

Practical limits we could not check: whether you can get from a hot spring to each game within the water's 60 seconds, whether each game lets
the box stay up or opens one of its own, and whether a fire-lit Blue Bubble is near enough. The jinx also lasts 60 seconds and needs human
Link with a sword on B.

## What the native run showed

**Dawn at 6 PM.** Link talked to the real scarecrow, chose yes with the stick and A, and the real dance and "Dawn of" screen ran.

| Night of the dance | Room | At 6 PM (11,059 frames, 9 min 13 s later) |
|---|---|---|
| 1 | no dawn scene | day 2, 18:00 becomes day 3, 6:00, caption "Dawn of" |
| 2 | no dawn scene | moon crash, 12 hours early |
| 3 | either | he refuses to dance |
| 1 and 2 | with a dawn scene | normal night |
| 1 and 2, control: one variable set as a normal dawn sets it | no dawn scene | normal night; dawn or moon crash at the next 6 AM |
| 2, control: Link leaves and returns once | no dawn scene | normal night; moon crash at the next 6 AM |

The lead said "day 1 or 2". Day 1 cannot happen this way, because a dance always ends on day 2 or 3.
With the Song of Double Time instead of waiting: dawn of day 3, or the moon crash, 124 frames (6 s) after the clock is set to 6 PM. With the
variable set right first: a normal night.

**The boxes.** Link ran for 1200 frames (60 s) with the box up and pressed nothing. That is about 9,900 units, 220 times his height.

| Box | How the text ends (we tried both) | Box up | Day clock moved | Countdown lost |
|---|---|---|---|---|
| none (control) | - | - | 3600 (79 game minutes) | 60.00 s |
| water cooled | waits for a button | all 1200 frames | **0** | **0.00 s** |
| water cooled | fades after 60 frames | 74 frames | 3378 | 56.30 s |
| Razor Sword broke | waits / fades | 1200 / 73 | **0** / 3381 | **0.00** / 54.90 s |
| jinxed | waits / fades | 1200 / 73 | 3600 / 3600 | **0.00** / 54.55 s |

- **Jinx, repeated.** With the box fading and B pressed again each time, it opened 16 times in 60 seconds. The countdown lost 1.55 s. So the
  jinx trick works **even if the box fades by itself**, as long as B opens it again. The day clock is not affected.
- **Final night.** With the box up from 5:19 AM: still 5:19 after 12,000 frames. With the box closed at once: moon crash after 608 frames.
- **Two more boxes** have the same gap: Takkuri stealing something (0xF4) and a Like Like eating the shield (0xF6). The clock and the
  countdown stood still. These two we opened by hand; the enemies themselves did not run.

## Code trace

**Dawn at 6 PM** (`ovl_En_Test4/z_en_test4.c` is the day watcher)
1. `ovl_En_Kakasi/z_en_kakasi.c:948-968`: the dance ends. Clock = 6:00, same place again, "Dawn of" screen.
2. `z_play.c:2082-2088` starts that screen. `z_daytelop.c` adds a day and starts the room at exactly 6:00.
3. `z_en_test4.c:364-366`: the watcher starts as "waiting for 6 AM".
4. `:52-64`: without a dawn scene it only moves the clock to 6:01. A normal dawn in the room also flips it to "waiting for 6 PM" (`:479-483`).
5. `:419-430`: it compares signs of 16-bit time differences. At 18:00 the difference to 6:00 is exactly 32768, which does not fit and turns
   negative. That looks like "6 AM just passed".
6. `:440-444` moon crash on day 3, `:445-450` and `:115-118` next day otherwise.

**Which rooms have a scarecrow?** The source names two for the dance position: the Trading Post and the Astral Observatory
(`z_en_kakasi.c:259-265`). The song is allowed in the Observatory and barred in the Trading Post (`include/tables/scene_table.h:89`, `:110`). A
community room list shows both a scarecrow and the day watcher in the Observatory, but not whether it has the scene. The source points both ways:
- *For:* the branch at `z_en_test4.c:60-64` is only of use in a room without the scene that loads at exactly 6:00.
- *Against:* the scarecrow waits for the dawn scene to finish before he talks (`z_en_kakasi.c:322`). So at least one of his rooms probably has it.

**The boxes**
1. `z_parameter.c:6178-6181`: the water cools, box 0xFA. `z_player.c:10457-10470`: Razor Sword, 0xF9. `z_player.c:3880-3884`: jinx, 0xF7. None
   of them holds Link.
2. `z_kankyo.c:1203-1207`: the day clock runs only with no box, or with one on a short list. 0xF7 is on it; 0xFA and 0xF9 are not.
3. `z_parameter.c:5684-5688`: on-screen timers stop for every box except the day captions. `:5691-5700` adds the pause back afterwards.
4. `z_message.c:216-245`, `:5748-5758`: only a new press of A, B or C-up closes a plain box. `z_play.c:967-974`: no pause menu while it is up.
5. `z_message.c:5571-5590`, `z_message_nes.c:623-655`: a text can carry its own end code with a time. This is the missing fact.
6. `z_play.c:2178`: every new area clears the box.

## What needed the game file (all answered: both rooms have the scene, all three texts fade)

- The day watcher's camera scene number in the Trading Post and the Astral Observatory. None means test 1 works there.
- The last bytes of texts 0xFA, 0xF9 and 0xF7. `BF` alone: waits for a button. `1C`: fades by itself. `1D`: fades, or a button.
- Clock speed in both rooms. The run assumed the normal speed.

## How sure this is

- **Known already?** Not found in our catalogue of about 300. Web searches on 25 December 2026 turned up nothing either. Nearest: Time Stop (interrupted bottle; also moves the
  camera and blocks scenes), the 4th Day (telescope), and an unconfirmed remark that a scarecrow variant of the 4th Day lands on Day 0.
- **Made up in the run:** the room, all texts, poses and camera entries, the song's notes, a console clock of exactly 20 frames per second, and
  the part of loading that reads a room. The sword's hit was declared by us. The scarecrow's chat was skipped before the song.
- **Rerun:** `leads/harness-clock-tricks/run.sh` (gcc with 32-bit support, under a minute), output in `results/`.
