# Leave a rotating room before it turns, and come back to it upside down

**Status, 25 Dec 2026: does not work in the real game** (US version in an emulator, buttons only). The door does beat the turning scene, but the room is upright again when Link comes back.
Everything from "Short version" on is from before that: the game's own code run on a PC in a **made-up room**. Where it differs, the next section counts. Not tried on a console.
Reader's find c056-0 (`audit/raw/`).

## In the real game

Tried on 25 Dec 2026 in the block room of the inverted temple (room 5, door to room 6) with `machine/real/play_c056-0.py`. Result: `machine/real/results/c056-0.json`.

| | Room when Link sees it next |
|---|---|
| Arrow hits, Link leaves by the door in the gap | **upright** |
| Arrow hits, Link stays (control) | shakes and turns over |

- **The gap is real and as long as we said:** R on update 1, 2, 3 or 4 after letting go of C, then A on updates 3 to 7, 4 to 7, 5 to 7 or 6 to 7. The far shot across the block room is free.
- **Why nothing comes of it:** the note "this room is upside down" is switch 120 in the block room and 121 in the falling-rock room. The game wipes switches 96 to 127 whenever a room is
  unloaded (`z_actor.c:3302`). That happens when the door shuts, so the note does not stay.
- Both rotating rooms are in the **inverted** temple only. The note cannot carry over to the other one.
- Set by memory: items, and Link's start in the room. The falling-rock room was not played.

## Short version

Stone Tower Temple has two rooms that turn over when a light arrow hits the sun switch. The game writes down "this room is upside down" on the
very frame of the hit. The turning itself waits for its cutscene, 3 frames later. If Link opens a sliding door in that gap, the door wins. The
room is unloaded before it ever turned, but the note stays. When he comes back, the game builds the room upside down around him, while he
walks in at the old height.

It works in the run. **The gain is small as far as we can tell.** It skips the turning scene (5.6 seconds) when you were leaving anyway. It
also puts Link at a doorway the turned room normally carries up to its ceiling. Whether that leads out of bounds needs the real room.

## Try it

Try the **block room** first (room 5 in the original file names), at either of its two doors. It has a switch at each end. You need the bow,
light arrows and magic.

1. Stand in front of a sliding door with your **back to it**, close to it (within 49 units, about one Link height) and in line with its middle.
2. Hold the C button with the light arrow. Aim at the sun switch over the **far** door, about 13 degrees up. Do not use Z.
3. Let go of C and tap **R** in the same moment. R leaves the aiming view.
4. Pull the stick back toward the door and press **A** at once. All of this has to fit in 7 frames (0.35 seconds) after letting go of C.
5. If the door opens, walk through and wait until it has closed behind you.
6. Turn round, open the same door and walk back in.
7. Look up: the room should be upside down, with no shaking and no cutscene. Leave again by the same door, or shoot a switch to turn it back.

**What you should see:** a door that opens instead of a room that shakes. If it shakes, A was late. If nothing happens, the arrow missed.
If Link rolls instead, A came before the door offered itself.

**The steep version.** Stand sideways to the door, draw the bow, turn to face the door and aim almost straight up (70 to 76 degrees) at the
switch above it. Let go, R, A. No turning round, but only 5 frames (0.25 seconds).

## What makes it fail

- **Drawing the bow while facing the door.** Link does not go into the aiming view while a door offers itself (`z_player.c:4262`). In the run
  he had to be turned 70 degrees or more away from it when he drew. Once the bow is up he may turn to the door.
- **Leaving the aim with B.** Link draws his sword and the door ignores A for 3 frames. Only one timing worked. Use R.
- **A too late.** Two frames after the hit is the last chance. On the next frame the cutscene owns Link.
- **Something in the way.** The far shot crosses the whole room, 690 units, in the middle. If something stands there, use the steep version.
- **A door that is locked or barred.** It has to be one that opens at once.

## What the run showed

Frame 0 is the last frame on which C is held, frame 1 the first without it. 20 frames are one second.

| Shot | arrow hits | shaking would start | A works on frames |
|---|---|---|---|
| Switch above the door, R on frame 1 | 3 | 6 | 2 to 5 |
| Same, R on frame 2 / 3 / 4 | 3 | 6 | 3 to 5 / 4 to 5 / 5 |
| Same, B instead of R | 3 | 6 | 5, only with B on frame 2 |
| Block room, back to the door, far switch, R on frame 1 / 2 / 3 / 4 | 5 | 8 | 3 to 7 / 4 to 7 / 5 to 7 / 6 to 7 |
| Falling-rock room, back to the door at +435, far switch, R on frame 1 to 4 | 6 | 9 | 6 to 8 |
| Falling-rock room, door at -435, switch in front of it, R on frame 1 | 3 | 6 | 3 to 5 |

A before the hit is fine too: the arrow keeps flying while the door opens.

**The block makes the gap longer.** The room does not ask for its cutscene until the block lies still (block room only; R on frame 2).

| Block | lies still on frame | last A |
|---|---|---|
| at rest | - | 5 |
| push starts just as C is let go | 32 | 34 (1.7 s) |
| push started 10 / 20 frames earlier | 22 / 12 | 24 / 14 |
| falls 110 / 200 / 450 units | 13 / 17 / 27 | 15 / 19 / 29 |

These block runs were set up by hand: the rig placed and pushed the block, with Link already at the door. One push is 32 frames, and Link
still has to let go, draw, shoot and reach the door, so it is a help only if the block stands near a door. After a normal turn it is no
help: the block was down only about 4 frames after Link could move again.

**The turned room, by the numbers in the file** (heights from the middle of the room):

| | upright | turned by the cutscene | after this glitch |
|---|---|---|---|
| Door Link uses | -170 | +170, upside down | opens at +170, comes down and shuts at **-170**, upside down, still works |
| Other door | -170 | +170 | +170, 340 units (7.5 Link heights) up, cannot be reached on foot |
| Sun switches | +45 | -45 | -45 |
| Block | in its pit at -280 | falls from +280 | falls from +280 |
| Link | -170 | falls with the room | walks in at **-170**, through whatever is there |

A door walk ignores walls, so a wall behind the door does not stop him. Where he ends up depends on the turned floor, which is the old ceiling:

| Made-up ceiling | Turned floor | Link |
|---|---|---|
| 170 | same height as the door | simply stands in the room |
| 200 or 260 | 30 or 90 below | drops onto it |
| 140 | 30 above | is lifted onto it |
| 110 | 60 above | **falls out of the world** |

So it leads out of bounds only if the turned floor is well above the doorstep, somewhere between 30 and 60 units or more. That means a low
ceiling, less than about 140 above the middle of the room. In the falling-rock room this looks ruled out: its rocks start at +194, so the
ceiling is at least that high and Link just drops a little.

Inside, a second light arrow turned the room back normally: both doors ended at -170 and Link was unharmed.

**Control.** Same buttons, but the note was held back until the shaking starts: the door opened the same way, and the room was upright on the way back.
**Normal play** (shoot and wait): shaking from frame 6, turning from 31, Link free again on frame 118.

**Can it lock up?** Yes, but only if the next room takes long to load. Then the door scene ends while the old room is still there, the turning
starts with Link in the next room, and the door deletes the room before it can give him back control. He stood frozen for good. In the
run 20 frames of loading were safe and 30 (1.5 seconds) locked. Normal loads should be far shorter. It also needs the turning scene to have no
fixed length, which is in the game file. Save first.

## What a player gains

- **Skipping the scene.** If you leave through a door anyway and want the room turned on your next visit, it saves about 113 frames, 5.6
  seconds. Going straight out and back in saves about 1.6 seconds at best, before loading times. No known route was checked for this.
- **A working door at ground level in a turned room.** Normally that door goes up to the ceiling with the room.
- **Perhaps out of bounds** in the block room, if its ceiling is low. Unknown.
- The note may outlive the visit: flags numbered below 64 are kept, and the upright and the inverted temple share them. The number is in the game file.

## Code trace

- `z_bg_ikana_rotaryroom.c:752-770`: the hit flips the saved flag at once. `:774-784` waits for the block. `:789-801` asks for the cutscene, and only
  when it is granted starts to shake. Nothing ever puts the flag back.
- `z_player.c:4262` (no aiming at a door), `:16039` (R or A leaves the aim), `:5397` (no door while a weapon is changed), `:6805-6834` (door wins if the door
  scene is next in line), `:12904` (controls are off during the door walk).
- `z_eventmgr.c`, `CutsceneManager_MarkNextCutscenes`: the lowest number wins the line. The door has 32764, so the turning beats it as soon as
  it has asked. That is why A on hit + 2 is the last frame. The run gave the turning scene the number 10; the real one is in the game file.
- `z_play.c:1513-1514`: the line is settled once per frame, after everything has moved.
- `z_door_shutter.c:503-530` closes the door once Link is 50 units past it, and `:551-585` then drops the old room.
- `z_bg_ikana_rotaryroom.c:709-713` builds the room at 180 degrees if the flag is set. `:184-237` moves each door near its normal place to the turned place.
  It changes where the door *is*, not its home height, so an opening door comes back down to -170 (`z_door_shutter.c:443`, `:604`).
- Door camera: 35 updates (`z_camera.c:6727-6885`). The rig counts them; the camera itself was not run.

**Which rooms.** The object's two shapes are called `m2_IKA_room05` and `m2_IKA_room06` in the original names (`assets/xml/objects/object_ikana_obj.xml:31,35`).
Shape 0 is the block room: doors at x -375 and +375, switches at both ends. Shape 1 is the falling-rock room: doors at -435 and +435, one switch by
the -435 door; its +435 door is never carried along (`:125`), so that one is made to be used both ways. Both temple scenes have rooms numbered 0 to
11. That the shapes stand in rooms 5 and 6 of both is what the names suggest, not something the source proves.

## The same mistake elsewhere (read only, nothing run)

| Place | Saved before the scene? | Worth it? |
|---|---|---|
| Stone Tower's big flip (`z_obj_wturn.c:44-73`) | **Partly.** The emblem saves its flag when its own scene starts. The flip sees the flag later and waits for a second scene | Best of these. Leaving in the 2 or 3 frames between the scenes should leave the flag set, and the flip would start when you come back. The game clears the flag for the Song of Soaring, so its makers knew of one such exit |
| Snowhead's pillar (`z_bg_hakugin_post.c:841`) | **Yes**, on the punch | Goron must stand at the pillar, not at a door. Would only skip a scene |
| Snowhead's ice switches (`z_bg_hakugin_switch.c:273-283`) | **Yes** for one kind | Same |
| Stone Tower Temple's punched pillars (`z_bg_ikana_dharma.c:152-160`) | **Yes** | Same |
| Ikana Castle's bombed ceiling part (`z_bg_ikninside.c:120`) | **Yes**, but it also opens at once | Nothing |
| Great Bay Temple's pipes (`z_bg_dblue_movebg.c:510`) | No, saved when the turn is finished | Nothing |
| Woodfall's flower (`z_bg_numa_hana.c:218-221`), light switches (`z_obj_lightswitch.c:190-192`), floor switches (`z_bg_f40_switch.c`), owl statues (`z_obj_warpstone.c:98`) | No, saved when the scene starts | Nothing |

## How sure this is

- **Ran:** everything in the tables under "What the run showed", with Link moved by stick and buttons, except the block's push and start height.
- **Made up:** walls, floor, ceiling, the next rooms, load time (0 frames unless said), the turning scene's length and its place in the line, and where
  the arrow leaves the bow (44 units up and 20 along the aim). A different start point can shift the aim by a few degrees. Animations are blank.
- **By hand:** not measured. R and A are different fingers' work, so 7 frames is a fast but ordinary roll; expect several tries.
- **Known already?** Not among the 300 entries of our catalogue. The nearest are flipping Stone Tower without Elegy and using
  chests of the other orientation; neither separates a room's saved side from what is shown. Web searches on 25 December 2026 turned up nothing.
- **Needs the game file:** the ceiling and walls of both rooms, whether the far shot is free, which doors open at once, the flag number, the scene's
  length and priority.
- **Rerun:** `leads/harness-flipped-room/run.sh` (gcc with 32-bit support, under a minute), output in `results/run.txt`.
