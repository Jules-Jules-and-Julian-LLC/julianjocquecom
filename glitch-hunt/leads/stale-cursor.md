# Stale Cursor Bottle Duplication: how it works, and its sisters

**Status, 25 Dec 2026:** variants 2, 3, 5, 6, 8 and 9 **work in the real game** (US version in an emulator, glitch done with buttons only). See the next section. The other variants have not been
tried there. Nothing was tried on a console.

Written 24 December 2026 from the decompilation at /home/user/zeldaret/mm (US). Everything below "The short version" is from that time, from reading and from runs without the game.
Where it differs from the next section, the next section counts.
The data version, with full test steps for every variant, is `stale-cursor.json`. The programs that ran the real functions are in `harness-stale-cursor/`.

## In the real game

Tried on 25 Dec 2026 with `machine/real/play_stale-cursor.py`. Variant 2 with `play_stale-cursor-1.py`, variant 8 with `play_stale-cursor-7.py`. Results: `machine/real/results/stale-cursor-1.json`, `-2`, `-4`, `-5`, `-7` and `-8`. One update is 1/20 of a second.

| Variant | With the trick | Control |
|---|---|---|
| 2, one letter, two rewards | **Chateau bottle from Madame Aroma and the Postman's Hat, same letter, same night** | hat only |
| 3, Kotake's gap | **One mushroom sold three times (60 rupees). Moon's Tear, Magic Beans and Deku Nuts became three empty bottles** | bottle emptied, nothing else changes |
| 5, toilet hand and deed | **Piece of Heart from the hand, and the same Land deed then bought the Swamp deed from the scrub** | deed gone, scrub cannot be paid |
| 6, keep a catch | **A mushroom in the Light Arrow slot was there on the new first day. Kotake took it** | mushroom in a bottle slot is lost |
| 8, toilet hand and Kafei's letter | **Piece of Heart from the hand, and the same letter then went into the post box in East Clock Town** | letter gone, nothing to post |
| 9, free revive | **Three revives from two fairies**, and an empty bottle in the Light Arrow slot | two revives from two fairies |

Corrections:

- **Kotake's gap is on update 6** after the A press that closes her last text box, not 4. With R held START also works on update 7. Every other update does nothing.
- **A plain C press there only works with items that are allowed indoors.** The Bunny Hood worked: Link puts it on and its slot becomes a bottle. Bombs are greyed out and did nothing.
  START and the menu worked for all three items tried, so use that.
- **The one good update for the edge push is not the same everywhere.** Counted from START it was update 9 in the Stock Pot Inn and update 11 in a grotto and in the well. In each place only
  one update worked. By eye: the first moment the menu has finished opening.
- **Variant 2** was played end to end with buttons, the walk through town included. Only one update puts the letter back on C: the seventh after R, with
  the menu fully open before R is pressed. Give the letter late in the evening (we did at 21:47): the bar opens at 22:00, the Postman gets there about an hour after he
  takes the letter, and he hands over the hat outside afterwards.
- **Variant 8:** played with buttons from the inn to the post box. As with variant 2, only the seventh update after R works. What Kafei does next was not played.
- **Variant 5:** the Land deed stays on C even after the scrub has taken it.
- **Variant 6:** take the Mask of Scents off before playing the ocarina.

Set by memory: items, time of day, the place where each test starts, and three jumps that replace walking (inn to swamp, Clock Tower to Kotake, into the well). Only the Land deed and only slots 4
and 5 were tried. The Ocarina slot itself (variant 1) was not repeated.

## The short version

- **Cause.** The pause menu remembers the *item* under the cursor and the *slot* under the cursor separately. Every bottle write also overwrites the remembered item, without looking at where the cursor is. If the next thing the cursor does is bump against the top or bottom edge, the menu refreshes the slot but not the item. A C press on that exact frame then equips "bottle, slot 0" even though slot 0 is empty.
- **Second half.** The next time that C button's bottle is filled or emptied, the game writes the bottle into the slot stored on the button. That puts a bottle in the Ocarina slot.
- **Why the game believes you own the Ocarina.** Several checks only ask "is slot 0 empty?", not "is it the Ocarina?".
- **Correction, 24 Dec 2026:** putting an item back on C after someone took it is already known to runners as *item recovery*, a use of [Equip Swap](https://zeldaspeedruns.com/mm/tech/equip-swap). Only its use for both rewards of the Letter to Mama was not found written down. The best undocumented variant is the Kotake gap (variant 3).
- **The letter trick (works in the real game, see above).** The same stale memory survives an NPC taking an item from you. The Letter to Mama can be put back on C after the Postman takes it, and Madame Aroma only looks at the item you show. Run on its own, her real script hands over the Chateau bottle for that phantom letter. That gives the Postman's Hat *and* the Chateau bottle in one cycle.
- **Kotake (c143 finding 0) is confirmed as a second, independent way in.** Running the real code gives exactly one free frame, the same one as at the Curiosity Shop. START also works on it, which opens the whole pause menu inside the gap.

## What was run and what was only read

| Claim | Evidence |
|---|---|
| Pause-menu mechanism, timing, which slots, which items, Song of Time, fairies, hot water | **Ran.** Real `z_kaleido_item.c`, `z_kaleido_mask.c`, `z_parameter.c`, `z_player_lib.c`, `z_sram_NES.c` functions; 56 checks pass (`results/pause-menu.txt`) |
| The one-frame gap at Kotake and the Curiosity Shop, C press and START | **Ran.** Real `z_player.c`, `z_en_trt.c`, `z_en_fsn.c`, `z_eventmgr.c`, `KaleidoSetup_Update`; made-up flat room, made-up camera cutscene, small text-box model (`results/shop-window.txt`) |
| The Postman ignores a phantom letter; Madame Aroma accepts it and gives the Chateau bottle | **Ran.** Their real message scripts, real script engine (`z_msgevent.c`), real Link; stand-in camera callback and text box (`results/letter.txt`) |
| What the others do with the result (Happy Mask Salesman, Clock Tower, toilet hand, scrubs, post box, moon children), and the Postman's and Madame Aroma's timetables | **Read only** |
| Whether a player can do it, and exact on-screen cues | **Inference.** The harness prerenders the menu instantly, so count from "first frame the cursor can move", not from START |

## 1. The mechanism, in order

Files: K = `src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_item.c`, P = `src/code/z_parameter.c`, L = `src/code/z_player_lib.c`.

**Set-up.** Entering a scene runs `KaleidoSetup_Init`, which clears the menu's memory (`cursorItem` = 999). So steps 1 to 4 must happen in one scene, with no loading zone between them.

1. *Park.* Pause, move the cursor onto the empty slot 0, close. Now `cursorPoint[0]` = 0. The menu's memory stays as it is while the menu is closed (checked for 1200 frames).
2. *Bottle write.* Drink, dump, catch or hand over. `Player_UpdateBottleHeld` (L:1504) calls `Inventory_UpdateBottleItem` (P:3222), which
   - writes `inventory.items[slot of held button]` and that button's item (correct), and
   - writes `pauseCtx.cursorItem[PAUSE_ITEM] = item` (P:3228) **whatever the cursor is on**. This is the stale value.
3. *Re-pause.* On the first frame the cursor code runs, `KaleidoScope_UpdateItemCursor` does this:
   - K:372 loads `cursorItem` from memory (stale: bottle).
   - K:536-568 stick up on the top row, or down on the bottom row, cannot move, so the result is `PAUSE_CURSOR_RESULT_SPECIAL_POS`.
   - K:570 `cursorSlot = cursorPoint`: always fresh (0).
   - K:573-577 re-reads `items[cursorPoint]` in every case **except** SPECIAL_POS. The stale item survives.
   - K:579-580 the "is this empty?" test uses the stale item, so the empty slot counts as holding a bottle.
4. *C on that same frame.* K:598 onward, then K:650-652: `equipTargetItem` = bottle (stale), `equipTargetSlot` = 0 (fresh). `KaleidoScope_UpdateItemEquip` (K:705-1001) stores them separately, so the button now reads "bottle, slot 0". Slot 0 is still empty.
5. *Second bottle write*, with that button. P:3222 writes `items[cButtonSlots[button]]` = `items[0]`. A bottle, or whatever was caught, is now in the Ocarina slot. The first bottle is still in its own slot.

**Measured limits** (harness sections 1, 3, 11, 12)

- The stick push and the C press must both land on the **first frame the cursor can move**. One frame later the item is re-read and nothing happens. Pushing the stick early and holding it never works. The smallest stick value that works is 31.
- Straight up or straight down only. Diagonals re-read the item (exception: arriving on a page arrow, see 3c).
- One bottle write gives one attempt. After an equip the memory is refreshed.
- It works on any C button, including the bottle's own.

**The pointer in the task about `heldItemButton`.** The early write at z_player.c:3886 is real, but it is *not* the cause of this trick. It belongs to the older duplications (catch method, Curiosity Shop). Here the held button is correct each time; the slot stored on it is wrong.

**Against `audit/raw/c049.json` finding 0:** my trace agrees with it on every point (SPECIAL_POS skips the re-read, the slot is always fresh, the bottle write forces the cursor item). It adds the timing, the edge-row limit, the scene-load wipe and the arrow route. I found nothing to contradict it.

## 2. Why the Ocarina counts as owned (read only)

| Only asks "is slot 0 empty?" (a bottle passes) | Asks for the exact item (a bottle fails) |
|---|---|
| Happy Mask Salesman, `EnOsn_Idle` about z_en_osn.c:721: starts the Song of Healing scene | z_play.c:2140 first-cycle Termina Field scene |
| Clock Tower, `ObjTokeidai_IsPostFirstCycleFinalHours` about z_obj_tokeidai.c:625 | z_elf_message.c:21 and Elf_Msg6:179 (Tatl hints) |
| Day 3 midnight handling, En_Test4 about :501; first-cycle clock speed, z_scene.c about :400 | |
| Skull Kid scenes, Dm_Stk 1102-1482; Dm_Char02:85; En_Scopenuts:729 | |

Receiving the real Ocarina later simply overwrites the bottle (ran).

## 3. What can land where

### 3a. Stale cursor (this trick)

What can be stale: anything a bottle write can leave behind. That is an empty bottle, half milk, fairy, fish, bug, spring water, hot spring water, Zora egg, Deku Princess, seahorse, mushroom, Poe, Big Poe (all 13 ran). **Not** gold dust, Chateau, potions or full milk, because no bottle write produces those.

| Slot | Reachable when empty? | What a bottle there means |
|---|---|---|
| 0 Ocarina | yes, up | Counts as the Ocarina (section 2). Contents survive the Song of Time |
| 1 Bow | yes, up | Arrow drops start appearing (z_en_item00.c:888, 891). The Bow chest still works; it checks the quiver upgrade |
| 2, 3, 4 Fire, Ice, Light Arrows | yes, up | No useful check found. Contents survive the Song of Time |
| 5 Moon's Tear and deeds | yes, up | No fake deed (exact ids are checked). Wiped at the Song of Time, and overwritten by the next deed |
| 6 to 17 | **no** | Moving there re-reads the slot |
| 18 to 23 bottles | yes, down | A normal extra bottle |
| 24 to 47 masks | no bottles | The mask page has its own memory, which bottle writes do not touch. Phantom *masks* are possible (3b) |

### 3b. The same memory after an item is taken away

`Inventory_DeleteItem` clears the slot and the C buttons but **not** the menu's memory. So if the cursor was resting on an item when an NPC took it, that item can go back on C. Ran for Moon's Tear, all four deeds (slot 5, up + C), Letter to Kafei, Letter to Mama, Room Key, Pendant (arrow route), and the 12 masks in the top and bottom rows. The phantom is only on the C button, not in the inventory. NPCs that look at the *shown* item accept it; NPCs that look in the inventory do not.

**Moon children** are a special case. They do not delete a mask, they mark it as given, and the menu's "already given" check sits in the same branch the edge push skips (z_kaleido_mask.c:505-518). Ran: a normal equip of a given mask is refused 10 times out of 10, the edge push works 10 out of 10. A mask counts once per child, so it only helps with a *different* child, and one hover gives one extra gift. The Fierce Deity child still needs 20 different masks.

Phantom trade items last one cycle: the Song of Time wipes every trade item off the C buttons (z_sram_NES.c:618-622; ran, 0 of 9 survive).

### 3c. The arrow route, for items not on an edge row

Hover the item, leave the page with Z or R, then come back so the cursor sits on the page arrow. On the first frame, push inward **and** up with C. The item lands with slot 0 (left arrow) or slot 5 (right arrow), as long as that slot holds something. In one pause this is the documented **Equip Swap**, so both glitches come from the same skipped re-read.

## 4. Kotake, and every other place that empties a bottle

**Answer: yes, a second and independent way in.** Here the *held button* or its slot changes between "NPC accepts the item" and "NPC empties the held button". It does not need the cursor bug at all.

Measured frame by frame, identical in both shops (frame 0 = the A press that ends the talk):

| Frame | Kotake, repeat mushroom (z_en_trt.c:362-388) and Curiosity Shop (z_en_fsn.c:990-1056) |
|---|---|
| 0 | NPC closes the box (4-frame timer) and stops the camera scene |
| +1 to +3 | Box closing. Link passes through the scene-end state. START is blocked, and C presses do nothing |
| **+4** | **Box gone, Link free. A C press changes the held button; START opens the menu.** Without input Link takes the rupees and the held button's slot is emptied on this frame |

- Pressing another C item on +4, or START on +4 and putting another item on the button that showed the mushroom: **that item's slot becomes an empty bottle, and the sold bottle stays full.** Kotake pays 20 rupees each time and it can be repeated.
- Holding R (human Link with a shield) gives a second frame, +5. It does **not** stretch any further. I had expected it to from reading, and the run disproved it.
- B never works, because B is ignored for 10 frames after a talk. (If it did, human Link's B button points at slot 0. That half ran.)
- The START version should also avoid greyed-out items, since the write ignores whether a button is usable (inference).
- Needs a *second* mushroom sale in the same cycle; the first sale (text 0x883) has no gap. The flag is `weekEventReg[53] & 0x08`, and it resets each cycle.
- Both shops have the same scene restriction class (`RESTRICTIONS_INDOORS`), and the Curiosity Shop method is known to work in the real game.

| Caller of `Player_UpdateBottleHeld` | Gap? |
|---|---|
| z_en_fsn.c:1048 Curiosity Shop | **Yes**, ran. Documented |
| z_en_trt.c:383 Kotake, repeat mushroom | **Yes**, ran. Not in our catalogue |
| z_en_trt.c:354 Kotake, first mushroom | No. The box is still open |
| z_en_tru.c:976 healing Koume | No. The text is paused, not closed, and a scene holds Link |
| z_en_kgy.c:785 gold dust to the smithy | No. Mid-conversation |
| z_en_talk_gibud.c:834 Gibdo trades | No |
| z_en_stone_heishi.c:358 invisible soldier | No |
| z_player.c:17786 drink, 17903 fairy, 17976 dump | No. Link is locked |
| z_player.c:17875 catch | START is allowed during the swing. This is the documented catch method |

"No" rows are from reading only.

**Which items can be hit this way?** Any item a C button can hold, masks included. It only ever writes an *empty* bottle, and it destroys what was there. The stale cursor is the opposite: edge rows only, but it works on empty slots, costs nothing, and carries contents.

## 5. Other writers checked

| Writer | Result |
|---|---|
| `Inventory_ConsumeFairy` | Uses the slot on the C button, so a mis-bound fairy button pays the wrong slot (ran; variant 9) |
| Hot-water cool-down | Leaves the menu's memory alone, giving water that never cools (ran). The top-row version belongs to `never-cooling-water.*`, not repeated here |
| `Item_Give` refills | Only slots 18 to 23 (ran) |
| Form changes | C buttons always use form index 0, so nothing is remapped. Only B differs per form |
| Minigame B items | Pausing is blocked while `bButtonAmmoPlusOne >= 2` (z_kaleido_setup.c:114), so there is no overlap |
| Get-item scenes | Pausing and item buttons are blocked |
| Pictograph, magic beans, powder keg | Not examined in depth |

## 6. Variants, ranked

"New" = not in `../catalog/` and I know of no write-up. No web search was done, so treat it as "check first".

| # | Variant | Value | Confidence | Documented | Ran |
|---|---|---|---|---|---|
| 1 | Bottle in the Ocarina slot (the October trick) | 10 | 5 | yes | whole memory effect |
| 2 | **One Letter to Mama, both rewards in one cycle** | 6 | 4 | method known as item recovery | in three pieces, not end to end |
| 3 | **Kotake gap: turn any C item into a bottle, 20 rupees a time** | 7 | 4 | new (sister of the Curiosity Shop method) | yes |
| 4 | Extra bottles in slots 19 to 23, no item sacrificed | 7 | 5 | unsure | yes |
| 5 | Toilet hand takes a deed you keep using | 7 | 3 | new | menu half |
| 6 | Bottle contents in slots 0 to 4 survive the Song of Time | 6 | 5 | new | yes |
| 7 | One catch, two deliveries (egg, seahorse, mushroom) | 6 | 5 | partly (Zora Egg duplication) | memory effect |
| 8 | Toilet hand takes the Letter to Kafei and you still post it | 5 | 3 | new | menu half |
| 9 | A fairy revive that uses up no fairy | 5 | 4 | new | yes |
| 10 | One mask given to two different moon children | 4 | 3 | new | menu half |
| 11 | Hot water that never cools, bottom-row version | 4 | 5 | unsure | yes |
| 12 | Bottles in slots 1 to 4 | 3 | 5 | unsure | yes |

### Variant 2 in detail, because it matters most

Normally the Letter to Mama buys *either* the Postman's Hat *or* the Chateau bottle, so getting both takes two runs through that part of the Kafei quest.

1. Day 3, after 18:00, in the Post Office, holding the real letter. Go to the Postman **first**: he checks the inventory (z_en_pm.c:151).
2. Before talking, pause, put the cursor on the letter, press Z (leaves to the mask page), close the menu there.
3. Give him the letter on C. The slot and the button are cleared.
4. **Without leaving the Post Office**, pause (mask page), then press R to return to the item page. The cursor arrives on the left arrow. On the first frame it can move: stick up-right + C. The letter is back on C, tied to slot 0. You must own the Ocarina, or have something in slot 0.
5. Go to the Milk Bar and wear Kafei's Mask. Madame Aroma is there from 18:00 to 06:00 (her schedule), and shows no interest in who else delivered: her only "already done" test is `weekEventReg[57] & 0x04`, which only Link's delivery sets (z_en_al.c:190). She tests the shown item (z_en_al.c:194), then gives `GI_CHATEAU_BOTTLE`.
6. Get the Postman's Hat from the Postman outside, as usual. Avoid talking to her while his own delivery scene is starting.

Confirm: after step 4, `buttonItems[0][n]` = 0x2E, `cButtonSlots[0][n]` = 0x00, `items[11]` = 0xFF. After step 5, a Chateau bottle (0x25) appears in the first free slot of `items[18..23]`, and `weekEventReg[57]` has 0x04 and 0x08 set.
What ran: step 4, the Postman's script (takes the real letter, does not even ask when the letter is only on C) and Madame Aroma's script (gives the bottle for the phantom letter; gives nothing for another item).
Main risks: the pieces were not run together, the timetables are only read, and step 4 is a one-frame input.

## 7. Memory to watch (US 1.0)

`gSaveContext` is at 0x801EF670 in the decompilation's symbol list. The offsets are from its headers.

| Field | Address |
|---|---|
| `save.saveInfo.inventory.items[n]` | 0x801EF6E0 + n (slot 0 = 0x801EF6E0, slot 18 = 0x801EF6F2) |
| `save.saveInfo.equips.buttonItems[0][b]` | 0x801EF6BC + b (B, C-left, C-down, C-right) |
| `save.saveInfo.equips.cButtonSlots[0][b]` | 0x801EF6CC + b |
| `pauseCtx.cursorItem[0]`, `cursorSlot[0]`, `cursorPoint[0]` | play + 0x16D30 + 0x25E, + 0x268, + 0x238 |

Quickest single test of the whole theory: after step 2 of section 1, with the cursor parked on empty slot 0, `cursorItem[0]` should read 0x0012 while `items[0]` reads 0xFF.

## 8. Ideas that failed

- "Hold R to keep the shop gap open": only one extra frame (ran).
- "Press B in the shop gap to hit the Ocarina slot": B is ignored (ran).
- "Press START right after a stale equip to keep the stale item for another go": the memory is already refreshed (ran).
- "Carry phantom deeds or letters into the next cycle": wiped (ran).
- Fake Moon's Tear or deeds from bottles: those checks want the exact id (read).

## 9. Not done

- Variants 1, 4, 7, 8, 10, 11 and 12 were not tried in the real game. Apart from Kotake, the Curiosity Shop, the Postman and Madame Aroma, no NPC code was executed.
- The harness checks US code only. Other versions were not compared.
- A Takkuri idea was not pursued: he steals the first bottle and it is returned at the Song of Time, so a C button still bound to slot 18 might yield one more.
