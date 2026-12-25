# A Bombchu goes off in Link's hands while the fairy talks, and he is left holding what the blast shook loose

**Status, 25 Dec 2026: works in the real game** (US version in an emulator, buttons only), as a curiosity. No damage, and the thing from the crate lands in his hands. A rupee stays there only
for a third of a second. No way to real SRM was found. Everything from "Short version" on is from before that: the game's own code run on a PC in a **made-up square**. Not tried on a console.
Lead c079-0 (`audit/raw/c079.json`). It belongs to the known family of **Stale Reference Manipulation (SRM)**, and ZeldaSpeedRuns describes this way in too. What we add is the test and its numbers.

## In the real game

Tried on 25 Dec 2026 in the Laundry Pool by day with `machine/real/play_c079-0.py`. Result: `machine/real/results/c079-0.json`. One update is 1/20 of a second.

| Run | Hearts | In his hands |
|---|---|---|
| Text left open, blast, text closed at once | **none lost** | **the crate's blue rupee, for 6 updates**, then it is collected |
| The same, text closed 150 updates later | none lost | nothing, the rupee was collected meanwhile |
| No fairy (control) | half a heart lost | nothing |
| Text closed before the blast (control) | half a heart lost | nothing |

- **The easy way:** stand still and put on the Great Fairy's Mask. The fairy flies to Link by herself. Then take out the Bombchu.
- **What stands there:** no pot. The Laundry Pool has one crate (a blue rupee), in the corner across the water. Link can carry it over the bridge to the fairy's side and put it down there.
  There is also grass, not tried. East Clock Town has two crates; the nearer one is about 160 units from the fairy. Not played.
- **His hands are low** with a Bombchu, so a rupee counts as touched. Nuts and sticks should stay (see below), but nothing in the Laundry Pool is sure to give them.
- **Mushroom:** no pot or crate in the game file holds one. So the "best" case below has no place we know of. Pots in the same room as a ReDead exist in Ikana Castle (two rooms, bombs inside).
  Not played.
- Set by memory: items, hearts, day 1 at 10:00, Link at the way in.

## Short version

Link can hold a Bombchu, touch the Clock Town Stray Fairy and leave her text open. The Bombchu goes off in his hands. It does not hurt him.
Its memory is given back two frames later, but Link still holds the old address, for as long as the text stays open.

If the same blast breaks a pot, whatever falls out can be put at exactly that address. When the text is closed, Link walks off
carrying it over his head. He never picked it up.

**In Clock Town this is a curiosity, not a start for SRM.** Link holds a living thing that sits exactly where the Bombchu sat. Carrying moves it,
and putting it down lets go of it. Nothing else in memory is written. With nothing from a pot, he lets go on his first free frame.

It becomes real SRM only in a place with **more than one room**. If Link carries the thing into the next room and the thing is not being drawn,
the game deletes it and Link never notices. The best thing for that is a **mushroom**, because it is invisible without the Mask of Scents.
Clock Town's parts are single rooms and the fairy is only there. Elsewhere a ReDead's or Gibdo's stare has to freeze him. We know of no place yet
that has the stare, the pot and the second room.

## Try it

You need human Link, Bombchus, and a cycle in which the fairy has not been taken. She is in the Laundry Pool by day, in East Clock Town by night.

1. Find a pot (or a crate or grass) within about two Link heights (100 units) of where the fairy circles. Keep away from it for now.
2. Take out a Bombchu with C and hold it. It goes off after 6 seconds.
3. Walk into the fairy within those 6 seconds. Her text opens and Link freezes, the Bombchu still over his head.
4. **Do not press anything.** The Bombchu goes off. You should lose no hearts.
5. Close the text with A. For a rupee, heart or ammo do it within half a second of the blast. For nuts, a stick or a mushroom any time will do.
6. Look at Link. If he stands and walks with both arms up, it worked. The thing he holds floats over his head.
7. Press A to put it down. It should behave like any other of its kind.

**The first half alone is worth trying with no pot at all:** steps 2 to 5. No damage, and Link is normal again at once.

## What makes it fail

- **Closing the text before the blast.** He is free, drops the pointer, and the blast costs half a heart.
- **An empty pot, or one out of reach.** The pointer is dropped on his first free frame.
- **An ordinary bomb.** It tells Link that it is gone. The Bombchu does not.
- **Waiting too long with a rupee, heart or ammo.** This hangs on how high his hands are, which only the game file tells. At 50 units or less
  above his feet, the item counts as touched and is collected. It is gone about 16 frames later.
- **Other gaps in memory.** The drop takes the first gap that is big enough, and another one can come first.

## What the run showed

Link was moved with stick and buttons only. Hands 52 units over his feet unless said. 20 frames are one second.

| Run | Link on his first free frame |
|---|---|
| Text left open, pot with 10 nuts | **holds the nuts**, and still did when the run ended |
| Text left open, empty pot or no pot (control) | holds nothing, no damage |
| Text closed before the blast (control) | holds nothing, half a heart lost |
| No fairy (control) | holds nothing, half a heart lost |
| Pot with a mushroom, a heart piece or a Boe | holds it, as long as we watched (13 seconds) |
| Red rupee, hands at 52 | holds it, as long as we watched |
| Red rupee, hands at 45, text closed 0 to 14 frames after the blast | in 12 of 15 tries holds it for 1 to 15 frames, then it is collected and gone |
| Red rupee, hands at 45, text closed later | holds nothing |
| ReDead stare instead of the fairy, no pot | holds nothing, no damage |
| ReDead stare, Boe pot | holds the Boe |

One run in numbers: Bombchu out on frame 37, fairy touched on 69, blast on 156, memory free on 158. The pot's drop took the spot on 158 as well.

**How often does it land there?** With 200 made-up sets of 40 neighbours: a rupee landed there 162 times, a mushroom 106 times, a Boe 170 times. When it missed, the pot was out of reach
or a gap further down was taken. It never landed half across the spot, which is what would make the writes hit something new.

**Two rooms joined by an opening (not Clock Town):**

| What Link carried through | At the end |
|---|---|
| Mushroom, not drawn, as in the game without the Mask of Scents | **a true stale reference**: his arms stay up and he holds memory that belongs to nothing |
| The same, but forced to be drawn (control) | let go one frame after the first room is dropped |
| Boe, drawn | let go |
| Boe, forced not to be drawn | a true stale reference |
| Rupee | still a living rupee; ordinary drops belong to no room |

## What can take the spot, and is it any use?

The spot is 480 bytes (0x1E0). While the bomb and its smoke are there, nothing larger fits. In the run a larger thing (a healing fairy, 628 bytes, put
there by hand) could take it 12 frames after the spot was free, but not after 5.

| Candidate | Can it land there? | Use |
|---|---|---|
| The bomb and its smoke | no: both are made before the spot is free | - |
| Rupee, heart, ammo from a pot | yes (ran) | harmless; often just collected |
| Nuts, stick | yes (ran) | harmless, but easy to see: the best **test** |
| Mushroom | yes (ran), if a pot or crate holds one | **best**, but only where there is a second room |
| Boe from a pot | yes (ran); Clock Town should have none | funny; bites after you put it down |
| Crates and grass | they use the same item routine (read only) | as for pots |
| Healing fairy, stray fairy, skulltula | too large while the smoke is there | - |
| Dust, sparkles, pot shards | no: effects live in a table of their own | - |
| A person who arrives | not by the clock, it stands still while this text is open (read only) | - |
| The fairy's own things | she makes only sparkles (read only) | - |

**What Link writes into it:** its position and facing each frame, and its forward and upward speed if he throws it. Because it sits exactly on the spot, these go
where such values belong. That is why nothing breaks.

**ReDead and Gibdo stares** also work, with less time: the first freezes him for 60 frames (3 seconds), later ones for 40. The blast must fall inside a stare.
The fairy is far easier, but there the trick leads nowhere.

## How hard by hand

- Fairy: up to 6 seconds from taking out the Bombchu. In the run it took 1.6 seconds from 240 units (5 Link heights). Easy.
- Closing the text: no timing for nuts, sticks and mushrooms; about 13 frames (0.65 seconds) for the rest, if his hands are low. Fair.
- The blast reaches 100 units from the Bombchu, a little over two Link heights. With the pot 40 to 80 units from the fairy's middle a mushroom ended up in
  his hands in 44 of 50 runs, at 150 in 1 of 10, further away never.

**How early:** after the first three days, as soon as Link is human and has Bombchus. Those are sold in West Clock Town (from memory).

## Code trace

- `z_en_bom_chu.c:89`, `:479-481`, `:181-185`: fuse 120, counts down in his hands too. `:333-358`: makes a bomb with no fuse left and goes off. `:360-364`: removes itself
  one frame later and does **not** tell Link. An ordinary bomb does (`z_en_bom.c:382`).
- `z_en_elforg.c:469-495`: touched from under 30 units, no check of what he holds. `:424-450`: freeze timer 100 on every frame until the text closes.
- `z_actor.c:2634` with `:2669-2671`: a frozen actor is not updated, so `z_player.c:12895` (drop a dead thing) does not run. The fairy's flag does not stop explosives.
- He takes no damage because his own update is what offers him to be hit (`z_player.c:12826`).
- `z_player_lib.c:3751`, `:3884`: what he holds is still moved while he is frozen, because this is done when he is **drawn**.
- `z_obj_tsubo.c:122-137`, `:487-490`: a hit pot drops its content, then a Boe if it has one. Sizes: item 0x1A8, Boe 0x1D4, mushroom 0x144.
- `z_en_item00.c:537-543`: collected within 30 units sideways and 50 up or down. `z_actor.c:2244`: nuts and sticks are not handed over while Link has an explosive out.
  `z_en_item00.c:410`, `:499-500`: in the air the item's timer goes up and down by one, so it never runs out in his hands.
- `z_actor.c:3277-3295`: leaving a room removes its things. One that is drawn is marked dead first and Link sees that. One that is **not** drawn is deleted unmarked,
  so the check in `z_player.c:12895` is passed for good. `z_en_item00.c:968-970`: ordinary drops belong to no room.
- `z_kankyo.c:1204-1206`: the clock runs only without a text box, or with a few listed ones; 0x579 is not among them.

## How sure this is

- **Known already?** SRM is, since 2019, and so is carrying something into another room. We compared with our catalogue of about 300 entries. It has starts by superslide, by
  nightfall, with Deku Palace guards and with Zora fins, none with a Bombchu and a freeze. But the ZeldaSpeedRuns pages
  do describe holding an explosive while frozen, and the 3DS page names the Stray Fairy as one of the freezes. So the way in is **known** (web search, 25 December 2026).
- **Ran:** everything in the tables unless marked. **Only read:** crates, grass, people, the clock.
- **Made up:** the square, the neighbours, the text box (it waits for A), the hand height, the two rooms.
- **Needs the game file:** pots near the fairy and what is in them, how high his hands are, whether her text really waits for A, and any place with more than one
  room, a ReDead or Gibdo, and a pot with a mushroom or a Boe.
- **Rerun:** `leads/harness-fairy-bombchu/build.sh`, then `run_all.sh`; output in `results/run.txt`.
