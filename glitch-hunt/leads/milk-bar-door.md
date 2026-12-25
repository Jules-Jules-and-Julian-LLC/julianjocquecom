# Use the town's doors from anywhere, after the Milk Bar talk (c086-0)

Status: **works in the real game** (US version, emulator, 25 Dec 2026, buttons only, with control runs). Not yet tried on a console.

At night, talk to the Milk Bar door in East Clock Town with Romani's Mask on, but do not let the door pull Link in. From then on every wooden
door in East Clock Town works from any distance and any height. Turn to face one, press A, and Link is at that door. On night 3
that takes him straight into the Mayor's Residence from half the town away.

## In the real game
Run it: `python3 machine/real/play_milk_bar_door.py`. What it showed:
- **Night 3, anywhere north of the Milk Bar's wall, facing north: A puts Link inside the Mayor's Residence.** Tried from 1,061 units away; any facing within about 67 degrees of north works.
- **Any night, Romani's Mask back on, facing north from the south of town: the Milk Bar pulls Link in with no button.** Tried from 1,077 units away.
- Any night, north of the Milk Bar's wall, facing south: A puts Link on the Milk Bar's doorstep. From across town, closed shops answer with their text.
- Without the trick, the same walk and the same buttons do nothing.
- **Wrong before: the Stock Pot Inn's upper door cannot be picked.** Doors that face the same way compete and the last in the town's list wins. The real order is Inn front, Inn
  upper, Treasure Chest Shop, Shooting Gallery, Honey & Darling, Mayor's Residence, Milk Bar, so the Inn always loses. Read what is said about the Inn below with that in mind.

Commands: `cd leads/harness-milk-bar-door && ./build.sh && ./build/door all` (or one part: `demo`, `spots`, `window`, `order`, `height` ...). Saved output: `harness-milk-bar-door/results.txt`.

**What was run:** the game's own door, door timetable, player (A button, mask, shield, sword, exits), clock, cutscene-manager and collision
code (US version), unchanged, compiled for a PC. **Made up:** where the doors stand, the walls and floors, the camera, how long the text takes to
appear, and how far Link walks through a door. **Not run:** a console, an emulator, or the real East Clock Town, whose layout is only in the game file.

---

## Short answers
- It works in the code. Control run: far from every door, A does nothing. After the trick, same button: Link jumps 2,180 units to the Inn's upper door and that exit is taken on the same frame.
- The easiest way out of the bar's pull is not frame-perfect. Hold R through the text, then press a Deku Stick button and let go of R while running off.
  R may come up from 1 frame before to 4 frames after the C press: 6 frames, 0.3 seconds. It worked from all 100 standing spots and facings tried.
- When to do it: 22:00 to 05:00, any night. It lasts until you leave East Clock Town or until 06:00, so at most 6 minutes (18 with slowed time).
- Closed shops stay closed: from the front you only get their text.

## Try it
1. Night in East Clock Town, any time from 22:00 to about 04:45. Be normal Link with a shield, wearing Romani's Mask. Put Deku Sticks on one C button and the mask on another. Save first.
2. Stand at the Milk Bar door and press A. While the text is up, hold R and keep holding it.
3. Press A to close the text, still holding R. Link stands behind his shield instead of going in. Wait a second.
4. Push the stick away from the door, press the Deku Stick button, and let go of R right after it (within a fifth of a second). Link runs off with the stick in his hand.
5. Take the mask off with its C button before you face the bar again.
6. Walk anywhere in East Clock Town and turn slowly on the spot until the A button says "Open" although no door is near.
7. Press A. If you get a shop's "closed" text, or nothing, turn a little and try again. On night 3, stand north of the Milk Bar and face north.
## What you should see
- **It worked:** the A button says "Open" in the middle of the street. A closed shop answers from across town, or Link is suddenly at a door and the screen changes to the place behind it.
- **It did not:** Link walks into the Milk Bar. R came up too early or too late. Go back out and start again; leaving the town clears everything.
- **Funny side effect:** with the mask back on (before 05:00), the bar pulls Link in from anywhere in front of it as soon as he faces it, with no button pressed.

## Other ways past the door
| Way | How exact | If you miss |
|---|---|---|
| R, then Deku Stick or Great Fairy's Sword on C | R up from 1 frame before to 4 after the press | you go into the bar; walk out and start again |
| R, then draw the sword with B | R up within 1 frame of B, either side; B only works about 0.6 s after the text closes | same |
| Press A and a mask's C button together at the door (Romani's Mask itself, or any ordinary mask to swap to) | both on the same frame, 1/20 s | C first: harmless "not a member" text, put the mask back on and retry at once. A first: hold R and use the first way |
| Hold R until the clock passes 05:00, then let go | none. From 04:54 it takes 5 seconds, from 04:45 11 seconds | cannot miss, but only one game hour is left (45 s) |

What does not work: taking the mask off while holding the shield (the game refuses), or on the first free frame without R (the mask comes off, the
door still pulls him in). The ocarina and the transformation masks do not work in the A + C version. Goron, Deku and Zora Link cannot start the trick, but any form can use the doors afterwards.

## The doors
What each door answers while the trick can be active (the game's own timetable code, run for all three days):

| Door | From its front, 22:00 to 06:00 | What it gives |
|---|---|---|
| Stock Pot Inn, upper door (**never picked in the real town**) | open every night | into the Inn from the street, no key, no climb. Useful for the midnight meeting with Anju and the hand in the toilet (00:00 to 06:00) |
| Stock Pot Inn, front door (**never picked in the real town**) | nights 1 and 2: closed without the Room Key. Night 3, or with the key: open | same, ground floor |
| Mayor's Residence | nights 1 and 2: closed. Night 3: open | saves the walk |
| Milk Bar | mask on: pulls Link in until 05:00. Mask off: text only | quick way back |
| Treasure Chest Shop, Honey & Darling, Town Shooting Gallery | closed every night | nothing |

The Inn's front door, the Mayor's Residence and the Milk Bar are named as doors of this scene in the source (Gorman's timetable, `z_en_gm.c:372-398`).
The others are from their timetables' names and ordinary knowledge of the town.

**Which door answers.** A door fits when Link faces it within 67.5 degrees. If several fit, the last one in the scene's door list wins. If a
closed door comes last while an open one also fits, A does nothing although the button says "Open". The real order is only in the game file.

**From behind a door** (standing on the far side of the line its wall makes): there is no opening-hours check, so closed doors open too. But Link
is put behind the door and walks out to its front, and the exit is not checked during that walk. So it brings him to the shop's doorstep, not inside.

**Out of bounds?** Only from behind, because there Link keeps his own height:
- Higher than the door: he comes out in the air and drops to the street (run: 400 units up).
- Up to 50 units lower than the door's floor: the game lifts him onto it (run: 40).
- Lower than that: he arrives below the door's floor (run: 80 and 300 lower). In the real town that is under the street or inside a building. This is the most promising
  part and cannot be judged without the map. Careful: the game stores that spot as the place to come back to after a fall (`z_player.c:15888`, read, not run), so it could trap Link. Save first.

## Limits
- The trick cannot leave the scene. Every new scene loads the door code afresh with the flag cleared (run with the game's own loader on a made-up file). At 06:00 the "Dawn of" screen
  reloads the town too (read in `z_en_test4.c:453-472`, not run).
- I looked for the same mistake elsewhere: a scan lists 359 shared variables not marked constant in 105 actor files. I read how the ones in door, chest, lift and talk code are used, and none of them switches off a distance test. Lists and structures were not scanned.

## Cannot be known without the game file
Where the doors stand and face, their order, which spots lie behind a door's line and how high they are, how far Link walks through a door, and whether anything else stands in the way at the bar.

Cause: `sDoorIsMilkBarMember` (`z_en_door.c:430`) is one variable for all wooden doors. The member text sets it (458-460), nothing clears it, and it replaces the distance test (486). `Player_Door_Knob` (`z_player.c:6717`) checks no distance either.
