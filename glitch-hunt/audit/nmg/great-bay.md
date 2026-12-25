# Great Bay Temple (any% NMG)

20 updates = 1 s. OBSERVED = real game, N64 US, emulator. COMPUTED = from code/numbers. ARGUED = reasoning only.

## Time costs
| part | updates | s | how |
|---|---|---|---|
| entrance text cleared after load | 142 | 7.1 | OBSERVED |
| waterwheel room and back (Tatl text) | 140 | 7.0 | OBSERVED |
| one milk drink, press to control | 94-100 | 5 | OBSERVED |
| pause, first update after milk, swap, unpause | 53 | 2.7 | OBSERVED (machine speed) |
| pause, one item, unpause | 33 | 1.7 | OBSERVED (machine speed) |
| after Gyorg: four torches | 201 | 10 | OBSERVED (bot) |
| chest scene | 130 | 6.5 | OBSERVED |
| two equips, milk, hookshot trick, swim, item | 347 | 17 | OBSERVED (bot, about 40 wasted) |
| same place without all that | 126 | 6.3 | OBSERVED |
| Gyorg stun / hurt phase / small-fish scene | 200 / 30+15 / 150 | 10 / 2.3 / 7.5 | COMPUTED |
| turtle, pump jump, superswim, boss key skip, remains escape | - | - | not measured |

## Verdict on "keep the ocarina": NOT a route save
Works inside the temple (OBSERVED), cannot finish the run (OBSERVED): with slot 0 not the ocarina, Oath to Order loads the first-cycle Termina Field, no giants' scene, no moon; 3.5 min of waiting changed nothing. With the ocarina in slot 0 the same inputs reach the moon. Code: z_play.c, "First cycle" Termina Field check on INV_CONTENT(ITEM_OCARINA_OF_TIME).
The loss is forced too: Tatl's hint text, which the route uses to melt Goht, only appears while slot 0 is NOT the ocarina (z_elf_message.c). So the ocarina must be gone at Goht and back before Oath.

## C buttons, icons read from the route page (item(slot it is put over))
Snowhead, same in both: milk(oca) hook oca(ia) | first-update pause: bottle(oca) hook oca(ia) | jump buffer: bomb chu oca | stick bow oca | hook bomb oca | exit: hook zora oca. 6 pauses.

| # | step | current route | ocarina kept |
|---|---|---|---|
| 1 | before the temple | hook, milk(oca), bottle(ia) | hook, milk(oca), oca |
| - | first update after milk | - | hook, bottle(oca), oca (+1) |
| 2 | pump jump | hook, zora, bomb (mid-air) | bomb, zora, oca (on the ledge) |
| 3 | compass chest | hook, milk(oca), bottle(ia) | hook, milk, oca (before the hookshot over) |
| - | first update after milk | - | hook, bottle(oca), oca (+1) |
| 4 | after the chest | zora, bomb, bow | zora, bomb, oca |
| - | Gyorg weirdshot, bomb already down | - | zora, bow, oca (+1, in a pause buffer) |
| 5 | remains escape | hook, bomb, bow | hook, bomb, oca |
| 6 | fairy chest | hook, milk, bottle(ia) | not needed (-1) |
| 7 | out, Stone Tower | oca, bomb, la | la, bomb, oca |
| 8 | boss key skip | chu, bomb, la | chu, bomb, oca |
| 9 | Twinmold | hook, bomb, la | la, bomb, oca |
| - | Twinmold remains escape | - | hook, bomb, oca (+1) |
| 10 | out, to the end | oca, bomb, la | la, bomb, oca |

Pauses: 10 now, 13 with the ocarina kept. Extra 2 x 53 + 2 x 33 = 172 updates against 552 for fetching. Steps 4, weirdshot, 5, 8, 9 are ARGUED from the page, not played.

## Pump jump (OBSERVED, play_gbt-pump-jump.py)
Half milk already on C-Down works as the "cutscene item": no pause in mid-air. Same 77 updates and same number of pauses, so 0 s, but one split-second pause less. Ocarina, full milk, Zora Mask same; empty bottle, stick, bomb, bow no.
Why (code): the hook writes Link's speed from the height of his hand; aiming up puts the hand 45 above him, the item press leaves him in the air with that speed.

## Other places for the ocarina
- A pending chest item is only paid out when surfacing in water (code: Player_Action_60), so dry chests are out: Stone Tower inverted, Clock Town.
- Other ocarina-giving chests in the temple (rooms 3, 9, 10, 12): far, or need the room cleared. Zora Cape: two high on cliffs, one deep under water. Woodfall: near water but a whole extra soar. None looks cheaper than 552 updates (from map data, ARGUED).
- One hookshot trick for both the fairy chest and the pump jump (ocarina on the way in): torches and chest scene still needed; at most about 5 s (COMPUTED). Only tried: the chest trick with the hook aimed at a torch behind Link worked in 1 of 48 timings. Not taken further.
- Roof: Skull Kid holds an ocarina only if slot 0 is empty (FF), and then the long memory scene plays (code). No.

## Dead or not worth it
- Half milk instead of full: no remote hookshot (OBSERVED).
- Full milk with no empty bottle and no pause: hook drops within 20 updates, chest just opens (OBSERVED).
- Hookshot chest in Pirates' Fortress for the Light Arrow: the chest is used up, so no hookshot; and no remote hookshot before having it (ARGUED).
- Snowhead / Inverted Stone Tower chests: no water to finish in (from room data; ARGUED). Woodfall compass chest: about 60 s detour (ARGUED).
- Fire Arrow from Snowhead instead (Wizrobe 45.6 s bot fight, 72 s in all, OBSERVED): saves the compass detour but slower Twinmold and Wrath; between even and +30 s, unclear.
- No magic arrows at all: about even (COMPUTED/ARGUED).
- Freezing the waterfall: no shorter way to the boss; upstairs fairy chest is further than the first-room one (ARGUED).
- Boss room from the first room: known; the Light Arrow is the only reason to go deeper.

## Left
- Gyorg: arrow + bottled fish could do 6 to 89 damage of his 10 (PC harness only). Not tried in the real game: Link must be under water for it and needs a fish. At most about 10 s.
