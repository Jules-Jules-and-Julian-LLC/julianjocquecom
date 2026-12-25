# Two tricks anyone could try: the staring guard and the throwing spider man

Status, 25 Dec 2026: **both work in the real game** (US version in an emulator, buttons only). Not tried on a console. The Mirror Shield finish was only read.
Reader's finds c114-0 and c135-0. The tables further down are from the earlier run of the game's code on a PC in made-up rooms.

## In the real game

Tried on 25 Dec 2026 with `machine/real/play_boss-and-spider.py`. Results: `machine/real/results/boss-and-spider.json` and `boss-and-spider-2.json`.

**The staring guard, in the real throne room.**

- Nut at a guard who swings, one slash 0.6 s after he turned blue: the other guard stood and stared for the whole 60 s watched, 6 of 6. He then fell after 3.5 s of
  slashing without fighting back. Kokiri and Gilded Sword both work.
- Control: nut without a slash, or a slash after 1.3 s: no staring at all.
- The window is the one below: press B 0.35 to 1.05 s after he turns blue.
- You do not have to pull the guards apart. They come at you side by side, 105 to 120 units apart. Run at one, throw the nut as he starts his first swing from about 45 to
  130 units away. The script caught exactly one guard in 12 of 40 tries.
- **With the Gilded Sword a guard falls after two slashes.** Slash the first one once and then leave him alone. If he falls, the other one wakes up.

**The throwing spider man, in the real entrance room.**

- 25 pounds (3 min 50 s), then a walk from the middle of the room straight at him: Link moves 370 units in one frame and lands in the entrance passage. **He throws you out of the
  front door.**
- Control: the same walk after 0 or 5 pounds does nothing. After 20 pounds: 120 units, still inside.
- The room is a closed box, 480 wide. From the wrong side the throw ends at a wall after 220 to 280 units. 28 walk-ups from seven directions: 13 ended outside, none went through a wall.
- He hangs 200 units above the floor, close to the back wall, left of the inner door.

## Short version

- **The staring guard (Igos du Ikana, first phase): worth an evening.** Stun one guard with a Deku Nut. Hit him about one second later. The other
  guard stops, stares at him and stops fighting. Normally that lasts one second. In the run it lasted as long as we watched, ten minutes, in 20 of
  20 fights. He does not swing, block or back off, and you can cut him down freely. The guard you hit keeps fighting, so the phase is **not safe**,
  it is a duel.
- **The throwing spider man (Swamp Spider House): a good clip, no known use.** After 25 Goron pounds, one every 9 seconds, he throws Link
  up to about 650 units in a single frame, in the real house out of the front door. It went through no wall: 0 of 480 tries.

## Try it: the staring guard

You need a sword and Deku Nuts. Bow optional.

1. Burn the curtains first if you want the light in the room. The glitch does not need it.
2. The flash of a nut reaches 100 units and must not catch both guards. They walk side by side 105 to 120 units apart, so aim at the outer side of one.
3. Stand about 70 units from one guard, face him, and throw the nut **while he winds up or swings**. If he is just standing and facing you, he
   lifts his shield and the nut does nothing.
4. He turns blue. Step up to him. Wait until **about one second** has passed since he turned blue, just before he starts to shake his head.
5. Slash him once. Not earlier than 0.75 s, not later than 1.4 s.
6. Look at the other guard. When his current move ends he stands still with his head turned to the one you hit.
7. Go to the staring guard and slash him until he falls. Then finish him with the light as usual. Do not hit the first guard again.

**It worked if** the other guard is still staring after three seconds. **It did not if** he comes back after about one second: that is the normal
pause. Try again with the next nut, there is no harm in it.

## Try it: the throwing spider man

1. Enter the Swamp Spider House with fewer than 30 tokens, or he is gone. Find the cursed man on his thread.
2. Go Goron, in the same room, in the corner near the entrance passage: over 160 units (two Goron heights) from him, so he stays up. A magic refill is not needed.
3. Hold A to curl up, press B: ground pound. He is stunned at any distance.
4. Wait until he has **finished spinning**, then pound again. That is one pound every 9 seconds. Do it 25 times, a little under 4 minutes. Do not leave the room.
5. Take the mask off if you like. Every form gets thrown.
6. Stand in the middle of the room, level with the front door, and walk straight at him. He drops down when you are 160 units away.
7. Keep walking. As he touches down, Link is gone from the spot: in the entrance passage and out of the door, or flat against a wall if you came from another side.

**It worked if** Link jumps away from him by more than his own length with nothing touching him. His looks do not change.

## What makes it fail

Guards:

- **The hit comes after 1.4 s.** The game has cleaned up by then. Too early, before 0.75 s, he cannot be hurt yet and the hit is ignored.
- **The nut caught both guards** and you hit only one: 0 of 36. Hitting **both** in the window with one quick spin worked: 4 of 4, one of them stuck.
- **The hit knocks him down.** Then the pause ends by itself. He has 6 health. The Kokiri Sword takes 1, the Gilded Sword 3, a plain arrow 3.
- **An Ice Arrow as second hit.** It freezes him anew instead of hurting him. Plain, Fire and Light Arrows work, on frames 21 to 28.
- **It ends** when either guard falls (30 frames later), or when a later stun on either of them runs its full course.

Spider man:

- **Pounding faster is worse.** A pound while he still spins only stuns him again and adds nothing. Mashing B for 4 minutes gave 133 pounds and a push
  size of 22. One pound per spin gave 477 with 32 pounds.
- **Leaving the room** resets him.
- **Walls.** In a small room the throw ends at the wall.

## What the run showed

**Guards.** Real Igos and both guards, real Link moved by stick and buttons, real Deku Nut, 60 fights. The nut caught one guard alone in 24. A hitting
move could be placed in 20 of those. The next 60 seconds, Link staying near guard A and not hitting again:

| | B stares | B swings | A swings | Link loses |
|---|---|---|---|---|
| no stun | 0 s | 28 | 29 | 19 hearts |
| nut only (normal) | 0.9 s | 27 | 28 | 18 hearts |
| **nut, then sword in the window** | **60 s** | **0** | 28 | 14 hearts |
| the same, but the game's leftover note wiped by hand (control) | 0 s | 28 | 28 | 19 hearts |

Link does not defend himself in this test. The hearts only show that one guard less still leaves you a real opponent.

- **Window:** the hit counts on frames 15 to 28 after the stun: 14 frames, 0.7 s. Every hit there worked, every later one failed. In the run B had to be
  pressed on frames 7 to 21, because the slash takes 7 to 8 frames to arrive (blade position is ours). By hand this is easy: aim for one second.
- **Free kill:** the staring guard fell in 20 of 20 fights after 10.5 s of slashing. A normal guard fell in 12 of 20, after 46 s, and spent his time
  behind his shield.
- **Dueling the other one:** guard B did not swing once until A fell, then woke up 30 frames (1.5 s) after the fall. A fallen guard gets up after
  7.5 s, so for the light you have the second guard back on you for 6 of them. This is why cutting down the staring one first is better.
- **Fire Arrows:** a Fire Arrow works as the second hit: draw at once after the stun, let go about a second later. A pause as long as part of the
  curtain scene (240 frames, set by hand) did not wake the staring guard. A Fire Arrow is not the final blow: a fallen guard only dies from reflected light.
- With all guard animations at half and at double length the window and the 60 s were the same.

**Spider man.** Real cursed man, real Goron pounds from 500 units away, flat floor, thread 200 up. All throws are for one frame.

| Pounds | Time | Push size | Throw when Link walks up (all forms) |
|---|---|---|---|
| 0 | | 15 | none |
| 10 | 1.3 min | 40 | none to 25 units |
| 20 | 2.6 min | 121 | 104 to 183 |
| 30 | 3.9 min | 378 | 824 to 954 |
| 40 | 5.2 min | 1218 | 3077 to 3474 |

- Forms hardly differ. All of them, Deku included, are reached, because he dips to about 26 units above the floor as he lands.
- The throw is up to **three times** the push size. He has three push areas and all three shove in the same frame. Standing to his side gives most.
- Control: 30 pounds, then the sizes set back by hand: no throw.
- **Walls** 0, 1, 5, 10, 20, 40, 80 and 160 thick at 340, 420, 600 and 900 units, 20, 30 and 40 pounds, five forms: **0 of 480** through. The
  game draws a line from the old spot to the new one, and the wall stops it. A closed door is the same kind of obstacle (read, not run).
- **What he does fly over:** low walls and ledges up to about 16 units for a Goron and 18 for human Link, and a bottomless gap 460 wide.
- **Corners:** thrown into a sharp corner of 50 to 65 degrees, Link ended up outside in 10 of 120 tries. In corners of 30 to 45 and of 70 degrees or
  more: 0. Running into the same corners: 0. No such corner is known in that room.
- **A faster but costly way, Goron only:** pound once next to him, then keep touching him while he spins. Each touch starts the next spin at once: size
  378 after 1 min 45 s, for 15 hearts. Human Link was knocked away and got nowhere.

## Code trace

Guards, `ovl_En_Knight/z_en_knight.c`:

- `:1405-1420` a stunned guard writes his name into one shared note (`sTargetKnight`) from the 8th frame and wipes it on the 29th, but only if he is still stunned.
- `:3057`, `:3093-3118` a stun gives 15 frames in which no hit counts. `:3144` a damaging hit then ends the stun early. Nobody wipes the note.
- `:3692` any guard who is between moves and finds the note goes into `EnKnight_LookAtOther`; `:1824-1829` that ends only when the note is empty.
- `:3749` blocking needs a flag that staring never sets, so he cannot block. `:3750` a thrown nut makes a ready guard block.
- `:1553-1558` a falling guard writes the note again and wipes it after 30 frames. `:3172` only reflected light kills a fallen guard.
- `z_en_arrow.c:425`, `z_en_m_fire1.c:44` the nut's flash: 100 units round, 100 high.

Spider man, `ovl_En_Ssh/z_en_ssh.c`:

- `z_player.c:19437` a pound sets one flag for the whole room; `:583` he checks it without any distance.
- `:278` a stunned man cannot be stunned again; `:327` after 120 frames the spin starts, 30 frames long.
- `:839-860` the sizes are changed at the start and the end of a spin; `:285-309` each change multiplies the **current** size. 0.75 x 2 x 0.75 = 1.125 per spin.
- `:614-645` three push areas; `z_collision_check.c:3076-3102` each one moves Link by its whole overlap; `z_actor.c:1214` in one frame.
- `z_bgcheck.c` `BgCheck_CheckWallImpl`, called from `z_player.c:11708`: the line test, 26.8 above the feet at the new height. Link's pull to the ground lowers it, which fits the 16 to 18 units above.
- `:516` the touch counter goes below zero and wraps to 255, so touching him keeps restarting the spin.
- `:690` he is gone with 30 tokens.

## Still open

- Guards: Zora fins, a Deku spin and the Zora barrier stun too by the damage table. Fins should pick out one guard better than a nut. Not run. The finish with light was not played.
- Spider man: his room has no gap, low rail or sharp corner, so the throw has no known use beyond leaving the house.
