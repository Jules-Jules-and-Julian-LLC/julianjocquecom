# moon2: B2 (Song of Double Time), B3 (unchecked writers), stored songs / overlapping ocarina modes, same-update window

(Made with generative artificial intelligence.)
Result: NO pair works by buttons. No play_ script or results file was made. Scripts: moon2/*.py.
OBSERVED = real game. COMPUTED = entrance table / map data. ARGUED = source only.

## New payoff that the first tables hid
- Termina Field own entrance 5400 + Song of Time (FFF7) = Termina Field row 8. The dying last boss sets exactly this pair (z_boss_07.c:1924, ARGUED), so it is the real ending.
  My inv.py skipped rows that stay in the same scene; own8.py lists them. warps.md had already seen the landing by memory write.
- OBSERVED (sodt.py, buttons, day 2 12:00 -> 18:00): Song of Double Time in Termina Field writes 5400 by itself at update 204, while nothing else is fading.
  So half B exists there. Link is locked from 142 to 204 and free (Idle, but input is ignored) for the 22 updates of the fade.
- OBSERVED WITH A MEMORY WRITE (sodt.py force): FFF7 written at 204 -> field comes up as day 1 07:59 instead of day 2 18:00. NOT a trick. The end of the game was not awaited.
- Single missing thing: Link in the ocarina action with Song of Time's "apply" mode during the last ~20 updates of the Double Time scene.
  ARGUED impossible in Termina Field: that needs the ocarina action without its own camera scene, and only ocarina spots that carry a cutscene id allow that.
  All 6 gossip stones in the field have none (COMPUTED, tfx.py). Stones with one: 4 in the grotto map. Others: lab, Deku king monkeys, Zora band. Their own entrance + 8 pays nothing (own8.py).

## Soaring to Woodfall (8640) + Song of Time -> Zora trial
- OBSERVED (soar.py, buttons): Link is locked at 139, the first destination write is at 268 (129 updates later), landing 291.
- At 139 the soaring actor also sets Link's "ignore all input" flag (0x20). It was still set at the landing. Nothing in the soaring actor clears it.
- So even a scene that frees Link early (my earlier lead) leaves him without buttons: he cannot take the ocarina out again. Dead unless a third actor clears that flag. ARGUED
- Reverse order (Song of Time first) needs the write inside a fade of 20-50 updates; it takes 129. Dead.

## Second save write in flight (coordinator item 1)
- The restore only counts in the exact update in which the fade ends; earlier it is overwritten by the fade's own destination.
- Song of Time's own write cannot do it: its apply mode waits until the write is finished.
- The only other writer is the owl statue. It does not clear the ocarina mode, but it needs a choice text on screen, and opening a text clears the mode.
  Text continued (not opened) keeps the mode, but during a stored Song of Time the text state reads "fading", so the talk code I read does not continue it.
  Not every actor that continues a text was read. ARGUED dead, not proven.

## Song of Double Time elsewhere
- Oceanside Spider House 4A00 + 8 -> Deku trial: the "day change" flag is only set or cleared where the day-change actor stands, so it stays set when coming from Great Bay Coast. ARGUED.
  Same missing thing as Termina Field. No ocarina spot in there.

## B3: other unchecked writers
- Wallmaster: placed only in Beneath the Well, rows give nothing. Room timer: only rooms with no payoff or no timer. Rotary room crush: inverted Stone Tower Temple, own rows only.
- Telescope exit 4C20: needs layer 4 exactly; Termina Field offers 2 and 3. Misses by one.
- Scarecrow dance: Observatory and Trading Post only; needs a number nobody sets there.
- Crush / floor void: writes unchecked itself, but its caller skips it in any fade or cutscene. Dead.
- Scripted cutscenes with a layered destination (cs.txt): none has an unchecked writer in its fade.

## Same-update window
Zero. Scripts run after all actors, and the next update already has the fade running. Ordinary actors either check, or are frozen by the ocarina.

## Not covered
- Actors that clear the "ignore input" flag in a scene with soaring were listed, not each worked through.
- 5400 + FFF7 was not followed to the end screen in this round.

## Day change (En_Test4) as the unchecked writer: DEAD (coordinator, source only)
- 6:00 and midnight handlers run only when transitionMode is off and Play_InCsMode is false (z_en_test4.c:443). That is true for neither the ocarina action (state 20000000) nor a pending transition (Player_InBlockingCsMode).
- The clock crossing does stay latched while the ocarina is out (prevTime is not updated), but En_Test4 is in the first actor category, so it runs before Link in the update that applies the song.
- Reverse order: the song's apply step checks for a running transition (func_8082DA90).
