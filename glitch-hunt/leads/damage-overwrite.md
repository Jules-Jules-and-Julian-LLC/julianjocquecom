# Damage Flag Corruption: why it happens, and three uses we have not seen written down (damage-overwrite)

Status, 25 Dec 2026: **the waterfall works in the real game** (N64 US, emulator; not on a console), with buttons only from the central room on.
The knights of Igos and Igos himself, a torch in Woodfall Temple and bronze boulders also work in the real game, with control runs. Giant and ordinary boulders and snowballs were not tried there.

**This glitch is known.** Players call it Damage Flag Corruption and found it in October 2026. The ZSR.GG page on it (read as a search extract)
already names the Deku bubble as well as the magic spin and the Fierce Deity's beam, with a fairy, bugs, fish or spring water, for powder keg damage,
mirror shield light damage "and more". What we add is the exact frames, the memory gap each one needs, and three targets we have not seen described:
the Great Bay waterfall, the torch, and the plain arrow on a fallen knight.

When one of Link's attacks hits something, the target does not write down what kind of attack it was. It keeps the *address* of the attack in
memory and looks there when it reacts. Starting a bottle action freezes most targets before they can react. While they are frozen the spin's
wave (or the arrow) is deleted, and its memory is handed to whatever comes out of the bottle. When the target wakes up it looks at the old
address and reads the wrong kind of attack. With spring water it reads "powder keg".

Commands: `cd leads/harness-damage && ./build.sh && ./build_full.sh && ./build/full_run`

## In the real game

Great Bay Temple, central room: the waterfall in front of the north door. Deku Link froze it **without Ice Arrows**, climbed the wall behind it and went
through the door. By the map, the next room has a chest with a stray fairy.

1. Have the Deku Mask, magic, and a **fish in a bottle**. Enter the central room from the front of the temple.
2. **Go back out the way you came and in again, twice.** This is what makes it work (see below).
3. Put on the Deku Mask. Walk along the low pipe, round the ring in the middle, and on until you are about 115 units from the middle of the waterfall
   (in the test: at z -430, where the pipe widens).
4. Hold B for 16 updates (0.8 seconds) and let go. Deku Link goes into the first-person view, holding Z does not prevent that.
5. **Press A one or two updates later** to leave that view, then **the fish on the 5th update** after letting go (0.25 seconds), the moment the bubble bursts.
6. The waterfall freezes when the bottle action ends, about 6 seconds after the press. Run at it and climb.

The fish press moves with the distance: 4th update at 107 units, 5th at 116, 6th at 129 and 138. R or Z in place of A also kept the hit.

| Run | First free gap | The waterfall read | Result |
|---|---|---|---|
| Out and in twice, fish on the 5th | 0x2A40 | `0C03FB9C`, as predicted below | frozen, through the door 8 seconds later |
| Same, no fish | 0x2A40 | 00010000 | keeps running, 21 seconds of running at it did not get him behind |
| Not gone out and in, fish on the 5th | 0x770 | 3F800000 | keeps running |

**Why twice:** the fish needs a gap of 0x28C0 bytes, and the bubble must sit at its start. On the first visit smaller gaps come first. After one trip out and in the first
gap is 0x1290, after two 0x2A40, after three 0x3B30. It worked in all 13 orders of mask and trips tried with two trips or more.

**Written to memory:** items, magic, time, the warp to the temple, and Link's place on the walkway just before the central room.

**Not found:** thawing the three frozen waterfalls in the see-saw room. The first gap there stayed too small in 10 short routes.

**Rerun:** `python3 machine/real/play_damage-overwrite.py`, result in `machine/real/results/damage-overwrite.json`.

---

**Knights and Igos** (`machine/real/play_damage-overwrite-2.py`). Knock him down with the sword and step back 90 to 130 units. In first person, shoot quick plain arrows: hold 10 updates,
let go for 2. Press R on the update after the last shot and the bugs two updates later (3rd update after letting go). He dies when the bottle action ends. The arrows before the last one
are needed: the room has two small gaps (0x8D0 and 0x6B0 bytes) that the bugs' program does not fit into, and arrows still in the air fill them. Normally the 6th or 7th arrow counts;
fewer if something else, such as a dropped heart, already fills a gap. Before the next knight, wait until the old bugs are gone. Controls: arrows without a bottle, one arrow with bugs,
spring water instead of bugs: he gets up. The set-up was generous: 20 hearts, double defence, Gilded Sword, Hero's Shield, three bottles of bugs.

**Torch** (`play_damage-overwrite-3.py`). Woodfall Temple, main room, 190 units away on the same floor. Bow in first person, stick fully back for 5 to 7 updates, let go, R on the 1st update,
fish on the 3rd. One arrow is enough. Controls: no bottle, bugs, fish one update early and a flat shot all leave it unlit.

**Bronze boulders** (`play_damage-overwrite-4.py`). Stand 75 units away with your back to it, hold B for 32 updates, spring water 15 to 17 updates after letting go. Or a plain arrow from
110 units and bugs on the 3rd update. On the Road to Ikana a gap of 0x1400 bytes has to be filled first: 8 arrows as fast as possible. In the Deku Palace garden, spin plus bugs works too.
In Mountain Village it is unreliable: butterflies sometimes take the memory first. Controls: spin or arrows without a bottle, water 4 updates early, and one arrow in Ikana leave it standing.

**Corrections to the text below:** the bottle goes on update 3 after letting go in first person (4 from about 270 units), not 2. Zora egg and Deku Princess give nothing here. After spring
water the word read at a bronze boulder is AFB20034, part of the water's program, not F7CFFFFF.

## The first recipe, written before the game file was available

*Use the one above. Wrong here: Z does not keep him out of the first-person view, and a first visit ("enter the room fresh") does not work.*

We have not seen this target described anywhere. One frame is 1/20 of a second. 100 units is about one and a half times Goron Link's height.

1. Be Deku Link with magic, and with a **fish in a bottle** on a C button. Enter the room fresh, with no other fish swimming in it.
2. Stand 60 to 100 units from a flowing waterfall, facing it, and **hold Z** the whole time (so you do not go into first person).
3. Hold B for 16 frames (0.8 seconds), then let go.
4. Press the bottle button on the **4th frame** after letting go (0.2 seconds). That is the frame the bubble pops on the water.
5. Wait. The fish comes out and the action ends about 6 seconds after the press.
6. No luck? Move the press by one frame either way, then leave the room and come back before trying again.

**It worked:** the waterfall freezes the moment the bottle action ends. On a PC the same steps on a frozen waterfall thawed it, not tried in the real game.
**It did not:** the fish drops out and the waterfall keeps running.

What it would let a runner do early: freeze and thaw the temple's waterfalls without owning Ice Arrows or Fire Arrows.

## Short answers

- **Cause:** a stale memory address, not a damage table. No table is read out of range (see "Is a table involved?").
- **The known trick is reproduced:** quick spin, bottle on frame 14 or 15, spring water: the giant boulder breaks on frame 135.
- **Best spin for it:** a charged spin that is *not* fully charged. It gives three good frames (14, 15, 16) instead of two.
- **These never work:** the big spin (full charge with the Great Spin upgrade) and the Great Fairy's Sword. Link is still busy when the wave ends.
  Without the upgrade every charged spin is the good kind, however long you hold B.
- **The press is never remembered.** Pressing early does nothing. It has to be a fresh press on the right frame.
- **It also needs luck with memory**, which is why set-ups differ from room to room. See "The memory condition".

## Timing (real Link, every frame tried)

| Attack | Frame 0 is | Bottle frames that work |
|---|---|---|
| Quick spin, Kokiri or Gilded Sword, with or without the Great Spin upgrade | the wave appears | 14, 15 |
| Charged spin, let go before full charge (B held 22 to 46 frames) | B is let go | **14, 15, 16** |
| Big spin; any Great Fairy's Sword spin | | none of 0 to 22 |
| Plain arrow, target 40 to 220 units away | the arrow leaves | 2 |
| Plain arrow, 280 to 460 units | the arrow leaves | 3 |
| Plain arrow, 520 units or more | | none |
| Deku bubble blown 16 frames, 60 / 100 / 140 / 180 / 220 units | the bubble leaves | 4 / 4 / 6 / 9 / 11 |
| Deku bubble blown 36 frames, same distances | the bubble leaves | 8 / 7 / 12 / 16 / 19 |

For shots the bottle has to start on the exact frame of the hit. **In first person the bottle button only ends the aiming.** Press A, R or Z on
frame 1 to leave the view, then the bottle on frame 2 (this worked for the arrow at 100 and 250 units).

## The memory condition

The game always uses the first free gap that is big enough. What lands on the old address depends on the gap the attack was sitting in:

| Attack + bottle | Gap needed | What lands there |
|---|---|---|
| Spin + spring water, giant and ordinary boulders | 0x1D0 to 0xDCF bytes | the water itself |
| Spin + spring water, bronze boulders | 0x1D0 bytes or more, any size | the water, or its program code |
| Arrow or bubble + fish | 0x28C0 bytes or more, or the open end of memory | the fish's program code |
| Arrow or bubble + bugs | 0x37F0 bytes or more, or the open end of memory | the bugs' program code |

In the last two rows the target reads a piece of *program* as if it were a damage type. The bits happen to match real ones. The content must not
already be in the room (another fish, other bugs), because then its code is already loaded somewhere else.

## What reacts to what (one hit, open end of memory)

| Target | Plain arrow + | Deku bubble + |
|---|---|---|
| Great Bay waterfall, freeze or thaw | nothing (the arrow is not used up) | **fish**, seahorse |
| Fallen knight of Igos dies | **bugs**, Zora egg, Deku Princess | bugs, Zora egg, Deku Princess |
| Torch lights | **fish**, seahorse | nothing (bubbles do not touch it) |
| Bronze boulder breaks | bugs, Zora egg, Deku Princess | same |
| Large snowball breaks | fish, bugs, Zora egg, Deku Princess, seahorse | same |
| Giant or ordinary boulder | nothing useful | nothing useful |

An empty bottle action, spring water or a fairy did nothing in any of these cells.

## Ranked by use to a runner

| # | Glitch | What it could skip | Known? | Value | Sure? |
|---|---|---|---|---|---|
| 1 | Spin + spring water on a giant boulder | Powder Keg for the Goron Racetrack and Romani Ranch | yes | 9 | 5/5 |
| 2 | Deku bubble + fish on a Great Bay waterfall | Ice and Fire Arrows for the waterfalls | this use not found described | 7 | 5/5, played in the real game |
| 3 | Plain arrow + bugs on a fallen knight of Igos | light (Mirror Shield, burning the curtains) to finish them | this use not found described | 7 | 3/5 |
| 4 | Plain arrow + fish on an unlit torch | Fire Arrows or carrying a flame | this use not found described | 5 | 3/5 |
| 5 | Spin + spring water, or arrow + bugs, on a bronze boulder | Goron punches | this use not found described | 5 | 4/5 |
| 6 | Same on large snowballs and ordinary boulders | explosives, Goron form | this use not found described | 3 | 4/5 |
| 7 | Plain arrow + Elegy of Emptiness on a torch, with a statue already out | as 4, without a bottle, Ikana area only (`z_message.c:4696-4702`) | this use not found described | 2 | 2/5 |
| 8 | Fierce Deity beam + water or fairy on a stunned Gyorg | nothing real, he is easy by then | this use not found described | 1 | 2/5 |

**Test plan, 3 (knights).** Knock a knight down and wait half a second (he ignores hits for 10 frames). He stays down 150 frames. Hold Z, shoot a
plain arrow into him from about 100 units, press the bottle with bugs 2 frames after letting go. He should die when the action ends. Igos
himself goes through the same check when he is down (read in the code, not run).

**Test plan, 4 (torch).** The arrow must pass 50 to 80 units above the torch's base, where the flame would be. A flat shot from the same floor is
probably too low, so stand higher with Z held (bottle on frame 2), or aim in first person (R on frame 1, bottle on frame 2).

**Test plan, 5 (bronze).** Exactly the known trick, but it should work in more places, because the gap can be any size.

## The cause, step by step

All of this was read in the source and also happened in the runs.

1. The spin creates the wave as its own object. `z_player.c:5487`, hit area each frame `z_en_m_thunder.c:368-400`
2. On a hit the target stores "I was hit" and two addresses into the attacker, nothing else. `z_collision_check.c:1690-1693`
3. On that same frame Link starts the bottle: the press sets the item (`z_player.c:4511-4554`), then two freeze flags are set (`z_player.c:7970`).
4. Those flags stop whole groups of objects, boulders, torches, waterfalls and bosses among them. `z_actor.c:2662` The hit stays unread.
5. The wave deletes itself because Link is now in an action. `z_en_m_thunder.c:396-398`, `z_actor.c:2610, 3656` The memory is not wiped. `__osMalloc.c:414`
6. 76 frames into the action the bottle's content is created (`z_player.c:17911-17975`, list at 17921-17933) and gets the first gap that fits:
   the wave's. Spring water has every damage bit set except three: `0xF7CFFFFF`. `z_obj_aqua.c:48`
7. After 120 frames the flags clear (`z_player.c:4410`), the boulder runs, follows the old address and finds the powder keg bit.
   `z_obj_hugebombiwa.c:312` It also checks that the "bomb" is within 250 units, and the water is.

**When a hit survives the freeze** (run): enemies, props and bosses keep a hit made on the frame the action starts. Switches and background pieces run
before Link, so they need the hit one frame *later*. Characters and item objects are not frozen and never keep it.

**Is a table involved?** No. The sword damage table (`z_player.c:5627`) is read once when a swing starts, and its index is clamped first
(`z_player_lib.c:1647-1655`), so it cannot run past the end. Nothing recalculates the wave's damage type after it is made.

## Memory values that confirm it (US version)

"Kept address" is what the target stored. Read the word it points to before and after the bottle.

| Target | Kept address at | Hit waiting | Before | After the bottle |
|---|---|---|---|---|
| Giant boulder, spin + water | object +0x180 | +0x155, bit 0x02 | 01000000 | F7CFFFFF |
| Waterfall, bubble + fish | object +0x180 | +0x155, bit 0x02 | 00010000 | 0C03FB9C |
| Torch, arrow + fish | object +0x1CC (lit when +0x1DC is not 0) | +0x1A1, bit 0x02 | 00000020 | 0C03FB9C |
| Knight, arrow + bugs | object +0x5D8 | +0x5CA, bit 0x02 | 00000020 | AE20034C |

The kept address is the attacker's block +0x15C for the spin and +0x1C0 for an arrow or bubble. The memory list starts from `0x801F5100`.
To see in advance whether a room is suitable, look for the first free gap of 0x280 bytes or more: it must also be at least 0x28C0 (fish) or
0x37F0 (bugs). `0C03FB9C` contains the address of a US game function, so **the fish variants are predictions for the US version only**.

## Ruled out

- **Zora fins:** they hang in the air during a bottle or ocarina action and are never deleted (`z_en_boom.c:291`, and run). An earlier version of
  this file claimed otherwise because of a simplified test fin.
- **A fairy on Majora's Mask boulders:** it lands exactly on the old block, but the value read there is an animation counter. No keg bit.
- **Bombs, hookshot, punches, sword blade:** bombs freeze too, items are blocked while the hookshot is out, the rest belong to Link himself.
- **Goht dying in one hit:** the freeze resets the damage effect before he reads it.

**The three findings in `audit/raw/c153.json`.** Finding 0 is right, with two additions: the hit must land on the frame the bottle starts, and the gap must be
0x1D0 to 0xDCF bytes. Finding 6 (ice blocks) is a real pattern but one frame off and of no use, since they only accept fire. Finding 1 (Link cannot be
pushed during an item action) is right as far as it goes (`z_player.c:12837`). Whether that lets him pass through things was not tested.

## Limits

- **Not checked in the real rooms yet:** whether 3 to 5 get the gap they need; which rooms have these
  targets within reach; whether other fish or bugs are loaded there.
- The height the arrow or bubble leaves Link's hand was set by me (45, 60 and 40 units), because it comes from his drawn pose. Real hit frames may
  differ by one.
- The knight was a stand-in body around the game's own knight data and damage code, with the hit area placed by hand.
- 5 to 8, the egg, princess and seahorse cells and the thawing were run with a simplified Link, not the real one. Its timing matches.

Numbers: `harness-damage/results-full.txt` (real Link), `results.txt` (memory, targets, contents), `results-link.txt` (button timing).
Run it again: `harness-damage/README.md`
