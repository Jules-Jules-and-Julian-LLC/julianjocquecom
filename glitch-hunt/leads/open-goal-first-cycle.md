# Open goal: human Link, or leaving Clock Town with something useful, in the first cycle (US)

**Status, 25 Dec 2026: half solved, in the real game** (US version in an emulator, buttons only). **Deku Link can leave Clock Town in the first cycle** by standing beside a gate guard at dawn
(lead 6). Leaving town as Deku was already known by an easier way, see below. **Human Link in the first cycle is still not solved.**

## In the real game

Tried on 25 Dec 2026 with `machine/real/play_open-goal-first-cycle.py`. Result: `machine/real/results/open-goal-first-cycle.json`. One update is 1/20 of a second.

**How to do it.** As Deku Link, on the first or second night, walk up to a gate guard along one side wall until he stops you. Keep the stick pushed towards the gate and wait for 06:00.
After the "Dawn of ..." card keep pushing. Link walks past into Termina Field.

| Gate | Beside the guard at dawn | In front of him at dawn (control) | Beside him, no new day (control) |
|---|---|---|---|
| South | **out**, both sides | stuck | stuck |
| East | **out**, both sides | stuck | stuck |
| North | **out**, both sides | stuck | stuck |
| West | stuck, both sides | stuck | stuck |

Why: the area loads again with the guard back in the middle, and Link where he stood, 76 to 85 units to the side. The guard's body only reaches 62. He then slides over, but starts at speed
zero: when Link is level with him, 6 updates after his first step, the guard has moved 10 of the 50 units.

- **Known already?** Leaving as Deku is. ZeldaSpeedRuns' Clock Town page says it is easy to walk backwards past the east guard, almost parallel to the wall (seen in a search result only, the
  page itself could not be opened). We could do that at the east gate and not at the other three, in 10 tries each. The dawn version was not found written down.
- **Lead 1, first half confirmed:** with the "bomb bag saved" mark written by hand after the robbery, the old lady gives Deku Link the Blast Mask (day 1 night, 01:12). Without it he gets nothing.
  What is missing is still a hit on Sakon that Deku Link can deal.
- **Lead 2, nothing found:** at the postbox in South Clock Town, with a mask on C-Left, six ways of leaving the prompt and 39 moments each never made Link use the mask.
- **Leads 7 and 9:** the guards slide 50 units at most and all four really listen to switch 0x3F, as read. Running past them from a distance failed in about 130 random tries at the south and east gates.

Set by memory: the first-cycle Deku Link (no items, no songs), the clock at 05:40, Link at the gate. It was not a file played from the start. Leads 3, 4, 5, 8, 10, 11 and 12 were not tried.

Everything below is the older text: source reading only (US, `/home/user/zeldaret/mm`), a small model of the entrance table, and a small model of one guard. Where it differs, this section counts.
Addresses are US N64, worked out from the save structure and `gSaveContext = 0x801EF670`.

## How the goal breaks down

1. **Get any ordinary mask as Deku.** Using one from a C button makes Link human; the code has no other test than the ceiling height.
2. **Make the C button work.** The pause menu lets Deku Link equip any mask, but the button is dimmed. Something must leave it lit, or make the game ignore the dimming.
3. **Or skip both** and get out: past a gate guard, or through a wrong warp.

The known first-cycle mask (Keaton, Day 3) already solves step 1 slowly. A faster step 1 is what is missing.

## Leads, best first

### 1. Blast Mask on Night 1 as Deku (gift has no form check)
*Human Link in the first cycle (US). Value 9/10, confidence 2/5, documented: unsure.*

Any ordinary mask used from a C button by a non-human Link turns him human, so the real problem is getting a mask early. The Bomb Shop lady's Blast Mask gift never looks at Link's form: once the 'bomb bag recovered' flag is set she talks by herself and gives it. Only Sakon sets that flag, and only when he is hit by damage effect 0xF: sword, sword spin, Goron punch or Zora punch. Deku spin, bubble and flower launch have effect 0 (nothing); explosives, arrows and the hookshot have effect 0xE (he dies, no mask). So the whole route waits on ONE missing piece: any sword- or punch-type hit while Deku. If found, the mask comes around 00:00-00:20 of Night 1 instead of Day 3.

**Test**

1. Check the gift first: as Deku on Night 1, set the flag by hand (0x801F0589, bit 0x08) after the robbery scene and stand near the lady in North Clock Town. She should give the Blast Mask.
2. If she does, hunt for the hit: anything that puts a sword, spin or punch hit on Sakon while Link is Deku, after his first textbox is closed.
3. Use the mask with one of the button leads below.

**Confirm:** weekEventReg[33] at 0x801F0589 gains bit 0x08; Blast Mask appears in the mask slots; after use playerForm 0x801EF690 goes 3 -> 4.

**Code:** `src/overlays/actors/ovl_En_Baba/z_en_baba.c:158-177`, `src/overlays/actors/ovl_En_Baba/z_en_baba.c:262-277`, `src/overlays/actors/ovl_En_Baba/z_en_baba.c:636-645`, `src/overlays/actors/ovl_En_Suttari/z_en_suttari.c:101-134`, `src/overlays/actors/ovl_En_Suttari/z_en_suttari.c:154-165`, `src/overlays/actors/ovl_En_Suttari/z_en_suttari.c:1260`, `src/overlays/actors/ovl_player_actor/z_player.c:4512-4560`, `src/overlays/actors/ovl_player_actor/z_player.c:7793-7826`

### 2. Item-prompt HUD mode ignores dimmed C buttons
*Human Link in the first cycle (US). Value 9/10, confidence 2/5, documented: unsure.*

The macro that reads a C button (C_BTN_ITEM) returns the item even when the button is disabled, as long as the HUD mode is 'A B C' (value 22). The game uses that mode for the 'show me an item' prompt (text 0xFF): postboxes, the Clock Town Business Scrub, the Curiosity Shop. If that HUD mode could outlive the prompt, a Deku Link with a mask on C could just press it. In the normal flow it cannot: the helper that reads the answer puts the old HUD mode back on every answer. When a textbox closes with a 4-frame timer, Link is free about 2 frames before the HUD is reset, so a prompt that ended by any OTHER way would leave a window. I did not find such an ending in the parts I read (postbox, Business Scrub, Curiosity Shop pricing).

**Test**

1. Get any mask (or give one by memory edit) and put it on C as Deku. The pause menu allows this.
2. Talk to a postbox until it asks for an item. Watch the HUD mode.
3. Try every odd ending: B, A, pausing inside the prompt, showing a wrong item, letting another prompt open right after. After each one, mash the mask button as the box closes.

**Confirm:** hudVisibility (u16) at 0x801F3592 stays 22 (0x16) after the textbox is gone. While it is 22, the mask press should start the change: playerForm 0x801EF690 3 -> 4.

**Code:** `include/z64save.h:579-582`, `src/code/z_message.c:3178-3182`, `src/code/z_message.c:5765-5828`, `src/code/z_player_lib.c:798-837`, `src/overlays/actors/ovl_player_actor/z_player.c:16058-16090`, `src/overlays/actors/ovl_En_Pst/z_en_pst.c:450-485`, `src/overlays/actors/ovl_En_Sellnuts/z_en_sellnuts.c:453-490`, `src/overlays/actors/ovl_En_Fsn/z_en_fsn.c:949-990`

### 3. Mask stays lit during a Deku flight (pause swap)
*Human Link in the first cycle (US). Value 8/10, confidence 2/5, documented: unsure.*

While Deku Link glides, the button code takes a special branch that touches the C buttons only if the B button has to change. With magic AND at least one Deku Nut owned, B already holds the nut item, so nothing is refreshed for the whole flight. Pausing in flight is allowed, and unpausing goes through the same branch. So: put an allowed item on C, fly, pause, swap a mask onto that button, unpause: the mask should stay lit. The catch: the glide action itself never reads C items, and on the frame the glide ends the normal branch dims the mask again before the next read. So this needs a way out of the glide that reads items on the same frame. I found none for a normal landing, an A cancel, or a water hop.

**Test**

1. Have magic, one or more nuts, and any mask. Put a bottle or trade item on C-left.
2. Launch from a flower, pause while gliding, put the mask on C-left, unpause.
3. Check that the mask icon is bright. Then end the glide in every possible way while mashing C-left: landing, landing on a ledge, being hit, hitting a wall, touching water, a door or talk prompt on landing.

**Confirm:** buttonStatus for C-left at 0x801F3589 reads 0x00 with a mask on the button (0x801EF6BD) during the flight; 0xFF means dimmed. Success is playerForm 0x801EF690 3 -> 4.

**Code:** `src/code/z_parameter.c:1841-1860`, `src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c:3600-3622`, `src/code/z_kaleido_setup.c:100-136`, `src/overlays/actors/ovl_player_actor/z_player.c:19108-19170`, `src/overlays/actors/ovl_player_actor/z_player.c:15210-15276`, `src/code/z_play.c:1003-1026`

### 4. Button checks stop for about 60 frames after a fairy revive
*Human Link in the first cycle (US). Value 5/10, confidence 3/5, documented: unsure.*

The button-restriction update is skipped whenever the game-over state is not idle. A fairy revive leaves that state only after about 165 frames (50 + 64 + 50 plus setup), but Link gets control back after 60 frames plus the health refill. During the gap all four button statuses stay frozen at whatever they were. For this goal it is only half a tool: as Deku the mask is already dimmed when the freeze starts, and pausing is blocked. It is still a promising way to use restricted items in general: die as human with everything lit, change form in the gap, then use another lit button.

**Test**

1. Bottle a fairy, lose all health, and count frames from Link standing up until gameOverCtx.state returns to 0.
2. As human with the Deku Mask and a bow on C: die, revive, put on the Deku Mask at once and press the bow button.

**Confirm:** buttonStatus bytes 0x801F3588-0x801F358B do not change while Link moves; compare with a run where Link changes form normally.

**Code:** `src/code/z_parameter.c:6804-6809`, `src/code/z_game_over.c:92-130`, `src/overlays/actors/ovl_player_actor/z_player.c: func_80840770`, `src/code/z_kaleido_setup.c:96-98`

### 5. Day 3 midnight leaves a cutscene number waiting (index warp source without the ocarina)
*Leave Clock Town in the first cycle with something useful (US). Value 8/10, confidence 2/5, documented: unsure.*

At 00:00 on Day 3, when Link has no ocarina, the clock actor sets the next cutscene number to 0xFFF1 and starts a fade. The loader adds (number & 0xF) + 1 = 2 to the entrance with no bounds check. If anything replaces the destination during that fade, the game loads the entry two places further on. My layout model of the table says: Lottery Shop 0 -> Pirates' Fortress Exterior, Post Office 0 -> Marine Research Lab, Honey and Darling 0 -> Beneath the Graveyard. Link himself is frozen from that frame, but item-action actors and doors are not (their freeze masks only contain state 2), so a second writer is possible in principle. Missing: a writer that picks one of those three entrances. The shop 'closing time' actor (En_Time_Tag) is in the right group but sends Link to the street, which is only another spot in town.

**Test**

1. In the first cycle be in or near the Lottery Shop, Post Office or Honey and Darling's shop at Day 3 23:59.
2. Try to make any scene change (door, closing-time message, void) land on the same moment as the midnight bell.
3. With an emulator: at the fade, write the shop's entrance into play->nextEntrance to check the predicted destination first.

**Confirm:** nextCutsceneIndex (u16) at 0x801F35BA reads 0xFFF1 during the fade while play->nextEntrance is NOT South Clock Town 0. Then see which scene loads.

**Code:** `src/overlays/actors/ovl_En_Test4/z_en_test4.c:497-528`, `src/code/z_play.c:2211-2226`, `src/code/z_actor.c:2662-2691`, `src/overlays/actors/ovl_En_Time_Tag/z_en_time_tag.c`, `src/code/z_scene_table.c`

### 6. Dawn reload next to a gate guard
*Leave Clock Town in the first cycle with something useful (US). Value 7/10, confidence 2/5, documented: unsure.*

At 06:00 on Days 2 and 3 the scene reloads and Link is put back at his stored position, while the guard starts from his home spot with a slide speed of zero that grows by only 1 unit per frame. If Link is standing at the guard's side, he may walk past before the guard has moved over. The risk: the guard already moves during the fade-in while Link cannot. (Race model not finished; no numbers claimed.)

**Test**

1. As Deku, before 06:00, stand pressed against the wall right beside a gate guard.
2. Let the 'Dawn of the Second Day' reload happen while holding the stick toward the gate.
3. Repeat on each gate and both sides. The Scarecrow's dance also reloads to 06:00 but only where he stands.

**Confirm:** Guard actor: maxMoveStep (f32) at +0x28C should be small, and world.pos.x/z near home, on the first frame Link can move.

**Code:** `src/overlays/actors/ovl_En_Test4/z_en_test4.c:451-476`, `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c:200-216`, `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c:272-286`, `src/overlays/actors/ovl_player_actor/z_player.c:12902`

### 7. Beating the guard with a sudden start
*Leave Clock Town in the first cycle with something useful (US). Value 6/10, confidence 2/5, documented: unsure.*

The guard only starts to slide when Link is within 240 units of his home spot, and his step restarts from zero each time Link leaves that circle. He slides sideways only, and not further than a limit read from his placement data (50 units plus 40 per step of rot.z). His blocking circle for Deku is 50 units wide, plus Link's 12. (Race model not finished; no numbers claimed.) The real gate widths and limits are in the ROM, so this can be settled in minutes once a ROM is available.

**Test**

1. Read the limit (+0x288) for each guard and measure each gate.
2. Compare with the numbers in this file.
3. In play: stay just outside the circle, run in along one wall, then cut to the other side.

**Confirm:** Guard +0x288 (limit), +0x28C (step). Success is simply the area change.

**Code:** `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c:104`, `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c:231-286`, `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c: func_80AE7F34`, `src/code/z_collision_check.c:3057-3105`

### 8. Guard textbox: his body is not solid while he talks
*Leave Clock Town in the first cycle with something useful (US). Value 7/10, confidence 1/5, documented: unsure.*

Talking to a guard switches his collider off until HE closes the box. If the box is closed or replaced by something else, the flag stays on and Link can walk through him for good. While the box is open Link is held still, so he also cannot simply walk. The talk range (70) and angle (about 106 degrees) let Link talk from slightly behind the guard's side. I found nothing in town that replaces the box, and the small step back Link does for some NPCs needs him closer (under 50 units if the default size applies) than the guard's body allows (62).

**Test**

1. Talk to a guard from as far round his side as the A prompt allows.
2. Try to make something else open or close text at that moment (stray fairy, title card, notebook pop-up).
3. Watch whether Link drifts toward the gate while the box is up.

**Confirm:** Guard +0x278 (s16 disableCollider) reads 1 after Link has control again.

**Code:** `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c: func_80AE854C, func_80AE85C4`, `src/overlays/actors/ovl_player_actor/z_player.c:21137-21206`

### 9. Guard removed by a switch flag ('no flag' test never matches)
*Leave Clock Town in the first cycle with something useful (US). Value 7/10, confidence 1/5, documented: unsure.*

Each guard has a switch flag that deletes him when set. The flag is cut to 6 bits, but the 'no flag' value it is compared with is 0x7F, which 6 bits can never reach. So a guard meant to have no flag really listens to flag 0x3F of the scene. Anything that sets that flag, followed by a scene reload in which it survives, would remove him. Which flags the town's actors set is ROM data.

**Test**

1. Read +0x27A on every town guard.
2. If any reads 0x3F, set that flag by hand and re-enter the area to confirm he is gone.
3. List every actor in that scene whose settings write the same flag.

**Confirm:** Guard +0x27A (switchFlag). play->actorCtx.sceneFlags.switches[1] bit 31 is flag 0x3F.

**Code:** `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.h`, `src/overlays/actors/ovl_En_Stop_heishi/z_en_stop_heishi.c:102-125`

### 10. Telescope view is Termina Field with a normal start position stored
*Leave Clock Town in the first cycle with something useful (US). Value 7/10, confidence 1/5, documented: unsure.*

Looking through the Observatory telescope really loads Termina Field. During it the stored 'void out' position is Termina Field with an ordinary walking start, so any void or respawn other than the B exit would drop a walking Deku Link outside. B replaces that entry with the Observatory. I found no other respawn trigger that can run in the view: pausing is blocked, dawn does not reload there, and Link's normal update is switched off.

**Test**

1. Use the telescope just before 06:00, 18:00 and Day 3 00:00 and press B on the exact change.
2. Do the same as the view opens and as its text appears.

**Confirm:** respawn[DOWN].entrance at 0x801F3324 region (start of gSaveContext.respawn, 0x801EF670 + 0x3CB4 + the DOWN slot) holds a Termina Field entrance when the scene reloads.

**Code:** `src/overlays/actors/ovl_En_Bji_01/z_en_bji_01.c:340-348`, `src/overlays/actors/ovl_player_actor/z_player.c:8567-8672`, `src/overlays/actors/ovl_player_actor/z_player.c:11301-11310`, `src/overlays/actors/ovl_En_Test4/z_en_test4.c:446-450`, `src/code/z_kaleido_setup.c:126`

### 11. Moon crash before the first Clock Town save
*Human Link in the first cycle (US). Value 5/10, confidence 1/5, documented: unsure.*

A moon crash reloads the whole save, form included, from the cartridge. Until the cutscene command that writes the first Clock Town save has run, the cartridge still holds the brand-new file, whose form is human. A crash or reset-to-save before that write would bring back a human file. In normal play there is no way to reach a crash that early, so this only matters together with an intro skip.

**Test**

- Only with an intro cutscene skip: check whether the 'enter Clock Town' save ran, then let the timer run out.

**Confirm:** isFirstCycle 0x801EF675 is still 0 in Clock Town.

**Code:** `src/code/z_parameter.c:5612`, `src/code/z_sram_NES.c:925`, `src/code/z_sram_NES.c:1168`, `src/code/z_sram_NES.c:1882`, `src/code/z_demo.c:356-364`

### 12. Early Ocarina on the tower roof
*Human Link in the first cycle (US). Value 6/10, confidence 2/5, documented: unsure.*

The roof actor hands over the Ocarina of Time every frame while the ocarina slot is empty, and sets Link's form to human at pickup. It does not check Skull Kid, the day, or a cutscene. So reaching the roof at all is enough. No early way up was found.

**Test**

- With any warp or wall clip that reaches the roof scene, walk within about 30 units of the ocarina.

**Confirm:** Slot 0 of the items at 0x801EF6E0 goes 0xFF -> 0x00 and playerForm 3 -> 4.

**Code:** `src/overlays/actors/ovl_Dm_Char02/z_dm_char02.c:150-157`

## Gates judged closed

| Gate | Why |
|---|---|
| Void out or death turns Link human | Only when the Deku Mask is already owned (z_player.c:6032-6037, z_game_over.c:85-88). |
| Great Fairy's Mask in North Clock Town | Every branch that gives it requires the Deku Mask in the inventory (z_en_elfgrp.c:178-203). |
| Honey and Darling on US | The shop is an indoor scene, so B is always disabled before the game starts. The US branch then lights B and dims all three C buttons (z_parameter.c:2221-2229). The leftover branch that lights all C buttons only runs in other scenes; its one other user, Romani's balloon game, needs human Link (z_en_ma4.c:636, 913, 969). |
| Pressing C on the unpause frame | The restriction update runs right after the statuses are restored, before Link can act (z_kaleido_scope_NES.c:3602-3608). Only the special branches (gliding, ledge hang) skip the check. |
| Ledge hang | With B lit, all C buttons are dimmed at once. With B already dimmed they stay as they were, but hanging and climbing never read items and the normal check runs on the frame Link stands up. |
| Dying to blank Deku's B button | That code only runs for human and Fierce Deity (`CUR_FORM == 0`, z_game_over.c:39). |
| Showing a mask to an NPC as Deku | It starts the 'hold out item' action, which clears the pending item when it ends (z_player.c:21239-21262, z_player_lib.c:1483-1487). |
| Weird B giving a mask on US | The B action numbers end at 0x29; mask item numbers are 0x32-0x49. |
| Guru-Guru and Madame Aroma | Both refuse Deku Link. |
| Town Shooting Gallery | Deku is refused on every day (z_en_syateki_man.c:519-560). |
| Owl statue as Deku | It accepts Deku Stick, sword and sword spin only. Deku's own attacks do nothing. |
| Freezing the guard by talking to Tatl or a sign | People do not freeze while Link talks (z_actor.c:2675). |
| Setting the guard's 'may leave' flag | The Deku check comes first and always blocks. |
| All-Night Mask early | Only sold on the night of Day 3, and only if Sakon was stopped or killed (z_en_fsn.c:315-321). |
| Pushing through the guard | He is immovable and Link is moved out by the full overlap every frame. His body is 260 units tall. |

## Not examined

The tower door and its step trigger, the Bombers' hideout, the Laundry Pool, flower flight heights against the gates, and the Bomb Shop, Trading Post and Milk Bar as Deku. Do not read their absence here as 'closed'.

## Models

In `leads/harness-first-cycle/`: `entrance_layout.py` (reads the entrance table from the source and prints what +2 and +5 load) and `guard_race.c` (one guard against Deku Link). See its README.

Guard model output:

```
A. running in from outside the 240 circle (guard at home, step 0)
```
