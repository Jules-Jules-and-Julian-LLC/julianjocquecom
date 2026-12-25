# moon1: B1 (0th day restore), B4 (stale respawn, telescope), "A never consumed", full A x B list

Result: NO pair of game events that lands on the Moon (or any other listed payoff) by buttons. The Moon landings stay memory-only.
Files: moon1/axb.py -> moon1/axb.txt (enumeration), moon1/sot_order.py (measured order), moon1/own.py, moon1/inst.py.

## Enumeration (computed from the real entrance table)
381 A (every writer of nextCutsceneIndex in the source with its scene, plus every scripted cutscene in every scene layer whose table entry has a layer
number, a superset) x 2506 B (soaring, own entrance, walk-out exits, actor exits by placement, telescope, death) in the same scene.
Rows that reach a payoff, and why each is dead (ARGUED from source unless marked):
- Song of Time (+8) + own entrance: Oceanside Spider House 4A00 -> Deku trial -> Moon; Inverted STT / roof / Giants' Chamber / Goht / GBT / Woodfall rows. See 1.
- Song of Time + soaring (8640 -> Zora trial -> Moon), any scene: both need the same ocarina session; the overlap is moon2's part.
- Goron graveyard scripted (+5) + soaring AA30 -> inverted Stone Tower: the script starts from Song of Healing; soaring cannot be playing.
- Giants' Chamber ending + soaring, Romani (+6) + soaring AA30, Majora dead / moon crash / tower interior / roof layer 1 / dream + soaring: Link has no control or no songs there.
- Link trial + midnight with no ocarina: no way to be there without the ocarina slot. The tower interior script + exit 2E10: first cycle autoplay, no control.
- Telescope 4C20 needs +4, +5 or +6 in Termina Field: no such A exists there.

## 1. Song of Time + 0th day restore
OBSERVED (buttons, Oceanside Spider House, with and without the owl-save flag, updates): Yes; write starts 162, status 0 at 201 (from source the restore happens in that same update; not seen directly, own entrance is the same value), APPLY_SOT 202,
FFF7 203, fade ends 225, landing 226. The entrance must be rewritten between 203 and 225 (22 updates); the restore comes 2 updates too early.
Structural, not timing: APPLY_SOT is only set when the write status is 0, and any new write needs a text box, which clears the ocarina mode. Lag does not help.
save.cutsceneIndex inside the restored save is only ever 0 or FFFD (FFFD becomes 0): no layer.
## 2. Death as B
Damage and death are not processed during a transition, dying needs 84+ updates of animation plus the fanfare, the longest fade is 50, and Link cannot leave the
death action before the fade. Dead both ways round.
## 3. A never consumed
Every transition ends in Play_Init, the title or file select, and each consumes or overwrites the number. Dead.
## 4. Stale respawn
DOWN is rewritten on every arrival except in grottos, so 4C20 does not survive; TOP is always spawn 0. Grotto return entrance = own scene. Dead.
## 5. Same-update window
Only exits of type INSTANT would let a guarded A through; the useful one is 2E40 (+8 -> Woodfall Temple), used by the opening only. 6 AM / midnight check
the mode but not the trigger; they update before Link and refuse while he is in a cutscene or plays the ocarina. Dead.
