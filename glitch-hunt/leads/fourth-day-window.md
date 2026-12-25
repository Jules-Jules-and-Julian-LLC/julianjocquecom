# Fourth day: press B while the screen turns white (fourth-day-window)

Status: seen in the game's own code run on a PC, with stand-in rooms. Not yet tried on a console or emulator. The telescope trick itself is known ("4th Day" in our
catalogue). New are the exact timing, the reason it works, and four more areas that might allow it.

At 6:00 on the last morning the screen takes 22 frames (1.1 seconds) to fade to white before the moon crash is shown. By then the game has already counted to
day 4. If something changes Link's destination during that second, the crash is replaced and he plays on, on a fourth day. Pressing B in a telescope view does that.

Commands: `cd machine/native-warps && ./build.sh && ./run.sh`, then look for `6:00 AM` in `results/race_run.txt`.

---

### Short answers
- **From and to:** from the Astral Observatory telescope back to the Observatory (entrance 4C20), or from the Pirates' Fortress telescope back into the fortress (4080), on day 4.
- **How tight:** any of 22 frames in a row, from the frame in which it turns 6:00 to 21 frames later. The fade to white is the signal.
- **Too early** only closes the view, still on the last night. **Too late** gives the crash.
- The window was the same in all 8 situations run: with and without a sunrise scene, the ocarina and a slowed clock.
- **Why it is worth a try although it is known:** it checks this method. If B works for about a second after the white begins, and not later, the PC run got the timing right.

### Try it
1. On the last night go to the telescope in the Astral Observatory.
2. Shortly before 6:00 in the morning, look through it and keep looking. Time goes on.
3. The moment the picture starts to turn white, press B once. You have one second.
4. **New variant, only if you have time:** on the first or second night, be at Great Bay Coast at 6:00. If the black "Dawn of the ... Day" screen comes up, this area cannot
   work. If the morning comes without it, go on.
5. On the last night, stand at the water there as Deku Link. Hop out so that he sinks within the second after 6:00.

### What you should see
- **It worked:** the picture turns white, but no crash. In step 3 you are back in the Observatory, in step 5 at the start of Great Bay Coast, and the clock no longer runs out.
- **It did not:** the moon crash.

### Where the same second works, and where not

| Place | What has to happen in that second | Where Link lands, on day 4 | Result |
|---|---|---|---|
| Astral Observatory telescope | press B | Observatory (4C20) | works in the run, known |
| Pirates' Fortress telescope | press B | inside the fortress (4080) | works in the run, known |
| Great Bay Coast, Zora Cape, outside the Pirates' Fortress | Deku Link sinks after his last hop | start of the area (6800, 6A00, 7000) | only without a sunrise scene |
| Southern Swamp, still poisoned | Deku Link sinks after his last hop | Tourist Information (A810) | only without a sunrise scene |
| Deku Shrine | a closing door shuts Link out | start of the shrine (9E00) | only without a sunrise scene |
| Peephole behind the Curiosity Shop | press B | - | does not work: the clock stands still while Link looks |
| Anywhere else, temples included | Deku Link sinks | - | does not work: he is only put back in the room |

Where an area plays a sunrise scene, Link is frozen at 6:00 and the Deku Link and shrine rows failed at every timing. The black day screen comes from the same setting in the
code, so it shows a player which areas have one.

### Limits
- Run: the real scene loop, fades, clock, day-change object, moon-crash call, telescope and water code. Not run: any real room, or how the fourth day plays out.
- Which areas play a sunrise scene is stored in the game file.
- The help text in a telescope view is assumed to stay open until B. An earlier version of this test had no text boxes at all and wrongly showed the peephole as working.
- The catalogue says the known trick works because the day-change object does not act in a telescope view. In the run it does act, and B then overwrites its destination.

### Code trace
All in `src/`.
1. 6:00 on day 3: `overlays/actors/ovl_En_Test4/z_en_test4.c`:440-444 calls `Interface_StartMoonCrash` (`code/z_parameter.c`:5612-5624): day 4, destination 54C0, fade to white.
2. B in the view: `func_8083A98C` (`overlays/actors/ovl_player_actor/z_player.c`:8626-8646) never checks for a running scene change. It calls `func_80169EFC`
   (`code/z_play.c`:1918-1926), which overwrites the destination. Sinking as Deku Link does the same (`z_player.c`:8978-8996).
3. When the fade ends, the destination of that moment is loaded (`code/z_play.c`:703-714).
4. The clock in a view: an open text box stops it (`code/z_kankyo.c`:1203-1207), and `ovl_Dm_Stk/z_dm_stk.c`:1867-1878 and `ovl_En_Weather_Tag/z_en_weather_tag.c`:492-501 keep it
   going, but only for the telescopes' text 0x5E6. The peephole opens 0x2A00 (`z_player.c`:8580).

Numbers: `machine/native-warps/results/race_run.txt` (44,256 simulated histories in all).
Run it again: `cd machine/native-warps && ./build.sh && ./run.sh` (about 2 minutes, one core).
