# Woodfall Temple and first bottle
Result: no new trick that saves time in this section. The route question (last part) comes out about even. One new piece works by buttons but saves nothing here: soaring away from Mikau.
20 updates = 1 second. Tested on N64 US in the emulator. "Observed" = played or measured there, "read" = from the source only.

## What the section costs
| Part | Updates | Seconds | How known |
|---|---|---|---|
| Sonata, ocarina button to the free update | 187 | 9.4 | observed |
| Temple raising scene (free update to control) | about 433 | 21.7 | observed |
| Double Time in the temple, button to control, no mashing | 306 | 15.3 | observed |
| Same, A or B mashed during its scene | 246 | 12.3 | observed (scene 121 -> 60; mashing it is on the Remains Escape page, so KNOWN) |
| Odolwa intro | 312-313 | 15.6 | observed |
| Odolwa waits after the intro before he acts | 80 | 4 | observed |
| One jumpslash, press to hit | 12 | 0.6 | observed |
| Giants scene, loaded to fade | 2455 | 123 | observed with a scripted Oath playback |
| ... Oath bit is written at | 1346 | 67 | observed |
| Swamp cleared scene with loads | about 525 | 26 | observed |
| Prison + Tatl apology | 881 | 44 | observed (warped straight there, A mashed) |
| Whole chain after the remains fade | about 3883 | 194 | sum of the rows above, not one run |
Not measured: Dinofols, Koume and Kotake talks, grotto, the movement.

## Tried
- Get out after the Oath bit (127 s would be left). Dead. Observed: inputs in the prison scene (ocarina, bomb, bow, START, A, B, R, Z, stick) in the 5 updates around Link's single "Idle" update do nothing. Read: giants scene is chosen by the number of remains taken, only the first teaches Oath; the exit follows the boss scene; each flag has one setter; a stored song does not survive the Oath playback.
- Soaring / Double Time on the free update after Sonata (pause, ocarina during the unpause).
  - Night -> day: observed, no gain. No reload, the raising scene just waits and plays afterwards. No second free update (START tried on 10 updates).
  - Day -> night: observed, WORKS. The area reloads with the temple up, Link in the same place, no raising scene. KNOWN: the 100% RMG route has "Skip cutscene with SoDT". Does not fit: the route reaches Woodfall at night because the Mikau skip uses the day -> night song.
- Double Time overlapped with Odolwa's intro. Observed: pulling the ocarina one update before z = 590 leaves Link at z = 586 and holds the intro back (1 run-up length out of 12). But the intro starts only after the Double Time scene: control at 642 against 643. No gain.
- Storing Double Time to lose its jingle and scene. Read: works only by leaving the area while the ocarina is out. No loading zone or void on the route is reachable that way; falling alone does not end the ocarina state. 96 slash positions x 5 timings at the central room ledge gave no ocarina dive.
- Shooting Odolwa in the ceiling before his intro. Observed dead: arrows stop at y 1560, he hangs at 2400.
- Bomb flower through the intro. Observed dead: the fuse runs, Link drops it.
- Bomb flower as human in the fight. Observed (flower placed by memory): one flower within 120 units takes 16 of his 20 health. Fetching it by buttons takes 74-81 updates; Link is then over 450 away and in 6 of 8 tries Odolwa ran around for about 45-110 updates, in 2 of 8 he jumped over and slashed at once. Good case computed at 3-5 s, average a loss. Full kill never played.
- Damage flag corruption on Odolwa: read, needs a magic spin and a filled bottle; Link has neither here.
- Bow by get item manipulation: only the Ice Arrow chest gives it. No.
- Bottle: read, no cheaper first bottle, stale equip needs a first real bottle, Koume must be talked to first.
- No Double Time in the temple, Kotake in her shop at night instead of the woods (she is in the woods only on day 2 and 3): saves 12 s, costs the way out of the woods, ladder, two loads and the way back to the grotto. Argued to lose; not timed.

## Route question: Woodfall on day 1, raising scene skipped with Double Time (second round)
Verdict: no clear save. The best order comes out at about 0 s, range -13 to +7 s. Do not change the route for it.

### Does any reload skip the raising scene?
Flag 20_01 is set the moment the Sonata playback ends (update 185 after the ocarina button). The scene starts on update 188. After any load in between, the temple is up.
| Reload | Works? | Ocarina button to control | Against 621 for watching | How known |
|---|---|---|---|---|
| Double Time, day -> night | yes, KNOWN (100% RMG) | 571 | saves 50 = 2.5 s | observed, buttons |
| Soar to the Woodfall owl | yes, KNOWN | about 640 | loses about 1 s, more with the map cursor | observed; two parts added over the load; Woodfall owl set by memory |
| Double Time, night -> day | no, the scene plays afterwards | 956 (no mashing) | loses | observed |
| Deku falls in the water | no reload at all, Link is put back in the same area | - | - | observed |
| Owl save, walking out, grotto | does not fit the free update / too far / no grotto there | - | - | argued |
| Time stop | may hold the scene back, but items are blocked in it and the area must still be reloaded | - | - | read, not played |

### What the clock does
- 12 hours are about 9.1 minutes of free play (ZeldaSpeedRuns number). It stands still in songs, texts, scenes, loads, menus.
- Woodfall before 18:00: the route already reaches Mikau on day 1, and soaring from him to Woodfall moved the clock by about 1 minute (observed). So yes, if the runner is early enough for Mikau. The clock time of a real run at Mikau was NOT measured.
- Pirate scene: first ride 1390 updates, second ride 317 (observed; Link put on the turtle by memory). Double Time by day marks the first ride as seen. At night neither Double Time to day 3 nor soaring to the Zora Cape owl marks it (observed, 4 distances each). Arriving at night therefore costs about 1073 - 361 - 80 (back on the turtle, estimated) = about 630 updates = 31 s.

### What Zora is used for before Pirates' Fortress
Zora Hall map point (for the later soar to Zora Cape), HESS to the Woods of Mystery, the swim to the fortress. The temple itself needs no Zora; he is only put on a button there. Without him: human HESS in the swamp (0-3 s slower, estimated).

### New piece found: soar away from Mikau
Let go of Mikau at the shore, play the Song of Soaring. He touches ground during the flight, the walking scene (686 updates, 34 s) never plays, at the next visit he lies on the beach and the Song of Healing works at once. Works by buttons, ocarina 0 to 30 updates after letting go. No day or night needed. As a detour it is slower than Double Time (378 + 399 plain swim back, against 308). play_mikau-soar-away.py.

### Side by side, Deku Mask to Pirates' Fortress
"same" = same time in all. Seconds: (m) measured, (e) estimated.
| Step | Current route | A: push Mikau, soar away, mask later | B: Woodfall before the coast |
|---|---|---|---|
| Deku Mask to Song of Soaring | day 1, [5b,10c] | same | same |
| Soar Mountain Village, Goron Village map point, bombs | day 1, [13b,10c] | same | same, then map cursor on Snowhead |
| Soar Great Bay Coast, push Mikau | day 1, [13b,9c] | same | - (one coast soar less, 21.5 (m)) |
| Skip his walk | Double Time to night 1, 18.1 (m) | the soar that comes anyway, 0 (m) | later |
| Healing, mask | night 1 | later | later |
| HESS to Zora Cape, Zora Hall map point, Deku | about 25 (e) | - | - |
| Soar Woodfall | night 1, cursor Snowhead | day 1, cursor Snowhead | day 1, cursor Snowhead |
| Sonata to control | 31.1 (m) | Double Time to night 1, 28.6 (m) | 28.6 (m) |
| Temple: Double Time to day 2, bow, Odolwa, Oath | [11b,9c] -> [7b,6c] | same | same (1 chu more) |
| Swamp, bottle | day 2, Zora HESS | human HESS, +0 to 3 (e) | +0 to 3 (e) |
| Soar Great Bay Coast | day 2 | same | same |
| Owl to Mikau | - | 10 (e) to 20 (m, plain swim), 1 chu | same as the current first visit |
| Skip his walk | - | already done | time stop 27-33 (e, third round; was 32-37), or Double Time 18.1 (m) and pirates at night |
| Swim to the fortress | from the owl | from the beach, +5 to 7.5 (e) | same as A |
| Later: Great Bay Temple | soar Zora Cape | soar coast, swim to the cape, about 25 (e) | same as A |
| Songs without soaring / soars, up to the fortress | 5 (Double Time, Healing, Sonata, Double Time, Oath) / 4 | 5 / 4 | 5 with the time stop, 6 without / 3 |
| Pirates | day 2 | day 2, clock 15-30 s later (e) | day 2 with the time stop, night 2 with Double Time |
| Magic, hearts | none, 3 hearts | same | same |

### Sums (updates; 20 = 1 s)
- A: saves 361 (Mikau song) + 50 (Woodfall) = 411. Costs 200 to 399 (owl to Mikau), 95 to 150 (longer swim), 0 to 60 (swamp), -30 to +60 (Zora Hall now against the cape later). Net +146 to -258, middle about 0.
- B with time stop: saves 430 + 50. Costs 184 to 289 (third round), 95 to 150, 0 to 60, -30 to +60. Net +231 to -79, middle about +4 s. Needs one bomb more. On paper only, not played.
- B with Double Time at Mikau: pirates at night, -31 s: loses. With one more Double Time in Snowhead Temple (249 (m)) net +8 to -2 s on paper, but then the last night starts at the pirates and only about 9.1 minutes of free play are left before the moon falls. Inverted Song of Time to be safe costs 271 (m) and eats it. Not worth it.
- Only the timing changed (Mikau skipped on day 1 without Double Time, Double Time at Woodfall): saves 361 + 50 = 411. The skip costs 545 to 650 with the time stop (third round; the 647 to 742 = 32 to 37 s used before were absolute, from letting go of Mikau, not on top of Double Time): loses 7 to 12 s.
- Double Time to day 2 in Zora Hall, day 2 -> night 2 at Woodfall: saves 2.5 s, pirates at night: loses.
- Inverted time: only slows the clock, 13.6 s for the song. No use here.

### Not tested
Order A was not played in one piece. Not measured: human recoil swim speed, Zora swim speeds, Zora Hall detour, the swamp without Zora. A runner who can swim from the owl to Mikau on the beach in well under 10 s could make A a save of a few seconds.

Scripts: work/wf/ (soar1 soaring on the free update, void1 and gb1 water, gb6-gb10 Mikau, s1 Double Time costs, tur, tur9, tur10 pirates, ld walks and loads, isot songs in a dungeon). States in wf/states; the scripts look for them in the emulator's runs folder.

## Cheapest reload for Mikau with day 1 kept (third round)
Verdict: none beats Double Time enough. "Mikau on day 1, Woodfall by day" stays a loss: 7 to 12 s with the time stop, 0 to 2 s with a superslide that has to fit a short window (estimated, not played).
Budget: the reload must cost under 411 updates (20.5 s) from letting go of Mikau to standing next to him on the beach. Double Time costs 361.

| Reload | Cost from letting go | Works? | How known |
|---|---|---|---|
| Double Time | 361 | yes, night 1 | observed |
| Zora Cape and back, plain running | 198 + 45 load + 53 back to the exit + 85 load + 146 = 527 | only if his scene is held back: he touches ground first | legs observed one by one |
| Same with time stop | 545 to 650 (81 + about 40 before the run; low end runs backwards) | known method | estimated from measured legs |
| Same with a superslide out | 410 to 446 | must reach the exit before he touches ground | estimated, about 18 units per update assumed; two tries at a scripted superslide failed because the bomb never came out |
| Out of bounds swim, Link last arrived by soaring | way there + 47 + 399 | comes back at the owl statue: always over 411 | observed / added |
| Out of bounds swim, Link last arrived through the ocean edge | 217 before + way there + 47 + 63 | reload works, Mikau lies on the beach, Healing gives the mask, day 1 kept. Way there must be 84 or less to break even; running is 112 to 152 | observed, Link put behind the wall by memory |
| Dying | 216 + 63 or 399 | no: everything stands still while Link dies, he never touches ground (3 of 3) | observed, hearts set to 0 by memory |
| Deku in deep water | - | no reload, Link is put back on the last dry spot | observed |
| Goron | - | would reload, but no Goron Mask at this point, and Link comes back at the owl | read in the code |
| 18:00 passing by itself | - | no reload, his scene waits 61 updates and then plays (697 more) | observed, clock set by memory |
| 6:00 passing by itself | about 185 | reloads, but it is day 2, and he had not touched ground | observed, clock set by memory |
| Grotto, fisherman's side, spider house, lab | - | further away than Zora Cape (over 1800 units, Zora Cape 1500) | map data |

### Where Link comes back
- The place is where he last entered the area: after soaring the owl statue (-2881, 15, 3978), 399 updates from the beached Mikau.
- The far edge of the ocean is an exit into the same area, to (-804, -17, 4442) on the beach, 63 updates from the beached Mikau. Plain swim from the owl: 170 + 85 load + 169 to Mikau, against 207 directly = 217 more.

### Window
Mikau always moves along the same line, whatever side Link pushes from, so he cannot be landed nearer to an exit. After letting go the touch came after 1 to 51 updates in these runs; the bob repeats every 128. About 77 is a normal good case; more needs him placed to a fraction of a unit. The nearest hole in the map is 112 updates away (running backwards) and the exit about 139. Both too far without a superslide or time stop. If his scene starts first, neither the exit nor the void answers.

### Side find: out of bounds without items
West side of the tunnel to Zora Cape, just behind the beach wall. From about (-560, 73, 5990) or (-540, 71, 6050), hold Z and side hop or backflip west: Link passes the slanted wall, falls into the water outside and voids 12 to 16 updates later, control after 45 more. 9 voids in about 1500 random tries from places set by memory. The all masks route has an "out of bounds void method" with bombs; its video was not seen, it may use the same spot. No save in any%. Scripts work/wf/tun.py, good1.json, good2.json (exact buttons).

### New net sums
- Only the timing changed: time stop -7 to -12 s; superslide 0 to -2 s; out of bounds -1 s or worse, only with a way there of 100 or less.
- Order B (Woodfall before the coast, Mikau on day 2) gains more from a cheap skip: time stop +12 to -4 s, superslide +18 to +6 s. Both on paper: the superslide in the window and the whole order were not played.
Scripts: work/wf/v1, v2, w1, w2, w3, rl, ss, holes, map, walls.
