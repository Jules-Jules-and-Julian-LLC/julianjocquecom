# Lift a bush at the moment its area is unloaded

Status, 25 Dec 2026: **the glitch works in the real game, but in another place and with a flowerpot** (US version in an emulator, buttons only). It crashes
the game. With exact aiming (tools only) **the moon does not fall and the last day starts again**, a night ends in another place, or an owl save wakes Link up elsewhere.
**The way written below, a pack bush at a loading plane, has no real place**: no such bush exists in the game file. Not tried on a console. It is one more way to start **Stale Reference Manipulation (SRM)**. Reader's find c152-0
(`audit/raw/c152.json`).

**Checked against the ZeldaSpeedRuns wiki on 25 Dec 2026:** this is Stale Reference Manipulation (SRM), and changing the number of an owl statue with it is
"Owl Statue SRM", the first use of SRM found in this game. So the Zora Cape save is a known effect with a different way in. The wiki pages we read do not mention
the clock program (moon, fourth day, night ending elsewhere) or the flowerpot at 18:00. SRM is **banned** in the No Major Glitches categories.

## In the real game

Two flowerpots stand beside the smithy door in Mountain Village. They are there by day only. At 18:00 the game shows the sky and deletes them.

1. Before 18:00, stand at a pot. Take the bow in hand. Hold Z and R, press A. Link does not lift it yet, because R delays him.
2. Keep holding R until the evening sky scene has begun. Let go.
3. Link stands with raised hands and holds nothing. The pot is deleted, but the game goes on writing his hand position and direction into that memory.

It worked on all three days. A may come at any time before 18:00, up to 2 updates (0.1 seconds) before the scene. R may be let go in the scene or long after it.
Without R the timing is tight: 10 updates (0.5 seconds) with the bow in hand, 3 with empty hands.

**What it does** (spring, `machine/real/play_bush-srm.py`):

| Done | Seen | Control |
|---|---|---|
| Carry "nothing" east through the black opening, and back | **The game crashes.** The hand's height was written into the game's list of memory blocks | No R, pot never touched, or put down first: no crash |
| Three trips there and back, take the red rupee from the boulder, cut one bush, then the glitch and one more trip. Face three exact directions, walk to the owl statue sideways with Z, save | **The save wakes Link up at Zora Cape**, and the game goes on normally | Same, but no R: he wakes up in Mountain Village |

Why the statue: after those steps its program lies exactly under Link's hands, so the way he faces becomes part of an instruction. That instruction then writes
the number 0x0C01 to a place he picks by facing, up to 32,768 bytes away. For the save: once over the statue's question, once over its own number (3 becomes 1, Zora Cape), once
so that it speaks first.

### The moon does not fall

The game's day and night clock (`EN_TEST4`) is within reach of the statue. One direction is enough here. Link faces it, passes the statue with Z held, walks away and puts the "pot" down.

| Changed | Seen | Control (no R) |
|---|---|---|
| The hour at which the night ends: 6:00 becomes 1:07 | Last day: **no moon at 6:00, the last day starts again.** Link walked on to Twin Islands | The moon falls at 6:00 |
| "Is it day 3?": the 3 becomes 0x0C01 | **Day 4 dawns**, and Link can walk on | The moon falls at 6:00 |
| The number of the place where day 2 begins | Day 1: the night in Mountain Village **ends in the healed Southern Swamp**, though Woodfall Temple is not cleared | Day 2 begins in Mountain Village |

The clock drops the moon only when the night ends at 6:00 sharp (`z_en_test4.c`, `EnTest4_HandleEvents`). While Link stayed in the village the moon did not fall at the next 6:00 either
(left running into the night after that). From the code it should never fall there. If he leaves, the clock is loaded fresh: he gets one extra last day, and the moon falls at the end of it (seen at Twin Islands).

Scripts: `play_bush-srm-moon.py`, `play_bush-srm-moon.py fourth`, `play_bush-srm-warp.py`. On days 2 and 3 the memory order needs four trips instead of three, with the rupee
before the bush.

### Can a person do it?

The glitch and the crash: yes. Everything at the statue: only with tools. Each direction must be exact to 1 in 65536 of a circle, and many wrong ones near the statue
crash. The scripts try stick positions with savestates (2 to 179 tries). No wall in the village stands at one of the exact angles, so there is no simple way to line up.

### Other places

We searched every area for things Link can lift that are taken away at 18:00. There are few: these two pots (also in winter), the dog at Romani Ranch, three cuccos in one later version of the
ranch (not tried), and the dog in South Clock Town on the last day. The ranch dog works on days 1 and 2 (`play_bush-srm-dog.py`), but his hands then write into empty memory; in four
runs through the night nothing came to lie there. With the Clock Town dog Link lost his hold at once (one try). At 6:00 the game loads the area again, so nothing can be held across it.

### Limits

- The number written is always 0x0C01. So the place, the statue and the hour cannot be chosen.
- About 500 other runs gave no changed grotto exit, and a changed chest crashed when opened. In 59 random walks the crash came 13 times, otherwise Link lost his hold.
- **Running code of one's own: not reached.** One direction turns the statue's instruction into a jump to a place picked by facing. The game did jump, ran through empty memory and
  crashed. It would need something the player controls between 0x80040000 and 0x8007FFFF, and that was all zero when we looked.
- On a console a changed program may act later than in the emulator, because the console keeps recently used program parts in a fast store. Not tried.

**Known before:** lifting something during the change to night is ProbablyButter's idea. A fourth day is also known from other glitches. Whether R, the statue or the clock are new we could not check.

## Short version of the first idea (made-up scene)

Where two areas join without a door there is often an unseen, clear plane. When Link is 50 units past it (a bit more than his own height,
45), the game loads the new area and then throws the old one away by itself, wherever Link is.

Bushes that come in packs share one unseen stand-in, and that is what Link really lifts. It is never drawn before he has it in his hands.
So the game deletes it at once instead of marking it as gone, and Link's pick-up does not notice. From the A press to the moment his hands
close, 4 frames pass (0.2 seconds). If the old area goes in that time, he "lifts" a bush that no longer exists, and from then on
the game writes his hand position and direction into that memory, every frame.

**Can a person do it?** The timing, yes: 3 to 5 frames in a row work (0.15 to 0.25 seconds), with no superslide and no camera trick. But the bush must
belong to the area Link leaves, and stand on the plane or on its far side. **The real game has no such bush.**

## Try it (first idea, no real place)

Kept for modified games. First find a spot: a pack of 9 or 12 bushes right where two outdoor areas join. If bushes near the join vanish when you walk a few steps past them, you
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
| Sunrise or sunset | - | none | **dead for pack bushes**: the stand-in belongs to every half day, so it is never removed. **Works with things that are there by day only**, see above |

At a plane, the bow plus R does not make the step back easier. (At nightfall it does: see above.) Link stops dead at the A press, so he must already be over the line. R only delays the
hands. It pays when something else moves him: a moving floor, or a stream he can stand in (`z_player.c:12577-12581`, a quarter of the
swimming speed, water over 20 deep; only read). Goron and Deku Link cannot delay it with R.

## Where to look

**Checked in the real game file: nowhere.** `find_bushes.py` prints no bush, and our own scan of all areas found nothing that can be lifted past any plane. The
Southern Swamp packs stand 900 units or more away. What follows is the older guess from lists.

Lists from a randomizer (OoTMM, a local copy) say which areas hold packs of 9 or 12 bushes. Counted against the number of rooms per area in the source, only
three places have both a pack and more than one room (all three now ruled out):

| Place | What we know |
|---|---|
| **Southern Swamp** (3 rooms, poisoned and cleaned) | one pack of 12 in the first room, two packs of 9 near the witch's hut in the third |
| Mountain Village in spring (2 rooms) | three packs of 9, and the Keaton's 9, all in the first room |
| Ikana Graveyard (2 rooms) | one pack of 9 in Captain Keeta's half. Another community list says it is made of ordinary bushes, so probably no use |

There are two kinds of pack. The other kind (`Obj_Mure2`) is made of ordinary, drawn bushes, and with those this trick fails unless they are off camera.
The lists do not say which kind these are. Termina Field, Romani Ranch, the road to the swamp, Milk Road and the Gorman track have packs but only one room, so it is
impossible there. Grottos hold packs too, but each grotto is closed in itself. The Woods of Mystery has only single bushes.

With the game file: `python3 leads/harness-bush-srm/tools/find_bushes.py YOUR_FILE.z64` works out every bush of every pack, and prints those close enough
to a plane. It passed on three made-up scenes. On the real US file it prints none.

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
- In the real game (Mountain Village) other things do land there after an area change: often a live bush, sometimes a small creature or the program of the owl statue.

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
  needs only a step and A, but a very special bush. If no such bush exists, the known way is better in every respect. (None exists.)
- **Pick-up during a night change** (ProbablyButter): the same slip with the clock instead of a plane. It does not work with pack bushes (run), but does with things
  that exist only by day or only by night. As a check, we marked the stand-in "day only" by hand: then 5 of 6 press frames gave a deleted bush.
- **Hookshot, arrow, Zora fin and Deku Guard SRM**: other holders, other places. Not comparable.
- The catalogue does not list a start by stepping over a clear plane. The ZeldaSpeedRuns primer calls a superslide the only known
  way to carry something unloaded over a loading plane in this game (web search, 25 December 2026).

## How sure this is

- **Ran in the real game:** the section "In the real game", all effects with their controls.
- **Ran on a PC in a made-up scene:** everything in the other tables not marked "only read", with the game's own code. Made up: flat floor, positions, load time, camera, "everything on screen", where Link's hands are.
- **Only read:** holes, doors, streams.
- **Settled by the game file:** no fitting bush exists. Real load times at planes were not measured.
- **How likely by hand at a plane:** the window is short but the rhythm is always the same, and a retry takes a few seconds. We would guess one success in three to five tries after practice. That is a guess, not a measurement.
- **Rerun:** `leads/harness-bush-srm/run.sh` (gcc with 32-bit support, under a minute), output in `results/run.txt`.
