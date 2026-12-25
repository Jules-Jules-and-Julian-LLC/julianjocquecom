# Lift a bush at the moment its area is unloaded

Status, 25 Dec 2026: seen in the game's own code for Link, bushes, loading planes, room changes and actor memory, run natively on a PC in a
**made-up scene**. Not tried on a ROM or a console. **No real place is confirmed**: it needs a bush that stands on or past a loading plane,
and only the game file says whether one exists. Reader's find c152-0 (`audit/raw/c152.json`). What it gives is known: it is one more way to
start **Stale Reference Manipulation (SRM)**. Only the way in may be new.

## Short version

Where two areas join without a door there is often an unseen, clear plane. When Link is 50 units past it (a bit more than his own height,
45), the game loads the new area and then throws the old one away by itself, wherever Link is.

Bushes that come in packs share one unseen stand-in, and that is what Link really lifts. It is never drawn before he has it in his hands.
So the game deletes it at once instead of marking it as gone, and Link's pick-up does not notice. From the A press to the moment his hands
close, 4 frames pass (0.2 seconds). If the old area goes in that time, he "lifts" a bush that no longer exists, and from then on
the game writes his hand position and direction into that memory, every frame.

**Can a person do it?** The timing, yes: 3 to 5 frames in a row work (0.15 to 0.25 seconds), with no superslide and no camera trick. The place is
the open question. The bush must belong to the area Link leaves, and stand on the plane or on its far side.

## Try it

First find a spot: a pack of 9 or 12 bushes right where two outdoor areas join. If bushes near the join vanish when you walk a few steps past them, you
have found one. That is the old area being thrown away. A bush that stays, or one that only appears, belongs to the other area and is of no use here.

1. Stand between the bush and the point where it vanishes, facing the bush. Empty hands.
2. Hold Z.
3. Pull the stick back. About a quarter of a second later, just as Link crosses the line, press A. Let go of the stick.
4. Nothing lifted, bushes gone: too late. Real bush in his hands: too early. Walk back into the old area until the bushes return, and repeat.
5. Worked: Link stands with raised hands and **nothing in them**, and the bushes are gone.
6. Now you are in a normal SRM. To end it safely, press A at once: he throws nothing. Do not walk back into the old area first unless you mean to.

**If the bush stands well past the plane** (60 to 100 units) it is easier. Just run at it from its own area and press A as you reach it. If other
bushes of the pack are in the way, cut them first.

## Every way we looked at

"Window" is how many frames in a row the A press may fall on. One frame is 0.05 seconds. Load time is how many frames the new area takes to
arrive. **The real value is not known.** From how the game unpacks files we guess 1 to 3.

| Way | Bush must be | Window | Result |
|---|---|---|---|
| Clear plane, step back with Z, A | 10 to 30 past the plane | 3 to 4 frames at load 1 to 3; 1 to 2 at load 5; 0 from load 7. With the bush right on the plane 1 frame | **works in the run** |
| Clear plane, run forward, A | 60 to 100 past | 3, 4, 5, 5 frames at load 1, 2, 3, 5 | **works in the run, easiest** |
| The same step back with the bow already in hand | 20 past was tried | 4 frames, also at load 7; 2 at load 12 | works; putting the bow away takes about 7 frames more |
| Bow in hand and R held (Z too) | the same | 4 frames at any load, the grab waits as long as R is held | works, but only helps if loads are slow |
| Moving floor carries Link over the line, bow in hand, Z and R held | 20 past, and also 30 on the **near** side | 11 to 26 frames (the slowest floor needs R held longer than 3 seconds for a near bush) | works; **no real place known** |
| Moving floor, empty hands | 20 past | 5 frames on the two faster floors, none on the slowest | works |
| Step over the line, then run back to the bush | up to 10 before the plane | needs load 8 or more, and turning in one frame | not for a person |
| Black opening, run forward | 160 to 200 past, far inside the next area | 2 frames | works, but such a bush is very unlikely |
| Hole in the floor | must be on Link's height, 50 or more below the hole's middle | as the clear plane | only read |
| Sliding or normal door | right behind the door | a sliding door drops the old room when it shuts; a normal door does it before Link can move | only read; we know of no pack beside a sliding door |
| Sunrise or sunset | - | none | **dead**: the stand-in belongs to every half day, so it is never removed |

The bow plus R does not make the step back easier. Link stops dead at the A press, so he must already be over the line. R only delays the
hands. It pays when something else moves him: a moving floor, or a stream he can stand in (`z_player.c:12577-12581`, a quarter of the
swimming speed, water over 20 deep; only read). Goron and Deku Link cannot delay it with R.

## Where to look

Lists from a randomizer (OoTMM, a local copy) say which areas hold packs of 9 or 12 bushes. Counted against the number of rooms per area in the source, only
three places have both a pack and more than one room:

| Place | What we know |
|---|---|
| **Southern Swamp** (3 rooms, poisoned and cleaned) | one pack of 12 in the first room, two packs of 9 near the witch's hut in the third. **Look here first** |
| Mountain Village in spring (2 rooms) | three packs of 9, and the Keaton's 9, all in the first room |
| Ikana Graveyard (2 rooms) | one pack of 9 in Captain Keeta's half. Another community list says it is made of ordinary bushes, so probably no use |

There are two kinds of pack. The other kind (`Obj_Mure2`) is made of ordinary, drawn bushes, and with those this trick fails unless they are off camera.
The lists do not say which kind these are. Termina Field, Romani Ranch, the road to the swamp, Milk Road and the Gorman track have packs but only one room, so it is
impossible there. Grottos hold packs too, but each grotto is closed in itself. The Woods of Mystery has only single bushes.

With the game file: `python3 leads/harness-bush-srm/tools/find_bushes.py YOUR_FILE.z64` works out every bush of every pack, and prints those close enough
to a plane. If it prints none, the lead has no use in the unmodified game. It passed on three made-up scenes; it has never seen a real file.

## What makes it fail

- **The bush stands before the plane.** Link reaches 50 units and must be 50 past the plane. This is the big "if". (More than 30 past, there is no room left to step back; run forward instead.)
- **The bush belongs to the new area.** Then it is not there yet.
- **A too early:** the hands close first. From that moment the bush no longer belongs to any area, and he carries it across normally.
- **Ordinary bushes, rocks and pots on camera.** The game marks those as gone, and Link lets go.
- **Bush not within 45 degrees of where Link looks,** or more than 10 units higher or lower.

## What the native run showed

Clear plane, bush 20 past it, Link starts 44 past, new area takes 2 frames. Stick and buttons only.

| Run | Result |
|---|---|
| Stick back at frame 0, A at frame 5 (area unloaded at 6, hands close at 9) | Link holds a deleted bush |
| Control: same input, but the stand-in counts as drawn | he lets go, no lift |
| Control: same input, bush belongs to the other area | no lift |
| Control: same input, area takes 12 frames, so the hands close first | he holds a normal bush |
| Same input, A on frame 0 to 15 | 0 to 3 normal bush, **4 to 7 deleted bush**, 8 on nothing |

**What sits in the memory afterwards.** At first, the dead bush itself. Nothing wipes it, so the game still takes it for a living actor. Its place is part
of a big free stretch (about 25,000 to 30,000 bytes, left by the whole pack). We filled the rooms with the community's list of Ikana Graveyard, night 1, as blocks of the right
size, and added a pack:

- 40 frames of carrying wrote only to position, direction and drawn direction (bytes 0x24-0x2F, 0x32-0x33, 0xBE-0xBF). Nothing else was there, so nothing broke.
- Throwing wrote upward speed, forward speed and "who holds me" (0x68, 0x70, 0x120). Then his hands were free and the game went on.
- Walking back into the old area reloaded it while Link still held on. With the pack first in the list, his hand now wrote into the **program code** of the bush
  actor, which can crash. With the pack last, it wrote into the middle of another bush stand-in.
- What sits there in a real area depends on that area's list. We did not try to reach a useful target.

## Code trace

- `z_obj_grass_unit.c:71-88`: a pack makes the two stand-ins and gives them the pack's room. `z_obj_grass_carry.c:31-41`: no draw function. Drawing and "room -1" come only
  after the lift (`:206-221`). `z_actor.c:3202-3212`: so "is drawn" stays false.
- `z_player.c:9547-9552`: A sets "carrying" and stops Link (`:528-531`). `:12721`: from then on the target is no longer cleared each frame.
- `z_player.c:15666-15686`: the wait while an item is put away; the comment there says R can delay it. `:15906-15925`: the hands close on animation frame 4.
- `z_en_holl.c:212-240`, `:297-305`: a clear plane asks for the new room between 50 and 100 past it, and drops the old one as soon as loading is done, without looking at Link.
  `:174-208`: a black one drops the old room only at 150 to 200.
- `z_actor.c:3277-3295`: an actor that is not drawn is deleted at once, its update pointer untouched. `z_player.c:12891-12897`: the only check is whether that pointer is zero.
- `z_player_lib.c:3751`, `:3884`: position and direction written in every drawn frame. `z_player.c:10694-10701`: the throw.
- `z_actor.c:3310-3338`: sunrise and sunset remove what does not belong to the new half day. The stand-ins are made with "all half days".

## Compared with the known SRM starts

- **Carry SRM with a superslide** (pot or bush): the same slip in the pick-up. It needs an explosive, a precise slide and the object off camera, but it works at many places. Ours
  needs only a step and A, but a very special bush. If no such bush exists, the known way is better in every respect.
- **Pick-up during a night change** (ProbablyButter): the same slip with the clock instead of a plane. It does not work with pack bushes (run), but does with things
  that exist only by day or only by night. As a check, we marked the stand-in "day only" by hand: then 5 of 6 press frames gave a deleted bush.
- **Hookshot, arrow, Zora fin and Deku Guard SRM**: other holders, other places. Not comparable.
- The catalogue does not list a start by stepping over a clear plane. The ZeldaSpeedRuns primer calls a superslide the only known
  way to carry something unloaded over a loading plane in this game (web search, 25 December 2026).

## How sure this is

- **Ran:** everything in the tables not marked "only read", with the game's own code. Made up: flat floor, positions, load time, camera, "everything on screen", where Link's hands are.
- **Only read:** holes, doors, streams.
- **Open without the game file:** whether a fitting bush exists, which kind each pack is, the kind of each plane, real load times, and what sits in the memory in that area.
- **How likely by hand:** the window is short but the rhythm is always the same, and a retry takes a few seconds. We would guess one success in three to five tries after practice. That is a guess, not a measurement.
- **Rerun:** `leads/harness-bush-srm/run.sh` (gcc with 32-bit support, under a minute), output in `results/run.txt`.
