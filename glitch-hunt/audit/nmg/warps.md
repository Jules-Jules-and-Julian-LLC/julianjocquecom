# Warps and resets across the route

Result: no new trick that saves time. No play script or result file was made, because nothing works with buttons only.

Labels: OBSERVED = seen in the real game. COMPUTED = from the real entrance table / maps / RAM. ARGUED = from reading the source, not run in the game.

## Entrance model (COMPUTED, landing part OBSERVED on 4 pairs)
- Landing = table row (entrance + layer). Layer = (pending cutscene number & F) + 1 when that number is FFF0 or more.
- Spawn lists sit back to back, so a layer past the end of a list rolls into the next scene.
- The entrance is read at the END of the fade; the pending cutscene is read when the new scene starts.
  So a wrong warp needs A (sets the pending cutscene) and then B (changes the entrance during A's fade).

### Forced landings: entrance + cutscene number WRITTEN TO MEMORY, not a trick
| pair | landing | seen |
|---|---|---|
| 4C20 + FFF3 | Deku trial on the moon | then the Moon field with control, 50 s with mashing, no remains |
| 8640 + FFF7 | Zora trial | then the Moon field with control, 67 s with mashing |
| 5400 + FFF7 | Termina Field ending scene | 46 s later "Dawn of a New Day", then the field reloads; not checked as a run finish |
| 1C00 + FFF2 | flashback | still running at 125 s, too slow to be useful |

### Useful landings (COMPUTED; "+n" = layer)
- Moon trials: 4C20+4, 4C10+5, 4C00+6, 4A00+8, 8640+8, 7610+7, C420+9
- Majora 0000+6. Roof 2A00+6, 2810+9. Giants CA00+4, C800+6
- Odolwa 3600+4, 3610+3. Goht 8040+8, 8050+7. Gyorg B600+6
- Temples: Woodfall 2E30+7; Snowhead 3A00+4; Great Bay 8A40+6..8; Stone Tower 2400+6; inverted 2800+4, 2600+8; inverted tower AA00+8
- All scene exits x layers 1-9: warps/exitland.txt (109 rows). Actor-written targets: warps/wr.py.

### What can set A and B (ARGUED from source)
- A: Song of Time (8), ocarina item text closing (3), midnight clock tower scene (2), aliens fail / Cremia (4), Ma4 (6), roof timer (1), blue warps (1-3), moon-crash fire wall (9), credits (8).
- B: telescope exit; soaring; end of Song of Double Time; game over; NPCs that move you.
- Closest misses:
  - 4C20 (telescope exit) needs layer 4, which only aliens-fail or Cremia sets, in other scenes.
  - 8640 (soar to Woodfall) needs layer 8 from Song of Time. Both use the same player ocarina state, so they cannot overlap.
  - 4A00, 8040, 8A40, 2600, AA00, 2A00, CA00 + Song of Time need walking through an exit during its fade. Exits and voids are blocked while a fade runs.
- NPC and object targets: none has a useful layer 8 landing except 8640, which is the soaring actor itself.
- Day 9 (layer 7) is out of reach: the day counter stops at 4 and only the ending sets 9.
- Owl saves never keep a pending cutscene (it is set to 0). The title screen guards it too.

## Ocarina slot question (ARGUED)
- The midnight clock tower scene away from South Clock Town tests the slot for EMPTY (FF). A bottle or egg does not count.
- A bottle or egg does count for "slot is not the ocarina": first-cycle Termina Field on entry (not by the telescope entrance), and Tatl texts (already in the route notes).
- No way found to put FF in the slot.

## Index Warp
- Table read from real RAM for cursor -60..119 (OBSERVED): only 0-9 are warps. 10 = mode 32, 11-13 = 0, 14 = mode 0A. Nothing useful outside 0-9.
- Map points come only from a fixed scene list per region. No cheaper way found to get the points the route uses (ARGUED).
- NOT timed: the route's Zora Hall point (about 38 s, my estimate) against soaring to Great Bay Coast and swimming.

## Resets
| idea | outcome |
|---|---|
| Deathwarp from a boss room straight to outside the temple | Dead (ARGUED). Death returns you to the temple entrance because boss doors keep that point. Would have saved about 6-9 s three times (estimate) |
| Soar from the corridor in front of the boss door | Code allows it: Woodfall room 12, Snowhead 13, Great Bay 15 have no map (COMPUTED). Not run in the game. No use: boss scenes have no exit back (COMPUTED) |
| Game over / console reset / owl save instead of current travel | No place found where it wins (ARGUED). No timed cost table was made; the soaring cost I used, about 16 s, is an estimate |
| Restore after 0th day / owl save to keep a layer | Dead (ARGUED) |
| Void during a Song of Time or blue warp fade | Dead, voids are blocked in a fade (ARGUED) |

## Not covered
- Timed reset costs in the real game.
- Button-only attempts at the A+B overlaps; they were ruled out by source reading.
- Whether Wii VC differs anywhere here.

## Best ideas left
1. Any way to leave FFF3 pending, or an aliens-fail/Cremia fade running, into the Observatory: Moon with no temples.
2. Any way to walk through an exit during the Song of Time fade.
3. Any way to empty the ocarina slot (FF).
4. Any way to enter a temple with the respawn flag not 0: moves the deathwarp point outside.
