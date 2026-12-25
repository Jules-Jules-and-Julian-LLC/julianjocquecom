# Hot spring water that never cools

Written 24 December 2026 from the decompilation at /home/user/zeldaret/mm (US N64). No ROM: nothing here has been tried in the real game.
Data version: `never-cooling-water.json`. Programs and full output: `harness-hotwater/`.

## The short version

- **The effect is real.** Hot spring water held in any item square outside the bottle row never cools. The game's own code ran for 60 game minutes, 10 pauses, a loading zone, the Song of Time, and an owl save with power off. It stayed hot each time.
- **It is not new.** Speedrunners know it, and the memory writes that come with it, as **Bottle Adventure** or **Bottle Corruption**. The Majora's Mask Randomizer's logic has an entry for it.
- **What I could not find written down** (five searches):
  1. Doing it with the October 2026 stale cursor. That needs one bottle and nothing else: no trade item, no six bottles, no other duplication.
  2. The bottom-row version. It has no side effects, and leaves you a second real bottle.
- **What it is worth.** It melts the ice that Fire Arrows are meant for, Snowhead Temple included. **It does not free Goht.** His ice only accepts a Fire Arrow, so the water alone does not finish Snowhead.
- **The memory writes** are mostly harmful. One is handy: a refill in the trade-item square stops all six normal bottles from cooling.
- No other bottle content and no other timer has this bug.

## Try it tonight

### What you need

- The US N64 game. (Other versions: the menu half is probably the same. The memory effects will differ.)
- One bottle, on **C-left**. Something you can spare on **C-down**.
- An **empty** square in the **bottom row** of the Select Item page (the bottle row).
- A hot spring where you can pause: the Goron Graveyard spring (needs the Goron Mask), the hot spring grotto at Twin Islands (its entrance is iced over), or Beneath the Well.

### Recipe 1: one scoop, a copy that never cools, and a second bottle

1. Stand beside the spring with the empty bottle on C-left.
2. Press START. On the Select Item page, move the cursor to an **empty square in the bottom row**. Close the menu while still on that page.
   *You see:* nothing special. The game remembers where the cursor is. **Do not go through a loading zone before step 5**; that wipes the memory.
3. Press C-left to scoop, and close the message.
   *You see:* hot spring water on C-left. Its 60 seconds are running.
4. Let go of the stick. Press START. On the first instant the menu responds, flick the stick **straight down** and press **C-down** together.
   *You see, if it worked:* hot spring water on **C-down**, while the square under the cursor is still **empty**.
   *If nothing was equipped:* you were early or late. Pour the bottle out, scoop again, and repeat this step. Each try needs a fresh use of the bottle. The cursor is already parked.
5. Close the menu and wait about a minute.
   *You see:* a message that the water has cooled, and C-left turns into plain spring water. **C-down stays hot.** That is the proof.
6. Walk to some ice, stand right against it, and pour with C-down.
   *You see:* the ice melts, and the empty square from step 2 now holds an **empty bottle**. You have two bottles.

**Difficulty.** The stick and the button must land on the same single menu frame (1/30 second). Of 888 timings tried, exactly one worked. Tilting the stick early and holding it always fails. Try it with frame advance first if you can.

**Looking after the copy.** It exists only on the button, so do not equip anything else on C-down. It survives loading zones and owl saves. It survives the Song of Time only if no normal bottle holds hot water at that moment; let the first one cool first.

### Recipe 2: a refillable bottle that never cools

Same steps, but park on an empty square in the **top row** and flick the stick **up**. After the first pour, that square holds a bottle. Refill it as often as you like; it never cools.

**Choose the square with care.** If it holds an item, the first pour destroys that item. Every *refill* also has a side effect (Recipe 1 has none):

| Top-row square | What each refill does | Verdict |
|---|---|---|
| Ocarina | Day 3 lottery number becomes 0-0-0; the coloured-mask puzzle in the Oceanside Spider House can no longer be solved | Never with a real Ocarina there |
| Bow | Bombers' code becomes impossible to type; the last three spider house masks become the same colour. Both permanent for that file | Avoid |
| **Fire Arrow** | Resets Epona's saved spot | **Best choice** |
| Ice Arrow | C buttons go dead until the next loading zone | Usable |
| Light Arrow | No sword for five minutes (any potion or milk cures it); **the Doggy Racetrack should crash** until the Song of Time or a game over | Avoid |
| **Trade item** | All six normal bottles stop cooling, if this refill is done **last**. Spoils the Day 1 and Day 2 lottery numbers | Useful. Emptied by the Song of Time |

All of them also scramble a saved scarecrow song.

### Recipe 3: the old way (known Equip Swap)

Needs something in the last column of the item page. Scoop, press START, put the cursor on the hot water, press **R**, then **Z**. As the item page stops turning, push the stick **up-left** and press **C-down** together. It needs no parking and no fresh bottle use, but it is just as tight: 1 working timing out of 256.

### Skipping the hard input to test the effect

With a practice ROM or cheat device, set these two bytes after step 3, then go on from step 5. This tests the effect, not the input. I have not tried it.

- `0x801EF6BE` = `20` (item on C-down: hot spring water)
- `0x801EF6CE` = `13` (its square: second bottle square)

## What it would mean for a run

Normal hot water lasts 60 seconds, and Song of Soaring already covers a lot of ground in that time. So the gain is only where you need it far from a spring, or many times.

| Place | Meant for | Would never-cooling water do it? | How sure |
|---|---|---|---|
| **Snowhead Temple's ice** (bridge room, elevator room, iced stairwell, compass room, fourth floor, raising the pillar, four stray fairies) | Fire Arrows | **Yes.** The randomizers' logic lists all of these | High for the melting rule, medium per room (room data needs a ROM) |
| **Goht** | Fire Arrow | **No.** His ice checks for exactly a Fire Arrow | High |
| Great Bay Temple boss key and frog; one Stone Tower stray fairy | Fire Arrows | Yes, by randomizer logic. Great Bay also needs Ice Arrows and reversed water, and other tricks already skip the Fire Arrows there | Medium |
| Path to Mountain Village without the Bow; the smithy; the Goron Elder; the Twin Islands grotto | Fire Arrows or hot water | Yes, but normal hot water plus Soaring already does | High |
| Medigoron's cave (powder keg) | Fire Arrows, or clearing Snowhead | Yes, combined with a known height or shield trick | Medium |
| Torches, webs and curtains that need fire | Fire | **No.** Water never lights anything | High |

**My view:** useful, not a route breaker. It pays off only if a route already has another way to wake Goht. I saw one second-hand mention of melting Goht's ice with a Deku Stick "action swap" (a TASVideos low% discussion). I could not check it. If it holds, the two together would be Snowhead without Fire Arrows.

### Everything in the game that reacts to poured water

Pouring creates `Obj_Aqua`. It does no damage, is 10 units tall, and spreads to about 25 units on the ground for about 70 frames. Hot and cold water carry the same hit flags. Only actors that ask "is this the hot kind?" can tell them apart.

**Only hot water works**

| Object | Check | Notes |
|---|---|---|
| Ice block, `Obj_Ice_Poly` | z_obj_ice_poly.c:188-200 | Also used around frozen switches, hookshot posts, the Goron Elder, and frozen Wallmasters, Wolfos and Redeads. Sets its switch when melted. In Termina Field, melting one melts all (204-218) |
| Frozen Goron, `En_Go` | z_en_go.c:2451-2460 | |
| Gibdo, `En_Talk_Gibud` | z_en_talk_gibud.c:72, 211, 666 | Beneath the Well; one asks for it |

**Any water works** (cold too, so nothing gained)

Bean plant (z_obj_bean.c:565), sun block (z_obj_lightblock.c:121-124), sun switch (z_obj_lightswitch.c:327-329), bomb (z_en_bom.c:506, explodes), bomb flower (z_en_bombf.c:167-169, explodes), Igos's head (z_en_knight.c:3209), Twinmold's debris (z_en_tanron5.c:354), Ikana mirror (z_bg_ikana_mirror.c:296).

**Water cannot touch these**

- They only accept Link's own attacks: Goht (z_boss_hakugin.c:388-406, 1619-1620), torches, icicles, the big icicle, `Obj_Iceblock`, both boulder kinds, both snowball kinds, Freezards, eye switches.
- They have no hit area for it: ice floes, drift ice, breakable walls, and the gravestones.

### Uses for the other memory writes

| Write | Verdict |
|---|---|
| Lottery, Ocarina square | Day 3 always wins with 0-0-0. Prize is 50 rupees. Saved in the file |
| All normal bottles stay hot, trade-item square | **Useful.** 6 of 6 still hot after 10 minutes, a loading zone and an owl save |
| Race state, Light Arrow square | Harmful: the racetrack crash |
| Bombers caught = 23, Light Arrow square | Catching one Bomber would count as all five, but the hide-and-seek start resets it. Read only |
| Goron race flag, trade-item square | Cleared when the race loads. No use |
| Bank and rupees | The pending rupee counter is only zeroed. No gain |
| Epona, scarecrow song, spider house masks | No use found. The Ocarina square puts colours 23 and 112 into a puzzle that only has colours 0 to 3 (z_bg_kin2_fence.c:187-190) |

**Other contents.** Only hot spring water starts a timer, so only it writes memory. But any content kept in the first five top-row squares survives the Song of Time (tested with a fairy, blue potion, milk, a Big Poe, gold dust, Chateau, hot water and an empty bottle).

**Other timers.** The minigame and postman timers are only ever started with fixed, valid numbers.

## Code trace

K = `ovl_kaleido_scope/z_kaleido_item.c`, P = `src/code/z_parameter.c`.

1. **Parking.** `pauseCtx.cursorPoint` keeps its place while the menu is closed. `KaleidoSetup_Init` clears it on every area load.
2. **The stale item.** `Inventory_UpdateBottleItem` (P:3222) writes the new content to the button's square and button, then sets `pauseCtx.cursorItem[PAUSE_ITEM] = item` (P:3228), wherever the cursor is.
3. **The blocked move.** K:372 loads that remembered item. A blocked up or down move returns `PAUSE_CURSOR_RESULT_SPECIAL_POS` (K:533-575). That is the one case where the item is not re-read from the inventory. The square number is always fresh.
4. **The equip.** A new C press on that frame (K:600-660) equips the stale item with the fresh square. `KaleidoScope_UpdateItemEquip` stores them separately and never touches the inventory.
5. **The fill.** With the button on square 0 to 5, P:3231-3233 runs `Interface_StartBottleTimer(60, slot - SLOT_BOTTLE_1)`. There is no range check, so the timer number is -18 to -13.
6. **The write.** P:886-893 writes five arrays at that number, landing before their start.
7. **No cooling.** `Interface_UpdateBottleTimers` (P:6125-6190) only walks numbers 0 to 5. The other way to fill a bottle, `Item_Give` (P:2919-2920), always passes 0 to 5 and is safe.

**Why Recipe 1's copy never cools.** The timer that runs belongs to the *original* bottle's square. When it ends, the game changes that square and only the buttons tied to it.

**Why the trade-item square freezes every bottle.** Timer -13 puts the time limit over the lottery numbers, and its low half over the six "is this bottle counting?" bytes: `00 00 00 00 17 70`. None of those is 1 ("counting").

### Exact bytes written

Offsets are from the start of the save context (`0x801EF670` in memory). Each refill also writes the square, the button, and the start time of the timer itself. "Song" is the saved scarecrow song. Start times depend on the console's clock.

| Square | Timer | Bytes |
|---|---|---|
| 0 Ocarina | -18 | song 0xF90-0xF97 and 0xFC0-0xFC7; lottery 0xFF0-0xFF4 = 0; mask order 0xFF5-0xFF7 = `00 17 70`; Epona's angle 0x1008 = 01 |
| 1 Bow | -17 | song 0xF98-0xF9F and 0xFC8-0xFCF; mask order 0xFF8-0xFFA = 0; **Bombers' code 0xFFB-0xFFF = `00 00 00 17 70`**; Epona's angle 0x1009 = 01 |
| 2 Fire Arrow | -16 | song 0xFA0-0xFA7 and 0xFD0-0xFD7; Epona's scene and position 0x1000-0x1007 = `0000 0000 0000 1770`; checksum 0x100A = 01 (rewritten on save) |
| 3 Ice Arrow | -15 | song 0xFA8-0xFAF and 0xFD8-0xFDF; Epona's angle and checksum = 0; `eventInf[0..3]` 0x100C-0x100F = `00 00 17 70`. Bit 34 there locks the C buttons (P:1813), and the next area load clears it (P:7361) |
| 4 Light Arrow | -14 | song 0xFB0-0xFB7 and 0xFE0-0xFE5; Bombers caught 0xFE6 = 23, first caught 0xFE7 = 112; `eventInf[0]` = 1 and `[4..7]` = 0; jinx timer 0x1016 = 6000 |
| 5 Trade item | -13 | song 0xFB8-0xFBF; Bombers caught order 0xFE8-0xFEB = 0; lottery 0xFEC-0xFEF = `00 00 17 70`; `eventInf[1]` = 1; pending rupees = 0; bottle timer states 0x101A-0x101F = `00 00 00 00 17 70` |

This confirms the first calculation handed to me. It had left out Epona's angle for squares 0 and 1, and the zeroed start time.

**The racetrack crash.** The race state in `eventInf[0]` becomes 1, which the game never uses. The track owner's start-up (z_en_aob_01.c:1112-1141) handles only 0, 2 and 3, so she gets no action, and her first update (1155) jumps to address 0.

**The rolls are permanent.** Lottery, Bombers' code and mask order are rolled only when a file is created (z_sram_NES.c:705, called from 945 and 1165).

## The native run

The real game files were compiled as a big-endian 32-bit MIPS program, so the save layout and byte order match the console's. It ran in an emulated processor.

```
cd /home/user/julianjocquecom/glitch-hunt/leads/harness-hotwater
./build.sh
./run.sh scan
```

Extracts, shortened (all 289 lines are in `harness-hotwater/results/output.txt`):

```
  START, then stick up + C-left on the live frame C-left=12 slot=5   | items[0..5]=00 FF FF FF FF FF bottles=12 ...
  1 working combinations out of 888
  control, normal bottle: turned to item 1F after 61 s of play
  slot 2: still hot after 60 minutes; after 10 pauses hot; after a scene change + 70 s hot; after Song of Time + 70 s hot
  slot 19: C-down=20 slot=19, other save bytes changed: 0; original bottle cooled after 60 s; C-down after 10 min: 20;
           after pouring items[19]: FF -> 12
  with the slot-5 scoop: 6 of 6 normal bottles still hot after 10 min, a scene change and an owl save + reload
  size 100 frozen hookshot post (Obj_Hsblock)   hot: melts up to 90 units from the centre; cold: never melts
  dog race state 1: action function NOT SET (address 0)   <- the state a slot-4 scoop leaves
```

(12 = empty bottle, 1F = spring water, 20 = hot spring water, FF = nothing. Square numbers count from 0; the bottle row is 18 to 23.)

**Real code:** the pause menu's item page and page turning, the bottle writes and timers, the Song of Time reset, saving and loading, the poured water, the ice block, the collision code, and the racetrack owner's start-up.

**Stand-ins:** controller input, the clock, the save chip (plain memory), Link's animations, text, sound, graphics, a flat floor in place of levels, and empty dog paths. The bottle changes call the same function Link's animation calls.

**Read only, not run:** Goht's check, all other actors in the tables, the lottery shop, the Bombers' game.

**Reach.** The solid part of a normal ice block is 48 units from its centre and the water reaches 90, so standing against it is enough. (Link is about 44 units tall.)

## Open questions

1. **Can a person hit it?** The frame count comes from a test bed that draws the menu instantly. The real menu adds loading time. What does the "first live frame" look like on a console?
2. **Which Snowhead rooms can be cleared this way?** Which ice sits where, and which switch it holds, is room data. That needs the ROM.
3. **Is there a way past Goht's ice without a Fire Arrow?** This decides whether the trick matters.
4. **Do the wiki's tables already cover the Ocarina, Fire Arrow, Ice Arrow and Light Arrow squares?** I only saw search summaries.
5. **Other versions.** The Japanese save layout differs, so the writes land elsewhere.

## Sources

The network here does not allow the two wiki hosts, so I know those pages only through the search tool's summaries. Please open them before claiming anything is new.

- [Bottle Corruption](https://zeldaspeedruns.fandom.com/wiki/Bottle_Corruption) and [Bottle Adventure](https://www.zeldaspeedruns.com/mm/misc/bottle-adventure): never-cooling water and effects per square, as summarised by the search tool. The effects it lists for the Bow, Deku Nuts, Magic Beans and trade squares match what my run shows.
- [Equip Swap](https://zeldaspeedruns.com/mm/tech/equip-swap) and [Bottle Duplication](https://zeldaspeedruns.fandom.com/wiki/Bottle_Duplication_(MM)).
- [Stale cursor news, October 2026](https://www.zeldadungeon.net/speedrunners-and-glitch-miners-discover-long-sought-trick-in-majoras-mask/).
- [MM Randomizer logic](https://github.com/ZoeyZolotova/mm-rando/blob/dev/MMR.Randomizer/Resources/REQ_GLITCH.txt) (read from a local copy): has an "Unlimited Hot Spring Water" entry that asks for Equip Swap or duplicated bottles. [OoTMM](https://github.com/OoTMM/OoTMM) (local copy): a trick that melts all of Snowhead Temple's ice with hot water. OoTMM can also switch cooling off itself, so it does not prove the glitch.
- [TASVideos low% submission](https://tasvideos.org/5678S): the unconfirmed Goht remark, second-hand.
- In this project: `../catalog/known-a.md` line 940 (Snowhead without fire, another method), `../catalog/known-b.md` lines 53, 122 and 129, and the sister lead `stale-cursor.md`.
