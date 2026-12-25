Written with generative artificial intelligence. Nothing here has been checked by a human runner.

# Whole route logic: what the game requires to roll the credits

Result: NO new time save that works. No play script or result file was made.
One real lead (Woodfall Temple without Sonata): the entrance is there, but no way down to it was found.
OBSERVED = real game, N64 US, emulator. COMPUTED = from source / map data. ARGUED = reasoning only. 20 updates = 1 s.
The route is for English Wii VC; nothing here was checked on it.

## Least the game requires (COMPUTED, source lines from the read-only source)
credits <- Majora dies: z_boss_07.c:1924 (Termina Field, cutscene FFF7)
 <- Majora's Lair, entrance 0200: exit of the Majora child, En_Js z_en_js.c:513. No remains check.
 <- the Moon, C800: end of the roof scenes, layer 2, scripts 0/1/2 (map data)
 <- roof layer 2: end of Termina Field layer 1, script 2 or 3
 <- those start only in En_Fall, z_en_fall.c:328-341: ALL FOUR REMAINS and scene running.
    With fewer: back to the roof as "failed", z_en_fall.c:345-347.
 <- Termina Field layer 1: end of roof script 3 = Oath on the roof, En_Time_Tag z_en_time_tag.c:98-128.
    Oath plays with any number of remains; it only sets "moon stopped" (25_02) with four.
 <- Oath: quest bit 10, only from the first giant scene (2072 frames).
 <- remains bits 0-3: only Item_Give of the remains, offered only by Door_Warp1 in a boss scene.
    The boss Init makes that warp instead of the boss when the dungeon's CLEARED flag is already set
    (z_boss_01.c:902, z_boss_hakugin.c:588, z_boss_03.c:454, z_boss_02.c:591).
So there are two real gates: four remains (En_Fall), and Oath. Everything else in the route serves those.

## Measured cost of the forced end scenes (OBSERVED, one run each, ocarina on roof, mashing)
| | updates | s |
|---|---|---|
| last Oath note to control on the Moon, giants scene never seen (93_04 off) | 5640 | 282 |
| same, giants scene seen before (93_04 on, flag written by memory) | 4256 | 213 |
| difference | 1384 | 69 |
93_04 survives Song of Time, but its only writer is En_Fall itself (line 340) with four remains. No other writer found. Not usable.

## Best lead: Woodfall Temple without Sonata (blocked; see round 2 at the end, which closes it further)
- Before Sonata the temple is not absent. Dm_Char01 loads it, with collision and its exit, 400 units lower
  (z_dm_char01.c:106-119). COMPUTED: exit floor x -20..32, z 63..180, y -196.
- OBSERVED: flag 20_01 off, Zora PUT there by memory at (6,-190,120): Woodfall Temple loads within 30 updates.
- OBSERVED: put at (6,-39,120), on the normal floor right above it: nothing happens. So Link has to be about 157 units lower.
- It would remove the Sonata part (palace hover, monkeys, song) and the 421-frame rising scene (21 s). Whole block NOT measured.
- Why it is blocked:
  - the swamp floor at y -40 covers the whole basin, out to about 1890 units from the middle; no hole.
  - floor checks start 50 units above Link's last position, so falling speed does not get him through.
  - swimming under the floor from outside the map voids: OBSERVED at (6,-150,1000), void fade starts within 2 updates.
    Cause: swimming with no floor below (z_player.c:6480).
  - not swimming (cutscene state) does not void there (OBSERVED: fell from -150 to -472), but he would need about
    1,480 units sideways while dropping under about 150. COMPUTED: 40-80 units per update. No known speed does that.
- Would open it: any state that sinks Link 50+ units through a floor near the middle, or long sideways flight under water level without swimming.
- Not a new idea: web search excerpts quote a TASVideos low% forum post saying Sonata can be skipped with Epona, Pictograph Box and Hookshot
  (thread around tasvideos.org/Forum/Posts/461837 and 463183). How it works is not in the excerpts, and that site is blocked from this machine,
  so the post itself was not read. The NMG route has none of those three items at that point. The saved ZSR pages do not describe a Sonata skip.

## Ideas tried
| idea | outcome |
|---|---|
| Roof before midnight + empty ocarina slot + 0th day restore = moon scene with no remains | DEAD. Midnight is the only setter (z_en_test4.c:497), and the roof's clock speed is 0 (COMPUTED, room data). OBSERVED: clock did not move there, though text was open for much of that run |
| Emptying the ocarina slot with item 0xFF (stray fairy chest) | not played; pointless now that its use is dead |
| Song of Time cutscene number (FFF7) + other entrance: Zora trial from Woodfall, Deku trial from Oceanside Spider House | landings good (table), but nothing in those scenes changes the entrance during that fade (actor lists checked) |
| Song of Time's own 0th day restore during its own fade | DEAD: the restore ends before the fade starts (z_message.c:6033) |
| Saved cutscene number surviving in a restored save | DEAD: cleared at every scene load (z_play.c:2217) |
| Telescope exit + midnight | DEAD: landings invalid or useless |
| Midnight in South Clock Town in the same update as the tower door | DEAD: exits check for a running fade |
| Termina Field layer 1 by owl warp | DEAD: nothing there starts the scene |
| Remains or Oath from get-item manipulation, bottle writes, ammo writes, song prompts, cutscene commands | DEAD: no writer reaches the bits |
| CLEARED flag without the boss fight | no reachable source found; not proved impossible |
| Great Bay Temple without New Wave Bossa Nova | Zora Cape has no floor exit to it; entry is the turtle actor, awake only after the song |
| Remains needed for the Moon child or Majora | none, but only reached through the roof scenes |

## Best ideas left
1. Read that TASVideos thread: if its method can work with fewer items, it is worth a Sonata skip. Otherwise a way through the Woodfall floor (above).
2. A source for a CLEARED flag before the boss: each one would replace a boss fight with a blue warp.
3. An early 93_04: 69 s.


# Round 2: getting Link into the sunken temple (25 Dec)

Result: no way found. Nothing in this round saves time. One real gap in the game was found (idea 3), it was
tried in the game and the best trigger misses by one update. A correction to round 1: standing next to the sunken
door is not enough by itself, most forms float up and away from it (see "What happens when he does get there").

Marks: OBSERVED = seen in the real game. COMPUTED = from the map or the program. ARGUED = reasoning only.

## Idea 1, sinking below a floor: dead
- Deku flower: only the drawing goes down (39 units); the real height never changes. COMPUTED
- Lily pads never go below their floor. Goron pound, ice block, statue, talking, chest: none lowers Link. COMPUTED
- Ledge climb and chest moves run without floor checks, but there is no ledge or chest over the temple. COMPUTED
- Song scenes (soaring, double time) switch off floor checks and also movement, so he cannot fall. COMPUTED

## Idea 2, coming in from the side: dead
- The floor at y -40 has no hole anywhere in the basin (grid of rays, logic/hollow.py). The nearest ground with no
  such floor under it is about 1200 to 1500 units out; from there to the edge of the temple's own floor are about
  1480 units with nothing underneath. COMPUTED
- With nothing underneath, a swimmer voids within 2 updates (OBSERVED in round 1). To cross he would need hundreds of
  units per update. The superswim page is only a video link; no speed that high was found.

## Idea 3, position from one place and area from another: gap is real, no trigger
- Placed by memory: Woodfall loaded with a "return to this spot" position from another area. Link appears under the
  swamp floor beside the sunken temple. The same load without it puts him at the owl. OBSERVED (logic/prin.py)
- All normal pairs of spot and area are written together, so they always match. COMPUTED
- The one mismatch: from 130 updates after the song, Song of Soaring rewrites the target area EVERY update until the
  area changes and never touches the return spot. If Link voids, takes a grotto exit or meets the 6 AM reload while
  that song actor is alive, Woodfall loads with the old area's spot. COMPUTED
- So Link must be free while the soaring song is running. Ways to free him, all checked:
  - Another scene holding the camera slot when the song starts, and freeing Link when it ends. Best place: Road to
    Southern Swamp, on the route, start spot (331,-143,245) right over the temple's ledge ring, and Tingle's pop scene
    is one of the few allowed to start next to any other. Tried with the pop put in by memory at 5 different updates
    around the ocarina press (logic/tingle.py). OBSERVED:
      pop 2 before the press: Tingle's scene plays, no ocarina
      pop 1 before the press: game locks up (Link holds the ocarina for ever; watched 40 updates, ARGUED for ever)
      pop 0 or 1 after, or 2 after: soaring runs normally; Tingle asks for the slot one update too late
    Reason: while the ocarina is out he is frozen, also in the update in which the song actor books its slot. COMPUTED
  - Characters that are not frozen by the ocarina and have a higher scene rank: only in Southern Swamp (owl stone,
    needs the song unlearned), Clock Tower roof, fairy fountains, graveyard (Keeta), Snowhead (Biggoron),
    North Clock Town (grotto), Swamp Spider House, Deku King, the Moon's Goron trial, the Music Box House. The list is
    COMPUTED from the map data; that none of them helps is ARGUED (none is in an area with a fitting start spot).
  - Getting an item during the song: can stop the song's scene, but Link then stays locked in the item pose for longer
    than the 30 updates left. COMPUTED
  - Damage, death, 6 AM, voids during the song: all blocked while he is locked. COMPUTED
  - First void or 6 AM, then soaring inside that fade: the fade is about 20 to 30 updates, the song needs far more. ARGUED
- 0th day only reloads the area Link is in. Owl save, telescope, grotto, death write spot and area together. COMPUTED

Spots of other areas that lie over the sunken temple (would matter only if a trigger is found). COMPUTED
  Road to Southern Swamp start 0 (331,-143,245); Goron Village start 1 (77,-200,393);
  Astral Observatory start 1 (-6,-129,133) and 2 (107,-84,-209), but soaring is not allowed there;
  inside the Clock Tower start 6 (-75,-175,1), soaring not allowed there.

## What happens when he does get there (OBSERVED, spot set by memory, temple down, logic/prin.py)
- human, Zora, Deku: float up about 10 units per update THROUGH the swamp floor to the surface within 12 to 24
  updates and take poison damage there. Zora pressing B at once: same. Swimming up is not stopped by the floor.
- Goron: sinks to the temple's ground at y -196, but walks out of the doorway first (stops at z 196, the door ends at
  z 180) and drowns about 65 updates after arriving.
- So even with a trigger, a good facing direction and a sinking form would be needed. Round 1's "temple loads" was
  with a Zora put at (6,-190,120), right on the door floor.

## Idea 4, raising the temple without the song: dead
- The height depends only on the "temple raised" flag, whatever version of the area is loaded. The flag is set in one
  place, by Deku Link playing Sonata on the platform, and the game only accepts Sonata if it was learned. COMPUTED

## Idea 5, what a Sonata skip would be worth
- Playing Sonata 187 updates + rising scene about 433 updates = 31 s. OBSERVED by another agent (woodfall.md)
- Deku Palace part (song storage, grotto, hover, lesson, way out): roughly 2 to 2.5 minutes. GUESS, not measured.
  The swamp must be visited anyway for Song of Soaring, and Deku Mask, Zora Mask etc. stay.
- Nothing later in the NMG route text asks for Sonata. Other uses in the game: Keeta, sleeping scrubs, crows. COMPUTED
