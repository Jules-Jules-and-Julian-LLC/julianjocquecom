# First cycle (press start on a new file -> leave the Clock Tower with Deku Mask, Song of Healing, Song of Time)

Result: **no new time save found in this section.** No play_*.py or results/*.json was made, because nothing passed.
"Observed" = run in the emulator (N64 US). "Computed" = from the game's own data. "Argued" = from reading the source only.
Start states were partly set by memory (warps, items, form); only the new file -> Lost Woods part was played from the title screen.

## Cost table (observed, text mashed; scripts in work/fc/)

| Part | Seconds | Script |
|---|---|---|
| File opened -> first control in Lost Woods | 200.8 | start1.py |
| Deku transformation cutscene, load -> control | 152.2 | deku.py |
| Enter South Clock Town the first time -> the game writes the save | between 6 and 8 s after the area loads (cutscene starts at 7.95, HUD appears at 7.9) | sctsave.py |
| RESET -> file opened -> standing in South Clock Town | 12.2 (with my slow menu presses) | sctsave.py |
| Granny's overnight story | 8.1 each, 16 for two | granny5.py |
| Curiosity Shop back room talk (Keaton Mask + letter) | 14.9, of which the letter is 5.7 | fsn2.py |
| Roof: arrival cutscene | about 60 | roof1.py |
| Roof: Skull Kid hit -> ocarina on the floor | 7.6, then 1.4 walk and 4-5 text | drop1.py (the hit set by memory) |
| Ocarina text -> memory, learning Song of Time -> control on the roof | 88.6 | flash.py |
| Playing Song of Time -> "Yes" | 14.2 (song playback 5.5) | sot.py |
| Mask Salesman, first meeting (runners skip it) | about 46 | hms.py |
| Mask Salesman, Song of Healing + Deku Mask | 184.7 (song at 26, mask at 71.2, the other 113 are talk and flashbacks) | hms2.py |

Not measured: Lost Woods movement, Laundry Pool clip, chest game clip and restricted items, 100-rupee chest, bomb shop, hidden owl hover, tower hover.

## Ideas tried

1. **Save during the Mask Salesman cutscene with a stored Song of Time, then RESET** (would have cut about 100 s). FAILS, observed.
   With the stored song set by memory, the first text he closes uses it up, and it only says "your notes echoed far" (text 0x1B95): Song of Time is
   blocked in that room. Also, the lesson for Song of Healing clears any stored song, so it cannot last until the mask. (hms3.py)
2. **Deku Link flies from the scrub's flower into the closed tower** (no explosives, no human form). FAILS, observed.
   The highest point of the flight is y 361 and he reaches the wall at about y 290. Dropped at the wall from up to y 370 he is stopped flat;
   only from about y 380 does he start to pass over the panel, and even from y 430 he fell back out. (fly3.py, fly4.py)
3. **Take the ocarina before Skull Kid drops it.** The game does offer it all the time (source), but after the arrival cutscene it hangs unseen at (0, 200, 0)
   (observed). Link must stand within 80 units of height, so on footing at y 120 or more above the middle of the roof. Nothing is there. Walking under
   it gives nothing (observed, early.py). A hover would cost several explosives to save about 9 s, and a pickup in the air is not allowed as far as I can read.
   The repo lead c067-0 / open-goal-first-cycle-11 can be closed with this number.
4. **Own bomb cuts the song playback short.** Not shown. A bomb stayed frozen for the whole time the ocarina was out, in both runs where it was out in time (observed, bs.py), and the
   source freezes explosives then. My notes were not recognised in these runs, so the playback itself was never reached.
5. **Skip the roof arrival cutscene** by pause buffering or by arriving with another cutscene number. Closed: it starts on update 4, before a pause is
   allowed (observed). Other cutscene numbers on the roof lead to the Moon scene, the falling moon or a broken load (observed by warp); no way to set them
   by buttons (argued from every place that writes the next entrance).
6. **Skip the Deku transformation cutscene.** It starts 1.2 s after the load, and that is the only exit from the Lost Woods (computed). A pause skip needs a loading
   zone within a few steps; there is none. Closed (argued).
7. **RESET earlier at South Clock Town.** The save is written as the cutscene starts, so the runners' cue is already within about half a second. Closed (observed).
8. **A mask for Deku Link before Day 3.** The Curiosity Shop man is in the back room only on Day 3 (computed). Madame Aroma refuses Deku Link, Guru-Guru gives him other lines
   (source). The Blast Mask needs a hit on Sakon that Deku Link does not have. Closed.
9. **Skip the letter after the Keaton Mask** (5.7 s). The talk restarts at once when the item text closes; no free update seen (observed). Closed.
10. **Stay Deku until midnight and come back human.** The game always loads a file as human once Song of Time has saved it (source, z_sram_NES.c:1294),
    so the mask, the chest game clip and the first bomb trip could all go. But Granny leaves at 18:00 on Day 3, and 18:00 -> 24:00 alone is 270 s at normal speed
    (computed). My rough guess for the human way from Day 3 morning to the roof is 230-250 s (a guess, not measured), and the Deku way also needs magic. Not faster.
11. **Song of Time stored on another file.** With the stored song set by memory, a new file does show the Song of Time question 9.9 s into its intro (observed, nf.py).
    My "Yes" was overwritten by the next intro text and nothing was saved. It is not usable anyway: the rules say secondary files that affect the
    run must be included in the timing. **Not a time save.**
12. Scarecrow instead of Granny: slower (observed). Leaving town past the guards at 06:00: nothing in the first cycle needs it (argued).
13. Leaving the roof without Song of Time: the roof has no exits at all and falling off returns there (computed + argued).

## Is the ocarina / Song of Time / Song of Healing needed?
Other songs, the masks from Darmani and Mikau and the roof visit at the end all need them, and I found no other source in the game (argued).

## Best ideas left
- Time the unmeasured middle part (Laundry Pool -> tower hover) in a played run; it is the only stretch here that is not cutscene.
- Song playback: find something that hits Link while he plays. If it works, about 6 s per song that ends in a question (untested; the source suggests Link takes no hits then).
- A hit on Sakon by Deku Link would bring a mask on night 1, but only helps if night 1 can be reached fast; waiting there costs more than two stories.
