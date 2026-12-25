# Three Epona tricks: the far-away mount, mounting through a fence, and riding her before the song

Status, 25 Dec 2026: **two of the three work in the real game** (US version, emulator, buttons only, with control runs): mounting through a fence, and the
far-away mount. **Riding her before the song does not work**: the real pen keeps Link just out of reach. Not yet tried on a console.
Reader's finds c103-0, c103-3 and c102-1. The first trick is mostly **known**: players steer Epona while off her back (ZeldaChaos), and a GameFAQs post on the 3DS remake says A puts Link back on her from afar. Not found: that she crosses an exit without setting it off.

## In the real game
Run it: `python3 machine/real/play_epona-tricks.py`. What it showed:
- **Through a fence: works.** Milk Road, day 1, the closed gate towards the back of Gorman Track. Epona stood along the gate, Link against the other side, level with
  the middle of her body. A: he is on her back. A again: he gets off on her side. At her head, or two steps back from the gate, A does nothing.
- **Far-away mount: works.** Ocarina on her back, B to cancel, and Link hangs in the air. The stick took Epona alone over the exit to Gorman Track, and the area did not
  change. A put him on her back, 1,419 units away and beyond the exit. Riding her over the same exit changes the area. Here the C buttons on horseback were switched on by
  memory; a real owl save gives them too, see below.

**The C buttons from a real owl save: works.** (`machine/real/play_c103-0.py`) Save at an owl from Epona's back with the bow on B, then load the file: the C buttons stay on.
Take the ocarina out and put it away, and Link hangs 26 units above the ground while the stick drives Epona. She went 1,774 units away, past the exit to Termina Field, and 850 units
past the exit to Gorman Track. The area did not change. After one press of A he is beside her on the next update and in the saddle after 40 to 60 updates. If she stops on the exit
itself (1,397 units away), the area changes as he mounts. A potion works in place of the ocarina. The owl only talks once Epona stands completely still. Controls: on an ordinary ride
the ocarina button does nothing; after a normal dismount, A from 342 units does nothing.
- **Before the song: does not work.** The pen fence keeps Link 76.7 units from her, and 80.2 at her flank. The game needs 75. A sword swing gets him to 72.7 for a moment, but
  only in front of her, where nobody can mount. Put inside the pen by memory he can mount her without the song, but she cannot get out: about 150 rides at the fence, none over it.
- **No place found where either trick gets Link something new.** The maps of all her areas were searched. Thin walls with ground on both sides only hide dead corners, and
  behind the exits there are only short dead-end strips of road.

## Short version

- **Far-away mount.** With items usable on horseback, start and cancel the ocarina, or drink something. Link leaves the saddle but the game
  still counts him as riding. He hangs in the air and cannot be hit. The stick still drives Epona. Press A: he is beside her in one
  frame and climbs on, at any distance, through walls, over pits, at any height.
- **Mount through a fence.** Nothing checks for a wall between Link and Epona. If she stands side-on against a wall up to **25 units**
  thick (about half of Link's height), he can climb on from the other side, and get off on her side.
- **Before the song (does not work in the real game).** The game never asks for Epona's Song when Link mounts. But the pen does stop him. In the code: if he rides her over an exit, the game
  remembers "he was riding". Nothing happens until he has the song; then he arrives on her in the next place he enters, indoors too.

**What can a runner reach with the far-away mount?** Only places Epona can walk to by herself. In almost all cases he could have ridden there.
The one real gain we found: **a riderless Epona does not set off exits**. She can walk over a loading plane and on to whatever lies behind it, and A brings
Link there without the area changing. In the real maps no exit in her areas has useful ground behind it.

**Easiest to try: the mount through a fence.** It needs Epona, a thin fence, and no glitch setup at all.

## Try it 1: mount through a fence (start here)

1. Find a thin fence or railing that you can walk round. Ground on both sides must be about level (within 30 units, two thirds of Link).
2. Ride Epona along it, leaning gently into it, until she rubs against it. Pull the stick back to stop. She must stand along the fence.
3. Get off on the open side (A).
4. Walk round to the other side as human Link. Stand against the fence opposite the middle of her body and face her.
5. Wait for the mounting prompt on the A button, then press A. No prompt for a few seconds means too far away or not at her side.
6. Press A again to get off.

**What you should see:** Link jumps on through the fence, and gets off on Epona's side of it.

## Try it 2: the far-away mount (US version only)

1. Get "Any Item Epona": ride her **over an area border**, stay on her, ride to an owl statue, save there and load the file. Do not reset or switch the
   console off in between. Put the ocarina on a C button.
2. If Link starts on her back and the C buttons are lit, stop her.
3. Press the ocarina's C button, then B to put it away. Link now stands in the air, about his own height up.
4. Move the stick. Epona walks off without him. Left and right are **her** left and right, whatever the camera shows. The camera should stay with Link,
   so count seconds: she covered about 180 units a second at a trot.
5. Press A. First try it with her in plain sight, then with a fence between you, then out of sight.
6. Next, send her over a loading plane, let her walk three seconds more, and press A.

**What you should see:** step 5, Link appears at her side in one frame and climbs on. Step 6, no area change, and Link beyond the plane.

## Try it 3: Epona before the song (does not work, the pen is 2 to 5 units too wide)

1. Reach Romani Ranch without Epona's Song, as human Link. Go to her pen.
2. Walk round it and stand as close as you can beside her flank, not her head or tail. Wait for the prompt and press A.
3. If you get on, ride her out of the ranch without getting off. If you cannot get out of the pen, try leaving in the middle of Romani's balloon game.
4. You arrive on foot. Come back, learn the song. Do not mount and dismount her afterwards.
5. Walk into the next place, for example the ranch house.

**What you should see:** step 5, Link is on Epona indoors.
If you left during the balloon game, expect dead C buttons and a bow on B until you finish another round (seen in the run for its marker).

## What makes it fail

- **Far-away mount without the owl save.** On a normal ride the C buttons are off. That was our control: nothing happens.
- **The wrong item.** Bunny Hood, bombs, sticks, nuts, hookshot, Lens, Great Fairy's Sword, pictograph box and an empty bottle leave Link in the saddle.
- **As Goron, Zora or Deku** the A button talks to Epona. The talk also brought Goron Link to her in the run.
- **Mounting from her head or tail.** He must be within 30 degrees of straight out from her flank, and may look up to 79 degrees away from her.
- **She fidgets.** Left alone she could be mounted on 1,379 of 2,000 frames, about two thirds of the time. Wait for the prompt.
- **Getting off.** Once Link gets off normally, the link to her is gone, and so is the stored "riding" state.

## What the run showed

Link and Epona were moved by stick and buttons. In the wall tests she was set down at 35 to 36 units; riding along a wall leaves her at 35.

**Which item takes Link out of the saddle** (Epona standing; 20 frames are a second)

| Item | frames until he stands in the air | seconds |
|---|---|---|
| Ocarina, B to cancel | 24 | 1.2 (the real text window may add a little) |
| Potion, milk, Chateau | 99, hearts full | 5 |
| Fish or water poured out | 121 | 6 |
| Goron Mask | 129 | 6.5 |
| Fairy in a bottle | 132 | 6.6 |

It also works while she trots. In every case she then moved 554 units in three seconds of stick, and Link moved 0.

**A at a distance**

| Where Epona was | distance | Link one frame after A |
|---|---|---|
| open field | 96 | beside her |
| open field | 984 | beside her |
| open field | 4,975 (she needed 21 s) | beside her |
| behind a 400 high wall | 857 | beside her |
| across a pit 400 wide and 1,200 deep | 1,146 | beside her |
| on a plateau 500 higher | 1,018 | beside her, height corrected as he sits |
| still trotting away | about 1,300 | beside her |
| Control: normal dismount, then A from 625 away | | nothing |
| Control: saddle link removed by hand after the ocarina | | he drops to the ground, walks normally, A does nothing |

**Exits and damage**

| Test | Result |
|---|---|
| Rider crosses the exit strip (control) | area changes |
| Riderless Epona crosses it, stops 700 beyond, A | no area change, Link sits beyond it |
| Riderless Epona stops on it, A | area changes at once, "riding" is stored |
| Attack on Link for 60 frames, on foot (control) | 1.5 hearts lost |
| The same while he hangs, Epona near or far | nothing lost |
| He hangs for 60 seconds | stays where he is |

**Mounting limits:** 75 units between their middles, 30 units of height. Through a wall: Link's middle stops 14 from it, hers 35, which leaves 26
units; 25 was the thickest that worked. She may be turned up to about 29 degrees away from side-on. Riding along the wall left her 10 to 14 degrees off.
Aim and timing are easy by hand; there is no frame-perfect step in any of the three.

**Before the song:** Epona stood where the game puts her. Link got on through a made-up pen fence whose inner face was 49 units from her middle, not 52.
Ridden over an exit, "riding" was stored. The next area had no Epona. With the song, Link arrived mounted on Milk Road, in the ranch house, in
Clock Town and in the Stock Pot Inn. With nothing stored he arrived on foot in all four. The balloon game started mounted without the song and could be ridden
out the same way.

## Code trace

`z_player.c` and `z_en_horse.c` are in `src/overlays/actors/`.

- `z_en_horse.c:3660-3681`: she obeys the stick as long as her "child" is set. `:687-700`: no check that Link is still in his riding action.
- `z_player.c:16749`: the riding action starts bottle, ocarina and mask actions (`:7794`). They end in ordinary standing.
- `z_player.c:12558` no movement or gravity, `:12614` no damage check, `:12725` the link to her is kept, all because Link still has a "parent".
- `z_player.c:9304-9370`: A copies Epona's position to Link, with no distance or wall test. `:16091`: talking puts him back in the saddle too.
- `z_player.c:12559-12571`: a hanging Link is tested against the floor below **him**; a rider against the floor below Epona.
- `z_en_horse.c:4422-4449`: 75 units, 30 units, 80 degrees, side. No wall. `z_player.c:13445`: getting off does test for walls.
- `z_horse.c:124`: the song is asked for only on arrival. `:142`: before the song she always stands at -1420, 257, -1285.
- `z_en_horse.c:805`: the ranch Epona is neither "may not be ridden" nor "may not jump".
- `z_player.c:6453-6457`: an exit stores "riding". Cleared at `:16797` (getting off), after the Gorman race, the alien defence and a moon crash.
- `z_parameter.c:2239-2273`: C buttons go off on horseback unless B already holds the bow. `z_file_choose_NES.c:2191`: loading a file turns them on.
- `z_bg_umajump.c:110`, `:182`: one kind of fence stands only until the song is learned. The makers did block a way there.

## Still open
- Whether the ranch's exits can be reached in the balloon game. The code of the game itself does not stop you.
- The owl save that lights the C buttons, played by hand.

## How sure this is

- **Compared with** our list of about 300 known glitches and with web searches on 25 December 2026. Steering Epona from off her back and coming back with A
  are described by players. The mounted state indoors is known as Housetrained Horse and Epona Anywhere, both after an owl save. We found nothing on
  mounting through a fence, on riding her before the song, or on a riderless Epona crossing an exit.
- **Ran:** every number above. **Only read:** how the owl save keeps the state, that nothing in the song lesson clears it, and that the first area border is
  what arms it. That last point may be why players report that the owl save works only sometimes.
- **Rerun:** `leads/harness-epona-tricks/run.sh`, about 1 minute, output in `results.txt`.
