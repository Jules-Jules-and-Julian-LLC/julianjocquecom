# Sonata, Zora Mask, Pirates' Fortress, lab, New Wave Bossa Nova, milk

Result: **no new time save that works.** No play file, no result file. 20 updates = 1 s.
OBSERVED = seen in the real game. COMPUTED = from numbers. CODE = read in the source, not played.
Set-ups were made by memory writes (place, items); the tests themselves were buttons, except where it says otherwise.

## What the time goes on
| part | updates | s | how |
|---|---|---|---|
| Sonata: ocarina out to the yes/no question | ~250 | 12 | OBSERVED (ZSR's monkey text skip covers it) |
| Sonata: "yes" to standing outside the palace | ~1475 | 74 | OBSERVED; 958 of it after the correct play |
| Soaring: owl text 93, stone 16, scene 334, song 24, rest 377 | ~845 | 42 | OBSERVED |
| Mikau: end of Song of Healing to control | ~2175 | 109 | OBSERVED; 625 of it (31 s) after the mask is already owned |
| Lab: one egg dump | 191 | 9.6 | OBSERVED; seven = 1337 (67 s) |
| Lab: one pause with equip swap (six in the route) | ~53 | 2.7 | taken from the Great Bay work, machine speed |
| Lab: after the 7th egg until the song may be played | ~304 | 15 | OBSERVED; to the end of the texts ~366 |
| Pirates' Fortress, fairy + bottle dupe on Milk Road, buying milk | - | - | NOT measured |

## Is the step needed at all?
- Woodfall Temple without Sonata: no other setter or way in found (CODE).
- Great Bay Temple without the turtle: no other way in found (CODE).
- Seven eggs and the hatching are needed for the song flag (CODE). The count waits for each egg's own scene (OBSERVED, scene id written by memory).
- Faked songs through the last-played-song value: dead (CODE).
- Index Warp: map points are set only by loading their scenes. No cheaper source for Goron Village found (CODE). Zora Hall point against the later swim from the Great Bay owl: about even (COMPUTED, not timed).

## Tried and dead
| idea | outcome |
|---|---|
| B mashed right after the ocarina at the monkey, 7 timings | lesson starts anyway (OBSERVED) |
| Pause or ocarina in a gap of the lesson | menu never opens at 0-3 updates (OBSERVED); gaps are one update and Link is still held (OBSERVED + CODE) |
| Stored Soaring in the lesson | owl map opens, no warp (OBSERVED) |
| Time stop for the lesson or the lab | no way to reach a useful one for the lesson (CODE); in the lab the egg count stops too (OBSERVED, by memory) |
| Leaving the king's room after "yes" (the monkey still gives the song when he is unloaded) by sliding out or by dying | the real exits are over 250 units from the monkey, he answers within 100; death needs Link out of scene mode, which never happens after "yes" (CODE, not played) |
| Pause between the two Mikau scenes to leave early | blocked by the running scene and the load (CODE) |
| Faster Mikau push | speed is capped, lifting only in shallow water (CODE); the shorter push is leads/c148-1.md |
| Dodging the text after the 7th egg | 15 sidehop/backflip timings as Zora, talk always taken 2 updates after control (OBSERVED) |
| Egg from outside the fortress tank, or floating as a human | out of reach; the surface is ~77 above the 60-unit limit (COMPUTED) |

### Keeping the real egg while dumping it (would remove equip swaps in the lab)
The game writes the empty bottle to whatever slot the remembered button has, 76 updates after the press. So: change the button in between.
- START on the same update as the egg button: menu opens, the egg press is lost. START 1-5 updates later: no menu (OBSERVED). Reason: a waiting item counts as "in a cutscene" (CODE).
- Second C button 1-4 updates after the first, about 5,900 random button strings as Zora and human with slow turning, Z, R, A, B: 0 hits (OBSERVED).
- Same during backflip, roll, slash, jump slash, spin, shield, hookshot in hand: 0 hits (OBSERVED, fixed list of timings).
- Swap of the egg over the nut slot, which would give the third bottle for free: a swap needs a top or bottom row slot, nuts are in row two (ZSR rule, agrees with the code).

### Swap without turning pages
Cursor to the page edge with the stick, then up-right + C: cursor lands on the ocarina slot but nothing is equipped, 16 timings (OBSERVED). The edge clears the remembered item (CODE). Page turns are needed.

### Milk Road: doing without the third bottle
- Catching straight into the nut slot: the catch only works if the remembered button shows an empty bottle (CODE).
- Bottle dupe with the egg in the fortress: outside the lab Link shows the egg instead of dumping it (CODE).
- Half milk so that no extra empty bottle is needed: the remote hookshot does not work with half milk (OBSERVED in the Great Bay work).

## Small facts that are new to me but save nothing
- Stick barely tilted (Link turning on the spot), one update later Z+R, one update later C with an egg: the item waits two updates and only then starts (OBSERVED, Zora and human). Menu cannot be opened in that time.
- With an empty bottle in hand and its button held, Z+R let go swings the bottle without a new press (OBSERVED). While shielding, pressing another usable C button changes the remembered button without using that item (OBSERVED). A catch after that was not played.
Neither uses a pointer to a deleted actor, so neither is near the SRM line.

## Not covered
- Travel: no new faster movement tested in any of these areas.
- Pirates' Fortress: no step timed. Milk Road: fairy, dupe and milk not timed.
- Order of areas: only the map-point trade above, by numbers.
- All on the N64 US program; nothing tried on Wii VC.

## Best ideas left
1. The 31 s after the mask is owned at Mikau. Needs a way out of a running scene; none known to me. (Skipping his walk up the beach is another matter, see play_mikau-soar-away.py by someone else.)
2. Lab: an item press that waits longer than two updates in a state where a second C press is read.
3. Time the fairy and dupe on Milk Road and look for a catch nearer to the route.
