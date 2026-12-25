# Load a room twice and pick up its heart piece twice

Status, 25 Dec 2026: **partly works in the real game (N64 US, emulator).** The doubling is real, and in Southern Swamp it can be done with buttons
only, but there the game hangs as soon as real graphics are drawn. In Ikana Canyon it is drawn without trouble and pays 5 heart pieces instead of 1,
but one step had to be written into memory. So nobody can cash it in yet. Not tried on a console.
Reader's find c040-0 (`audit/raw/c040.json`). The core glitch is known to players as **actor cloning**.

## In the real game

**Way in that works, buttons only (Southern Swamp, before Woodfall Temple is beaten).** The swamp has two black openings between its two halves.

1. Come from the owl statue, over the crossing toward the Spider House. Delete the east opening with an Ice Arrow (`c074-0.md`, about 2 tries in 3).
2. Swim out through the place where it stood. Nothing loads: the game still counts Link in the first half. Go as a Zora, because the water
   is poison there and Link swims too slowly to survive it (a Zora lost 6 of 16 hearts).
3. At the west opening the game loads the first half again. There are now two heart pieces on the boat house roof.

- **The catch: it hangs.** The first runs had no graphics, and there both pieces were collected. With the real drawing program of the graphics chip (emulated in software)
  the game stops at the first picture after the second load, 4 runs of 4, in the poisoned and in the cleaned swamp. Most likely a console freezes too.
  The area is 121 KB and two do not fit, so the new copy lies over the last 38 KB of the old one, which is still drawn. One damaged part covers nearly the whole map, so looking away does not help.
- **Control:** same presses with an ordinary arrow: the halves swap as they should, 1 heart piece, no hang.

**Place where the copies pay (Ikana Canyon, the area with Sakon's hideout and the loose heart piece).**

- **Written to memory:** Link was put on the canyon side while only the hideout side was loaded. Everything after it was buttons only.
- **Done with buttons:** walk up to the dry opening and back off, four times. Each walk up added one heart piece: 5 lay on the ledge. Then through the
  opening, onto the scrub's flower, hold A for 45 updates (about 2 seconds), let go, fly to the ledge. All 5 were handed over one after the other: one new heart and one piece.
  The whole run was also drawn with real graphics: no hang.
- **Control:** the same trip, but walking back through the opening: 1 heart piece.
- The Ice Arrow does not help here: Link would have to swim with it in his hands.

**Other claims, checked:**

- **Sideways out of the box: no.** All 32 black openings in the game stand in tunnels narrower than the box. At 23 of them Link was put in the box
  and pushed against both walls: at most 95 units from the middle (150 needed), in Ikana 136 (280 needed). The other 9 were only checked on the map.
- **Deku Palace: no.** All its openings are clear ones, and those compare the room first. It cannot double its heart piece this way.
- **Best open lead, read from the map only:** the sewer in Pirates' Fortress. The area with the loose heart piece has a door and a black opening to the same
  neighbour. It would take two Ice Arrow deletions in a row, the second one hitting the door.
- **Rerun:** `python3 machine/real/play_room-loads-twice.py` (add `graphics` for the drawn runs), result in `machine/real/results/room-loads-twice.json`.

## Short version

Where two areas join without a door, an unseen box in the opening swaps them. Within 150 units of the opening the area on the far side is
loaded and counts as "the room Link is in", although he still stands in the first one. Walking on or stepping back puts that right.
Leaving the box **sideways, along the wall**, does not.

If he then drops into a grotto, the game notes the wrong room to come back to, and on the way out it loads only the far area. At the
opening it asks for the far area again and never checks that it is already there. Everything lying loose in it now exists twice, and both
count. Every further step out and in adds one more copy.

In the run a normal walk gave 1 heart piece, the trick gave 2, and three more steps out and in gave 5: a whole heart and one piece over.

## What to try

**Steps 1 to 3 do not work at any opening tested** (see above). They are kept because they describe what the native run did.

**You can spot the right kind of opening on the screen.** It is filled with flat black that clears as Link walks up to it (from 100 units
away, gone at 50). If the game fades to another place instead, it was an exit, not a room opening. You need such an opening in a flat wall
with open floor beside it. In a tunnel you cannot get out of the box sideways.

1. Walk up to the opening until the black just begins to clear. Do not go through.
2. Stay that close to the wall and run sideways along it for a good second, until you are more than 150 units from the middle.
3. Walk away from the wall to a grotto in the same area. Jump in, and leave again. Do not come near any opening on the way.
4. Go to the front of the opening and up to the black again: that is the second copy. For more, back off a few steps (to between 150 and
   200 units) and walk up again. Each time adds one.
5. Go through and take what lies there. After each text box the next copy is handed over by itself.

**What you should see:** out of the grotto, the area around you is missing. Its floor and walls are not drawn, its enemies, guards and
doors are gone, but you can walk on it, and the area behind the opening is there. If that does not happen, the box was left the wrong way.

**Without a grotto.** All that matters is to stand in the first area while only the far one is loaded, or to reach a second opening:

- Come back from the far area without touching the box: over the wall (more than 200 units up), through a clip, or beside the box if the
  opening is wider than 300. Then do steps 4 and 5.
- If the first area has a second opening, do steps 1 and 2, then go to it. If it is a clear one (no black) or a hole in the floor, the
  area you **stand in** is loaded twice on the spot. If it is a black one, slip into it from its side along the wall, go through, turn
  round and come back. The area behind that second one is empty the first time.

**Best prize: Ikana Canyon, the heart piece near Sakon's hideout**, if someone finds a way from there back to the canyon without touching the opening.
Deku Palace was named here before; the real map ruled it out.

## What makes it fail

- **Walking up to an opening from the front after step 2.** At 150 to 200 units the box notices the mix-up and repairs it.
- **Chests.** As soon as one copy is opened the others count as open and give nothing. Only things lying or floating loose count twice.
- **Already taken.** The items check that when they appear, so take nothing before the copies are made.
- **Leaving.** Another door, or reloading the area, removes every copy. Collect them in the same visit.
- **Big rooms.** If two copies do not fit in the memory set aside for rooms, the new one overwrites the old one's picture data while both
  are on screen. In Southern Swamp that hangs the game. Many copies also fill the memory for actors.

## What the native run showed

Link was moved by stick input only and picked everything up himself. Loose items: one heart piece, one small key, one stray fairy.

| What Link did | copies | credited |
|---|---|---|
| Straight through the opening (control) | 1 | 1 heart piece, 1 key, 1 fairy |
| Sideways out, then back to the front, no grotto | 1 | 1, 1, 1 |
| Sideways out, grotto, back | 2 | 2, 2, 2 |
| The same, then three more steps out and in | 5 | one whole heart and 1 piece, 5 keys, 5 fairies |
| Through, back by an opening without a box, in again | 2 | 2, 2, 2 |
| Sideways out, then to a clear opening of the same area | 2 (that area) | 2, 2, 2 |
| Sideways out, along the wall into a second black opening, through, back | 2 (that area) | 2, 2, 2 |
| Chest with a heart piece in the same room, one to five copies of it | 1 to 5 | always 1 |
| Far room 128 KB, first room 32 KB | 2 | 2, 2, 2, but the new copy overwrote part of the old one |
| Far room takes 19 frames or more to load, Link runs straight through | 0 | room there but empty (real loads should be far shorter) |

Coming out of the grotto, the first area's grotto and its locked door to a third room did not exist.

## Code trace

- `z_en_holl.c:174-208` (`EnHoll_VisibleIdle`): the box is 150 to each side, -50 to 200 high, 200 deep on both sides (Ikana Canyon: 280 to
  each side, from -90). Below 150 with no second room held it asks for the far room (`:198-199`) without comparing it to the current one.
  The other kinds compare first, but with the room on Link's own side. Between 150 and 200 (`:182-189`) it swaps back and drops the other room.
- `z_room.c:576-598` (`Room_RequestNewRoom`): only checks that nothing is loading. The loaded room's list is then spawned as it stands.
- `z_actor.c:3277-3305` (`func_800BA798`): removes actors whose room is neither the current nor the other one. Both copies carry the same
  number, so both stay. `z_actor.c:3599-3625` creates only doors and planes that touch a loaded room.
- `z_door_ana.c:142` and `z_play.c:1899-1906`: the grotto stores the *current* room with Link's position. `z_player.c:6370-6376` and
  `z_room.c:536-550`: the way out loads that room alone.
- `z_en_item00.c:88-97`, `:667-669` and `z_en_elforg.c:79-106`, `:499`: "already taken" is read when the item appears, not when it is picked up.
- `z_en_box.c:512-514`: a chest does look again, and opens empty.

## Where it could be

It needs a scene with more than one room. That is 40 of 102, counted from the source's file lists. Termina Field, the parts of Clock Town,
Romani Ranch and Great Bay Coast are single rooms, so it is impossible there.

| Place | What we know | Source |
|---|---|---|
| Deku Palace (3 rooms) | five planes, all clear (real map), so no doubling | Project Oceanside's room list |
| Ikana Graveyard (2) | one plane; the grotto is on Captain Keeta's side, nothing loose of value on the other. Good for steps 1 to 3 if its opening is black | the same list |
| Beneath the Graveyard (5), Observatory (2) | one plane each, no grotto, nothing loose of value | the same list |
| Woods of Mystery (9) | black openings between its rooms; the code can switch each one off by day | `z_en_holl.c:150-162`, `:210-212` |
| Ikana Canyon (5) | has black openings (to a room or to another scene) with the widest boxes in the game | `z_en_holl.c:174-180` |
| Southern Swamp (3), Ikana Canyon | a grotto and a loose heart piece each | **from memory, not from the source** |
| Temples (12 to 16) | sliding doors between rooms; no grottos, so only the ways without one | `z_door_shutter.c:105-113` |

With the game file, `python3 machine/romdata/halls.py YOUR_FILE.z64` lists every opening, its kind, whether Link can walk out of the box
sideways or past it, which ways above start there, what lies loose in the doubled room, and whether two copies fit in memory. It passed
on five made-up scenes and three stand-in images. On the real file it lists 32 black openings and says "sideways no" for every one.

What it is worth, best first:

1. **Heart pieces.** Four copies are a heart, and the code that adds it has no upper limit. For a 100% run one good
   place could replace the slow ones.
2. **Small keys** lying loose: each copy is one locked door more.
3. **Stray fairies** floating free: each copy is one of the fifteen.
4. **The missing area itself.** Its guards, enemies and doors are gone while you stand in it. A locked door is an open doorway, but the
   room behind it is not loaded either.

## How sure this is

- **Known already?** The core of it, yes. ZeldaSpeedRuns describes it as **actor cloning** (also "room duplication") and says it is possible in
  both N64 Zelda games; in Ocarina of Time it has given extra heart pieces since about 2010. The known ways in are hovering round the opening,
  or passing a black one the same way several times. Leaving the box on foot along the wall and then using a grotto was not described anywhere
  we could search, and nor was any place in Majora's Mask where it pays. (Seen through search summaries; the site itself cannot be opened from here.)
- **Ran:** everything in the table, with the game's own code for rooms, planes, actors, items, chest, grotto hole, collision and Link.
  The scene, the load time (2 frames) and the text box are made up; the inside of the grotto was skipped and its exit called directly.
- **Only read:** a sliding door that is still closing when Link reaches a black opening, and falling into a void while a room is loading,
  both look able to give the same result. Dawn, the Song of Double Time and ordinary doors do not.
- **Rerun:** `leads/harness-room-loads-twice/run.sh` (gcc with 32-bit support, about 2 minutes), output in `results/run.txt`.
