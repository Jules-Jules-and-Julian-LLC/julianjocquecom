# Bottle duplication at the shops, made easy: a fish on the floor, or R and mashing

**Status, 25 Dec 2026: works in the real game** at the Curiosity Shop (US version in an emulator, buttons only), with a fish and without. Kotake's gap was tried separately, see `stale-cursor.md`.
Everything from "Short version" on is from before that: the game's own code run on a PC in a **made-up room**. Not tried on a console. Leads c105-0 and c035-0. **The fish part is already known:** ZeldaSpeedRuns (Collection Delay page, credited in our
catalogue, `catalog/known-b.md`) says a bottled fish dropped at Link's feet makes this duplication "extremely easy". The same page also describes
the money loop: drop a fish, sell the Gold Dust, swing an empty bottle, take the 200 rupees, repeat. What we add is numbers, the check with bugs, the
version with R and no fish, and the same trick at Kotake's. (Web search, 25 December 2026.)

## In the real game

Tried on 25 Dec 2026 with `machine/real/play_c035-0-mash.py`. Result: `machine/real/results/c035-0-mash.json`. One update is 1/20 of a second.

| At the Curiosity Shop | Rupees | Gold Dust |
|---|---|---|
| Hold R and mash an empty bottle's C button | 200, and again 200 | **still full after two sales** |
| R held, no mashing (control) | 200 | gone |
| A fish at Link's feet, C on its bottle 25 updates later | 200 | **still full** |
| No fish, nothing pressed (control) | 200 | gone |
| START on the free update, Gold Dust moved to C-Down | 200 | **still full**, but see below |

- **The numbers below hold.** The free update is the 6th after the A press, with R also the 7th. Mashing every second update hits from 1 of 2 starting points, with R from 2 of 2. Every third: 1 of 3
  and 2 of 3.
- **START version:** if C-Down already holds an item, the two swap, and the item that lands on C-Left becomes the empty bottle. In our run that was the Bunny Hood. Leave C-Down empty.
- The shop's real counter does not get in the way. After pouring the fish Link stands a step back and has to walk up to the counter again.
- Set by memory: items, night 1 at 22:30, Link inside the door. Bugs were not tried.

## Short version

- When the Curiosity Shop man buys what is in a bottle, his text closes first, then Link is paid and the bottle is emptied. In between Link
  is free for **1 frame** (0.05 s). The game empties whichever bottle button was used last, so another button on that frame fools it.
- **A fish on the floor beside Link holds the payment back for seconds.** In the run it worked every time from the best spot.
- **Bugs do not do the job.** They crawl off. From the best spot they gave more than one frame in 13 of 100 tries, a full second in 4.
- **Nothing needs to be lost.** Press the C button of a bottle that is *already empty*. The game empties that one. Link is paid and the sold
  bottle stays full.
- **Without a fish:** hold R and mash that same C button, 10 presses a second. That hit in the run whatever frame the mashing began on.

**Can a person now do it every time?** With a fish, yes as far as the code goes, if the talk is not dawdled over. The real shops' walls and
text lengths still have to be checked in the game.

## Try it (Curiosity Shop)

You need a bottle to sell (Gold Dust, Chateau or Big Poe pay 200) on C-left and a bottle with a fish on C-right.

1. Stand at the counter a short step to one side of the talk spot. Face along the counter, towards the spot.
2. Press C-right and let the fish out. It should land where Link will stand when he talks.
3. Turn to the man at once and press A. The shop puts Link on his usual spot, next to the fish.
4. Go through the talk briskly, show C-left, accept the price.
5. The text closes and **no rupees come**. Link can move. That is the sign that it works. Stay beside the fish.
6. Press **C-right**, the bottle the fish came out of. Mash it if you like. Link scoops up the fish; press A at its text.
7. Now the payment comes. C-left should still be full, and C-right is empty again: the fish was the price.

**To get an extra bottle instead**, replace step 6: press START, put any item you do not need on C-left, close the menu, and wait
for the fish to vanish or step away from it. That item's place in the menu becomes an empty bottle, and the sold bottle stays full.

**Without a fish:** have an empty bottle on C-right. Hold R (human Link with a shield) from the last A press and mash C-right.

**At Kotake's** (20 rupees a mushroom): sell one mushroom normally, **leave the shop and come back**, talk to her once and leave the talk. Then
do the same with a mushroom on C-left. Pour the fish from her counter and step right up to it. Her talk is longer, so hurry.

## What makes it fail

- **Too slow.** The fish vanishes 20 seconds after it lands and blinks for the last 3. From the moment Link can move again, about 17 seconds are left for
  the whole talk. Do the trick before it blinks. If he also has goods for sale (always on day 3 until his special item is bought) there is more text.
- **Too far.** The fish must stay within 50 units of Link, a bit more than his own height. Any side will do, even behind him.
- **Walking away without pressing anything.** Then the normal payment comes and the sold bottle is emptied.
- **Taking a normal item on C.** In both shops bombs, bow and the like are greyed out and do nothing. Bottles and masks work. A mask on that
  button would be lost: its place becomes a bottle. Through START any item can be used.
- **B** does nothing. The sword is greyed out indoors.

## What the run showed

Link was moved by stick and buttons only. Text boxes were set to 25 frames, with A pressed 5 frames later: a talk of 9 seconds at the
Curiosity Shop, about 14 at Kotake's.

| 1000 random tries each | Curiosity Shop: free frames, lowest / middle | Kotake |
|---|---|---|
| Nothing on the floor (control, 20 tries) | 1 / 1 | 1 / 1 |
| Fish, best spot | **169 / 169** (8.4 s) | **53 / 53** (2.7 s) |
| Fish, a less careful spot | 1 / 105, over one frame in 95 of 100 | 1 / 93, over one frame in 99 of 100 |
| Fish out of reach (control, 50 tries) | 1 / 1 | - |
| Three bugs | 1 / 1, over one frame in 13 of 100 | 1 / 1, never in 1000 |

With the fish at the best spot only the clock counts. At the Curiosity Shop any talk of 15 seconds or less left at least 2 seconds; one of 18 left nothing.
At Kotake's a talk of 13 seconds left 4 seconds, one of 16 less than 1.

| What Link does 1 second into the wait (200 tries each, both shops) | Sold bottle | Lost |
|---|---|---|
| Nothing | emptied | the contents, as normal |
| C button of the emptied fish bottle | **still full, 200 of 200** | the fish |
| START, move the sold bottle to the empty C button | **still full, 200 of 200** | nothing (the fish vanishes by itself) |
| START, put beans on the sold bottle's button | **still full, 200 of 200** | the beans, whose place is now a bottle |

He was paid every time (200 or 20). The same presses without a fish at that moment did nothing (control).

**One-frame version, no animal, both shops.** Exactly one frame works: the 6th after the last A press (0.3 s). Holding R adds the 7th. Mashing
an empty bottle's C button on every second frame worked for 1 of 2 starting points, and for 2 of 2 with R held. At 6 to 7 presses a second with R it is 2 of 3.
Our earlier note said the 4th frame; that rig closed the text box too early.

**c035-0, run as written** (START on the free frame, sold Gold Dust moved to the empty C-down): +200 rupees, dust still in its bottle on
C-down, no item touched. C-left, the old button, turned into an **empty bottle that is not in the menu**. It is a real extra bottle for as
long as nothing else is put on that button: it caught a fish that we had put on the floor, poured it out, caught it again and sold it for 20 rupees. The game does not
count it when it looks for an empty bottle, so gifts of milk or potion will not go into it. The game wrote one stray byte outside the
item list, in the notes of an unused scene; we saw no harm from it.

## Best use

- **Money:** the bottle of Gold Dust, Chateau or Big Poe is still full, so it can be sold again for another 200 rupees. One fish per sale, or none
  with R and mashing. (Each sale was run once from a fresh start, not many in a row.)
- **Extra bottles:** START and an item you do not need, once per sale. Known use; the fish just makes it safe.
- At Kotake's the same mushroom can be sold again too, but it pays only 20.

## Code trace

- `z_en_fsn.c:1000-1033`: accepting closes the box, then `EnFsn_GiveItem` (`:1040-1056`) offers the rupees each frame and empties "the held button" only
  once Link has taken them (`:1048`). `z_en_trt.c:362-388` is the same for text 0x889.
- `z_message.c:3692` (`Message_GetState`): "closing" is only reported on the last closing frame, so Link leaves the talk on frame 3. The end of the camera
  scene holds him on 4 and 5. Frame 6 is free.
- `z_en_fish.c:887-888` with `:241-256`: a fish within 50 units offers itself with `GI_MAX` every frame, whichever way Link looks.
  `:508` gives it 400 frames once it lands, `:586` lets it blink from 60.
- `z_actor.c:2243-2271`: that offer replaces the shopkeeper's. Items update after shopkeepers (`sCategoryFreezeMasks`, `:2662`), so the fish
  is always last. They also keep running during the talk. `z_player.c:9455-9456`: Link ignores `GI_MAX`, so nothing is handed over.
- `z_en_mushi2.c:1228-1229`, `:258-278`: bugs need to be within 32 units, and crawl at 1 to 2 units a frame.
- `z_player.c:3886` (`Player_ProcessItemButtons`) sets the held button when a C item is used. `z_parameter.c:3222` (`Inventory_UpdateBottleItem`) writes the
  empty bottle to that button's slot, unchecked. An emptied-out button has slot 0xFF: the stray byte.
- `z_en_fsn.c:773-778`: talking puts Link at x = 1, z = -34. The talk spot is x -50 to 15, z -35 to -20. Kotake's is x -50 to -25, z -19 to 30 (`z_en_trt.c:866-868`), without moving him.
- `z_en_trt.c:1577-1578`: Kotake only offers to buy again if the first mushroom was already sold **when the shop loaded**. Hence "leave and come back".
- Bottles may be used in both shops: `RESTRICTIONS_INDOORS` (`scene_table.h:29`, `:35`) greys the sword and ordinary items, not bottles or masks (`z_parameter.c:2100-2188`).

## What needs the game file

- The real walls and counter. We placed the counter so that Link leaning on it stands where the shop puts him.
- How far in front of Link the fish drops. We tried 15 to 45 units; from the best spot at the Curiosity Shop it made no difference.
- The real length of the texts and of Kotake's waking up. That decides how much time is left, above all at Kotake's.
- Opening and closing the pause menu was skipped; its item-moving code is the real one.
- First thing to check: pour a fish at the counter, sell, and see whether the text closes with no rupees.

Rig, commands and saved output: `harness-shop-gap-bugs/`.
