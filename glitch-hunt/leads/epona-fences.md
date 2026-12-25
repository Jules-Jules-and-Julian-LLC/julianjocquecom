# Why Epona jumps fences she should not

For the person who found the 2005 trick. Plain language first, code at the end. The rules below were checked by running the game's real
horse, fence and collision code on a PC (`harness-epona/`). The **fences in those tests are made up**: the shape of the real ones is
in the game file, which was not available. Distances are in game units; at full carrot speed she covers about 450 a second.

## 1. The answer in one minute

**The game does not know what a fence is.** Twenty times a second, while Epona gallops, it does this:

1. It draws one line forward from a point 19 units above her feet. Did it hit something upright?
2. If so, it goes **5 units past** that spot and drops a plumb line. What it lands on is "the top". The top minus **the height of her own
   feet** is "how tall this is".
3. If that number suits her speed and there is decent ground further on, she jumps.

After that the jump is never judged again. So a fence only stops her if the wall carries a "no horses" mark, or the measured height is
out of range, or the ground beyond is bad. **Every trick is a way to spoil that one measurement**, or to let it be right about one thing and
then fly over a second thing the game never looked at.

She decides **230 to 150 units before the fence**. At full speed that is half to a third of a second before it, and she gets only 3 or 4 checks.

## 2. The 2005 trick: most likely explanation

**Certain:** if she really hopped, the game's own rule said yes. Nothing pushed her through.

**Best guess: you came down a slope towards the fence, a second or two after a carrot.** On the level she refuses the same fence every time, so it looks
like a fence she is not supposed to cross. There are two separate reasons in the code why coming from above works, one for each way a fence can be built:

* **The fence has no solid top** (a flat sheet, or one of the game's fences with its top switched off). The forward line tilts with the ground she
  is on. As she comes off the foot of the slope it still points down, so it meets the fence at its foot, at or just under the ground. Behind the
  fence there is only ground, so the "height" comes out as zero or less. At lower speeds the game then says "nothing to jump". **Above speed 13.8, in
  the second after a carrot, the code has no lower limit**, and it says "jump".
* **The fence is solid but too tall.** Height counts from her feet. From 20 units higher up, a fence 90 tall counts as 70, and she takes it.

| Test, one carrot, 23 starting positions | From above | On the level | From above, no carrot |
|---|---|---|---|
| Sheet without a top, 60 tall, reaching 6 into the ground; 18 degree slope ending 180 before it | **23 of 23** | 0 of 23 | 0 of 23 |
| The game's own fence object with its top switched off (types 4, 5 and 6; shape made up: 40 tall, 6 into the ground), same slope | **23 of 23** | 0 of 23 | 0 of 23 |
| Solid fence, 90 tall, from a bank 20 higher | **23 of 23** | 0 of 23 | 0 of 23 |

It also fits the one similar trick on record, a fence at Gorman Track that works "at a specific spot", and Great Bay is a beach that slopes down to the
water. It is still a guess about *your* fence. The other candidates are in section 4, and the steps below tell them apart.

### Try it on a console
1. Find the side where the ground **comes down** to the fence and levels out **140 to 200 units before it**: a third to half a second of full-speed
   galloping. The slope has to be easy to see. 10 degrees was not enough in the tests, 14 was. The steeper it is, the closer its foot may be.
2. Start at the top with a run-up of 3 seconds or more. Stick fully forward the whole time: letting go cancels the burst.
3. Aim **straight at the fence**. More than 26 degrees off, a late check makes her dig in and back away.
4. Press A for **one carrot 1.3 to 2.3 seconds before the fence**; aim for 1.7. Earlier or later failed every time or nearly.
5. If she hops, do it again on level ground with the same carrot timing. Refused there: it was the slope. Hops there too: it was only the carrot
   (trick 3 below).

If it does not work, keep the carrot timing and change one thing at a time:

| Change | If she now hops, the reason is |
|---|---|
| Come in 40 to 55 degrees off straight-on, from both sides | the fence is very thin (trick 4) |
| Come from below, climbing towards it | the fence has no top and the hillside behind it is mistaken for one (trick 5) |
| Start so that a step, rock or low fence she normally jumps is up to 100 units in front of it | only the first obstacle is judged (trick 6) |

### What would settle it for good
* **Your old video.** Was she coming down, level or climbing? How far off straight-on? How long between the carrot and the jump (0.65 to 1.75
  seconds means the high limit was active)? Did anything stand in front? Does she ever brake there?
* **The game file.** The harness can already read an area's shape from it and list every wall she can be made to jump, marking the ones that
  should be impossible: `build/epona scan extracted/n64-us/baserom/Z2_30GYOSON`.

### What her refusals tell you
| At carrot speed she... | It means |
|---|---|
| runs into it without reacting | too tall, too low, no top, marked "no horses", more than 60 degrees off, or no ground at all to land on |
| digs in and backs away, coming at an angle | the fence was a candidate; she was 26 to 60 degrees off and already too close |
| digs in and backs away, straight on | the fence may be fine, the **ground beyond** is not: too steep, marked, or more than 70 lower |

## 3. The full rule

| Her speed | When | Fence heights taken | Deciding distance | Landing checked at |
|---|---|---|---|---|
| up to 8.0 | walk, trot, stick not fully forward | none | | |
| 8.0 to 12.8 | **plain gallop, stick fully forward** (8.4 to 9.3), or carrot building up or fading | **19 to 25** | 80 to 159 | 276 ahead |
| 12.8 to 13.8 | carrot fading | **19 to 46** | 150 to 229 | 390 ahead |
| over 13.8 | from 0.65 to 1.75 s after pressing A | **19 to 72** | 150 to 229 | 390 ahead |

Whole numbers, level ground, straight on, solid fence, measured with the real code. Over 13.8 there is **no lower limit** in the code; on the level the
19 comes only from the height of the forward line. Also needed: less than 60 degrees off, wall not marked, top not steeper
than 35 degrees and not marked, landing ground not steep, not marked, and not more than 70 below her. At exactly 13.8 she jumps nothing.

**In the air.** The forward line is off. She still bumps into walls (tested 40 above her feet), and the jump is cancelled if there is water, a hole or
"no horses" ground under her. A cancelled jump puts her back one step. In the tests a low jump was about 230 units long and a high one about 390. You cannot
get off in mid-air. There is no special bridge jump in this game.

**On the ground**, without jumping, walls under **28** tall do not stop her at a walk or trot. At a gallop anything from 19 up does.

## 4. Ways over a fence she should refuse

Each was run with whole rides in the real code: 23 starting positions, and the same fence without the trick for comparison.

| # | Trick | What the test showed |
|---|---|---|
| 1 | **Down a slope at a fence with no top.** Section 2. Only over speed 13.8 | slopes of 14 to 30 degrees whose foot is 120 to 200 units before the fence. 23 of 23 when the sheet goes 6 or more into the ground; 10 to 23 of 23 in the best spots when it goes only 2 in |
| 2 | **Higher ground at a fence that is too tall.** Height counts from her feet | every 10 units of bank add 10 to what she takes. On an even downhill of 10 degrees she accepts up to 112 instead of 72. Steeper even slopes fail: the landing is too low |
| 3 | **Carrot timing.** The limit is 72 only for about a second | 50 to 72 tall: only when A is pressed 388 to 920 units (1.1 to 2.3 seconds) before the fence. 40 to 46 tall: 328 to 1260 |
| 4 | **Thin fence at an angle.** The probe goes 5 units along her nose, so at an angle it is less deep | 3 thick: 37 to 59 degrees only. 4 thick: anything but dead straight. 5 or more: any angle under 60. 2: 54 to 59 at best. 1 or less: never |
| 5 | **Climbing at a fence with no top.** The game tilts its line by only **half** the real slope, so the hillside behind the fence is mistaken for its top | bare sheets 40 to 60 tall: 23 of 23 on slopes of 10 to 16 degrees, 0 of 23 on the level |
| 6 | **Something legal in front.** The second fence is never looked at | up to 100 units behind a legal 30-tall fence: 23 of 23, even marked "no horses". **But 0 of 23 if its top is marked too**, except a few flukes at 20 units |

Two more ways need no jump at all (read in the code, not run):
* **Getting on across a fence.** Link may climb on from 75 units away and nothing checks for a wall between them.
* **Being put there.** Epona's Song places her at the listed point nearest to Link in a straight line, fences ignored. If she is on screen
  she walks to him instead. Where you last got off is stored, and she is put back exactly there without a check.

## 5. New: two bugs in the fence object itself

The ready-made wooden fence is an object with six types. In **types 4, 5 and 6** the game switches the top off so that she refuses. The slope
trick from section 2 beats all three. Besides that, two bugs bring the top back, and then she jumps them from level ground. Neither is in our catalogue of
known glitches.

**A. The top that comes back.** Whenever *any* solid object in the area appears, disappears or is switched, the game rebuilds its list of solid things. The
rebuild forgets which tops were switched off, for one update. If that falls inside her 3 or 4 checks, she jumps a fence that is meant to be
impossible. Shown with the real code: 0 of 23 rides normally, **23 of 23** when an unrelated object vanished at the right moment, with about 4 of the
20 updates in a second being right.
*To try:* put a bomb beside a large crate or barrel near such a fence, get on, and time the approach so it breaks a third to half a second before you
reach the fence. Bombs break them; plain arrows do not.

**B. The fence that arrives late.** A type 6 fence is away once the aliens have been beaten, and returns from **5:30 to 6:00 in the morning of the second
night**. If you are already in the area at 5:30, the code that brings it back forgets to switch its top off. Shown: **23 of 23** when already there,
**0 of 23** when entering at 5:31. Its arrival also triggers bug A for every other such fence in that area at 5:30.
*To try:* beat the aliens, be on Milk Road or at the ranch on Epona before 5:30 on night 2, and look for a fence that was not there a moment ago.

Which areas hold types 4, 5 and 6 is in the game file. Types 5 and 6 follow the alien story, so Milk Road and Romani Ranch are the likely places.

## 6. Place by place

* **Great Bay Coast, Zora Cape, Termina Field, Road to Ikana:** no special rules in the horse code. Whatever happens there comes from the shape of the
  ground. At Great Bay, water counts as a barrier, also in mid-air.
* **Gorman Track:** the odd one out. Here holes, drops and water do **not** stop her and she never brakes by herself. Best place to leave the map.
* **Romani Ranch, Milk Road:** the fences that follow the story (type 3 turns into a sign once you own Epona's Song; 5 and 6 follow the aliens).
* **Ikana Canyon and everywhere else:** she is not placed there normally, but riding through an exit takes her along, with no list of allowed areas.
* **Falling out while riding:** the usual "you fell" floors are ignored on horseback. Only 4000 units below zero counts.

## 7. What is not known
* The height, thickness, tops and marks of every real fence, and where the fence types stand.
* The exact curve of her jump. It is in the game file, so a made-up curve was used. It does not affect whether she jumps, only whether she gets across: the
  whole rides in sections 2, 4 and 5 assume a peak of 95 units.
* Nothing here has been seen on a console or an emulator.
* Sections 2 to 5 were run in the harness except the two ways without a jump. Section 6 was only read in the code.

## 8. Code trace
`EH` = `src/overlays/actors/ovl_En_Horse/z_en_horse.c`, `BG` = `src/code/z_bgcheck.c`, `UJ` = `src/overlays/actors/ovl_Bg_Umajump/z_bg_umajump.c`

| What | Where |
|---|---|
| Whole decision, every update | EH 3736-4012, called at 4353 |
| Not while jumping, stopping, rearing, backing up | EH 3802-3805 |
| Speed over 8.0; under 12.8 line 160, else 230 | EH 3807-3818 |
| Line from feet + 19, tilted by her pitch | EH 3820-3835 |
| "No horses" bit, or more than 60 degrees off (cos 0.5) | EH 3844; bit 31 of the surface word, BG 4230-4232 |
| Too close: 80 / 150; brakes if cos under 0.9 | EH 3848-3858 |
| Probe 5 past the wall, from feet + 120 | EH 3875-3889 |
| Top too steep (0.819), marked, or floor type 7 | EH 3911-3920 |
| Top lower than where the line hit | EH 3930 |
| Landing at 276 / 390; lower than 70 refused | EH 3950-3988 |
| Heights 19, 40, 72, 112 times 0.648 | EH 3989-4003 |
| **No lower limit over 13.8** (the heart of trick 1) | EH 4000; compare 3993 and 3998 |
| Tilt is set after the jump check, so it lags one update behind | EH 4353-4354, 3652 |
| Full-stick gallop goes past 8.0 | EH 1105-1119 |
| Carrot: 16 updates up to 15, then 0.06 less per update | EH 1084-1099, 4014-4040 |
| Half-slope bug: ground sampled 30 apart, divided by 60 | EH 3576, 3595, 3611 |
| Jumps: speed at least 12 / 13, free fall after frame 17 / 23 | EH 1737-1796, 1836-1894 |
| Jump cancelled, put back one step | EH 3509-3546; ground checks 3548-3646 |
| Wall bump at feet + 40, radius 35; on the ground 11.25 lower because gravity is applied first | EH 3761, `z_actor.c` 1689-1720 |
| Gorman Track exceptions | EH 3521, 3849, 3903, 3915, 3978, 3984 |
| Fence types, top switched off | UJ 124-173 (164, 167) |
| Bug A: rebuild ignores the switch | BG 3029-3032; the normal path respects it at 2911-2912; triggers at 2713, 2733, 2740, 3110, 3122 |
| Bug B: late fence, no switch-off | UJ 189-206 (191, 200) |
| Crates and barrels vanish | `z_obj_kibako2.c` 213, `z_obj_taru.c` 281 |
| Climbing on, no wall check | EH 4422-4448 |
| Song spot | EH 607-676 |
| Stored spot, riding into any area | `src/code/z_horse.c` 119-158; saved in `z_player.c` 16799-16805 |
| Falling out while riding | `z_player.c` 6493, 12555-12568 |
