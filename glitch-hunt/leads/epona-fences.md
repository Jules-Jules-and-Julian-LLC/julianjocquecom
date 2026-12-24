# Why Epona jumps fences she should not

Written for the person who found the 2005 trick. Plain language first, code second. Every number comes from the rebuilt game source
(`/home/user/zeldaret/mm`, US version); file and line are given so anyone can check. Epona is `z_en_horse.c` (short: EH).
What was **run** and what is only **read** is marked. No game file was available, so the shape of the real fences is unknown here.

## 1. The answer in one minute

**The game does not know what a fence is.** There is no "this fence may be jumped" list. Twenty times a second, while Epona gallops, the
game does this:

1. It shoots one straight line forward from her chest-low point (19 units above her feet). Did it hit something upright?
2. If yes, it goes **5 units past** the spot it hit and drops a plumb line from above. Whatever ground it lands on is "the top of the
   thing in front of me". That minus her own height is "how tall it is".
3. If that number is in the allowed range, and there is decent ground further on, she jumps.

So she can only be stopped from jumping by (a) a "no horses" mark on the wall the line hits, (b) a measured height out of range,
or (c) bad ground beyond. **All the tricks are ways to spoil that single measurement**, or to let it be right about one thing and
then sail over a second thing the game never looked at. Once she is in the air the jump is never judged again.

For a sense of scale: at full carrot speed she covers 450 units per second. She decides between 230 and 150 units before the fence,
which is **a third to half a second before she reaches it, and the window lasts only about 0.2 seconds** (3 or 4 checks).

## 2. When does she jump? The full rule

All of these must be true in the same 1/20 s:

| # | Rule | Number | Where |
|---|---|---|---|
| 1 | She is ridden, not already jumping, not stopping, rearing or backing up | - | EH 3802, 3946 |
| 2 | She is faster than a normal gallop | speed **over 8.0**. A gallop without a carrot tops out at exactly 8.0, so **no carrot, no jump** (exception: just after another jump) | EH 3807, 1446 |
| 3 | The forward line hits a wall | length **160** below speed 12.8, **230** from 12.8 up, 19 above her feet | EH 3807-3832 |
| 4 | That wall is not marked "no horses" | one bit on that one polygon | EH 3844 |
| 5 | She comes at it no more than **60 degrees** off straight-on | cos 0.5 | EH 3844 |
| 6 | It is not too close | at least **80** (slow) or **150** (fast) | EH 3848 |
| 7 | The spot 5 units behind the hit has ground below it, not steeper than 35 degrees, not marked "no horses" | probe dropped from 120 above her feet | EH 3875-3920 |
| 8 | That ground is not lower than the point where the line hit | - | EH 3930 |
| 9 | There is acceptable ground where she should land, not more than 70 below | **276** ahead (slow), **390** ahead (fast) | EH 3950-3988 |
| 10 | The measured height fits her speed | see next table | EH 3989-4003 |

**Height by speed** (the game multiplies its limits by 0.648 because this Epona is a foal; EH 3989):

| Speed | Meaning | Tallest thing she takes | Shortest | Jump |
|---|---|---|---|---|
| 8.0 to 12.8 | carrot building up or long gone | **25.92** | over 12.31 (in practice 19) | low |
| 12.8 to 13.8 | carrot fading | **46.66** | over 12.31 (in practice 19) | high |
| above 13.8 | **the first second after a carrot peaks** | **72.58** | **no lower limit at all** | high |

That last row matters. For about one second after a carrot she accepts fences more than half as tall again as she does a moment
later. If a fence "sometimes works", look here first.

### What refusing looks like
* Straight-on (within 26 degrees) and refused: **nothing**. No brake, she just runs into it and slides to a halt.
* More than 26 degrees off and too close: she **digs in and backs away** (EH 3849-3855).
* Wall marked "no horses", or over 60 degrees off: nothing at all, the game drops the subject (EH 3844-3846).

So a video tells you a lot: *brake and back up* means the wall is **not** marked, the game was considering a jump and came too late.

## 3. What happens during the jump

* The jump is decided in one step and starts in the next. Speed is raised to at least **12** (low) or **13** (high) (EH 1745, 1843).
* Her height follows a drawn curve stored in the animation until frame 17 (low) or 23 (high), about 0.6 and 0.8 s, then she drops
  fast: -6.0 or -10.5 plus 3.5 more every step (EH 1766-1779, 1863-1867). The curve itself is in the game file, not in the source.
* Distance covered: about **216** units (low), **312 to 360** (high).
* **The forward line is switched off for the whole flight** (EH 3802). No second fence is ever noticed.
* What still works in the air: ordinary bumping into walls, tested only at **40 units above her feet** with a 35 unit radius
  (EH 3761); and the ground check below her: water, no ground, or "no horses" ground under her cancels the jump (EH 3566-3646).
* Landing: she is snapped down onto the floor under her once she is within about 80 units plus one step of it (EH 1782-1793). If she
  is over a ledge or bridge with another floor up to **120** units lower, the game counts the lower one (EH 1749-1761).
* If the jump is cancelled in the air she is put back at her previous spot but at the height of the *new* spot (EH 3523-3531).
* You cannot get on or off in mid-air: dismounting needs her standing still (`z_player.c` 13472-13515).
* There is no separate "bridge jump" in this game. Nothing in the horse code mentions one.

## 4. Seven ways to get her over a fence she should not cross

**A. The one-second carrot bonus.** Fence between 46.7 and 72.6 tall: refused at any normal speed, taken only while speed is above 13.8.

**B. The hill trick.** When she stands on a slope the game tilts its forward line to follow it, but by **half the real angle**. It
measures the ground 15 units in front of and behind her (EH 3576, 3595) and then divides by 60 instead of 30 (EH 3611; 60 was right
for the bigger horse). Going uphill, the ground therefore rises faster than the line. At the fence, the *hillside behind it* is
higher than the line and gets measured as "the top of the fence". A fence far too tall, or a fence with no top at all, then reads as an
easy 19 to 72 unit hop. Needs roughly a 9.5 degree slope at 230 units, 13.5 at 160, 14 at 150.

**C. The sideways trick.** The probe goes 5 units past the hit **along her nose**, not straight through the fence. Come at 50 degrees and it
is only 3.2 units deep. A fence thinner than about 4 units is missed head-on (she refuses) and found at an angle (she jumps).

**D. The fence behind the fence.** Only the first wall is ever judged. Put anything legal in front (a low fence, a step, a rock) and she
flies 216 to 360 units. A forbidden fence inside that distance is never looked at.

**E. The back door.** Walls are one-sided. A fence whose wall faces one way only does not exist for the line from the other side.

**F. Walking through low ones.** Bumping is tested at 40 units above her feet. A wall lower than that never stops her at a walk, backing up,
or sliding to a stop. She can also step up 50 units at once (`z_actor.c` 1638-1687).

**G. Being put on the other side.** Epona's Song places her at the listed spot nearest to Link in a straight line, fences ignored
(EH 607-676). Climbing on works from 75 units away with **no check for a wall in between** (EH 4422-4448). Where you last got off is saved and she
is put back exactly there, unchecked (`z_horse.c` 119-158). Exits work at any height while riding (`z_player.c` 6410-6460).

## 5. The 2005 trick: most likely explanation

**What is certain:** if she *hopped* (jump animation), the game's own rule said yes. Nothing pushed her through. So the fence was not marked
"no horses" on the piece the line hit, and the measured height was in range.

**What is not certain** without the game file or the video: which of A to E made it say yes. My order:

1. **C or B, the angled or uphill approach (best guess).** It fits "she is not supposed to": a designer testing head-on from the road
   sees her refuse every time, and leaves the fence unmarked. Great Bay is a sloping beach, which is exactly what B needs.
2. **A, the carrot bonus.** Fits "works sometimes". Less likely alone, because ordinary players would hit it by accident.
3. **D, something legal in front.** Fits if there is a step, rock or second fence within about 300 units before it.
4. **The top that comes back** (section 6). Fits only if something solid appeared or broke just before the hop.

### Steps to try on a console
Same fence, same save. Do these in order and stop at the first that works; which one works *is* the explanation.

1. **Control.** Straight on, flat ground if possible, one carrot very early (3 seconds or more before). She should refuse.
2. **A.** Straight on, press A for a carrot **about 1 to 2 seconds before the fence**, so the burst peaks just before it. Hold the stick
   fully forward (letting go cancels the burst). Works now but not in step 1: it is the height bonus.
3. **C.** No carrot timing needed beyond having one. Come in **about 45 to 55 degrees off straight-on**, both from the left and the right. If
   she digs in and backs up, you were too close when you turned: start the angled line from further away.
4. **B.** Come from the **downhill side** so she climbs towards the fence, straight on, carrot as in step 2.
5. **D.** Look for anything she jumps normally within three horse-lengths-of-flight (300 units, under a second of galloping) in front.

### What would settle it
* **The old video:** was she climbing or on the flat, how far off straight-on, how long since the last carrot, long or short jump, did
  anything stand in front, does she ever brake and back up at that fence?
* **The game file:** the collision shape of Great Bay Coast (`SCENE_30GYOSON`): height and thickness of the fence, whether it has a top,
  whether its walls carry the "no horses" bit, slope of the ground. The harness is ready to answer this from those numbers.

## 6. New: found in the code, not in our catalogue
(see the JSON file for the ranked list)

* **The top that comes back.** Some fences are built to look jumpable but have their top switched off (`Bg_Umajump` types 4, 5, 6;
  `z_bg_umajump.c` 164, 167). With no top, rule 8 fails and she refuses. But whenever *any* solid object in the area is created,
  removed or switched, the game rebuilds its list, and the rebuild **forgets the switch** (`z_bgcheck.c` 3029-3032; the normal path at 2911-2912
  remembers it). For 1/20 s the fence has a top again. She has 3 or 4 checks in the window, so one hit is enough.
* **The fence that arrives late.** Types 5 and 6 can appear while you are already in the area. That code path **never switches the top off**
  (`z_bg_umajump.c` 189-200). A type 6 fence appears at 5:30 in the morning of the second night if the aliens were beaten (198-200) and stays
  jumpable until you leave.

## 7. Status
First full version, written from reading. The harness that runs the real code is being built; numbers will be corrected here.
