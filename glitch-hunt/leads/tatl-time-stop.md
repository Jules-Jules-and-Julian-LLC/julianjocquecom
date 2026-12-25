# Hop past Tatl's "stop and listen" spot and the clock stops

Status, 25 Dec 2026, played in the real game (N64 US, emulator; not on a console): **the clock stop is real, but a player cannot get it.**
All maps hold only two spots of the right kind, and both sit right behind a door that hands Link straight to Tatl.
Lead c070-0. The state is a **variant of the known Time Stop**. Spinning past a spot to skip Tatl's text is
known to runners (TASVideos). That it can leave the clock standing still is what we add; web searches on 25 December 2026 did not turn that up.

## In the real game

**The two real spots**, each a circle of 120 units around the point and 40 high:

| Place | Point | Text | Why it fails |
|---|---|---|---|
| Woodfall Temple, second room, just inside the door | (0, -1185, 650) | 0x204 | the door walk ends at z 646, in the middle |
| Great Bay Temple, second room, just inside the door | (0, -210, 2280) | 0x251 | the door walk ends at z 2296, in the middle |

When the door walk ends, the game asks "does Tatl want to talk?" before Link can do anything (`z_player.c`, end of `Player_Action_35`).
88 tries at each door with different buttons all gave her text on the same update. Deku and Zora Link, and random button sequences, did no better.
No other way into either room before she has spoken was found on the maps.

**The effect itself, tested in Great Bay Temple.** Written to memory: her "already said" flag cleared, and Link put on the platform beyond the spot.
Then buttons only: a sidehop over the rim of the circle, ending near the edge of the platform.

| One minute later | Hop | Walk in (control) |
|---|---|---|
| Tatl's text | none | appears, closed with A |
| Clock | moved 0 | moved 3600 units (80 game minutes) |
| Camera | **stuck** | normal |
| Link | walks and climbs freely, ocarina and masks do not come out | normal |

Walking back into the spot ended it.

**What this changes below.** The camera is not normal: both real spots have their own camera scene, and that scene has no end. All other forced spots
have the sign the other way round, so hopping over them only skips the text. That includes the one in the opening woods, (1759, 0, -421), 60 units around.

**Rerun:** `python3 machine/real/play_tatl-time-stop.py`, result in `machine/real/results/tatl-time-stop.json`.

## Short version

*From here on: written before the game file was available, from a made-up room with made-up spots.*

In some places Tatl speaks up by herself and Link has to stop and listen. The game does two things there. It starts a "conversation" scene,
and it makes Link talk. The first works while he is in the air. The second needs him on the ground.

If he is off the ground the whole way across, the scene starts and the talk never does. Only the talk would have ended the scene. So Link
runs on freely, no text appears, and the three-day clock stands still until he leaves the area or Tatl gets a word in.

**Is it a practical time stop?** No, see above: no real spot can be crossed. In the made-up room the clock stood still for 20 minutes in the run, and one
hop was enough. It cannot be carried to another area, and doors, talking and usually the ocarina are blocked meanwhile. No, as a way to
get through three days with more time.

**Is "walk around on zero hearts" real?** No. Link does not die, but with no hearts the game ignores the controller. He stands there for good.

## What to try (answered: there is no place where this works)

You need a place where Tatl flies out and talks **without** you pressing C-up, on a file where she has not done it yet. She often does it only
once, so keep a save or start the cycle again.

1. Let it happen once on foot and note where Link was stopped. That is the edge of the spot. Go back to before it happened.
2. **As Deku Link:** run at the spot, press A a step or two before the edge, and keep the stick held. The spin carries him through. No jump needed.
3. **As human Link:** stand about a step before the edge with your side to it. Hold Z, push the stick towards it and press A to sidehop.
4. **From a ledge:** if the spot is right below one, run off the edge and fall through it.
5. Watch the clock at the bottom of the screen for ten seconds.
6. Do what you came for in this area. Keep out of every place where Tatl speaks by herself.

**What you should see:** no text, Link moves as usual, the camera is normal, and the clock does not move. Doors do not open with A.

If there is no text but the clock runs on, the spot is of the other kind. Hopping over it skips Tatl's text and nothing else.
On foot both kinds look the same: Tatl speaks and Link stops. Only the clock test tells them apart.

## How big may the spot be

Link is about 45 units tall. The game runs 20 frames a second. The spot must hold him for at least two frames, and he must not touch the
ground inside it. "Works from" counts 60 starting distances, 1 to 60 units before the edge.

| Move | In the air | Fastest | Works from |
|---|---|---|---|
| Deku spin (stays on the ground, talks to nobody) | - | 14.9 a frame | up to 96 wide 60 of 60, 120 wide 58, 160 wide 18, 200 wide 0 |
| Sidehop | 5 frames (0.25 s), 72 units | 12.8 | 24 wide 48, 32 wide 40, 48 wide 24, 64 wide 8, 72 wide 0 |
| Jump attack (Z, forward, A) | 7 frames, 57 units | 7.6 | 16 wide 41, 32 wide 25, 48 wide 9, 64 wide 0 |
| Backflip | 10 frames, 40 units | 9.0 | 16 wide 21, 32 wide 7, 40 wide 0 |
| Run off a ledge 60 high | 18 frames, 157 units | 8.2 | up to 64 wide 60, 96 wide 59, 128 wide 27 |
| Run off a ledge 160 high | 23 frames, 197 units | 12.4 | up to 128 wide 60, 160 wide 35, 192 wide 3 |
| Hookshot pull | 18 frames for 486 units | 30 | 96 to 320 wide yes, 40 wide no (one distance each) |
| Deku flower glide | 141 frames | 8.9 | 80 to 480 wide yes, if he flies through it low enough and lands outside |
| Run, roll | 0 | 8.2, 12.4 | never: he stops and listens |
| Riding Epona | - | 9.3 | never: she stops dead and the text opens |

- The ledge rows used spots 200 high. A spot only 40 high at the foot of these ledges did nothing: he flew over it.
- **Big spots can be clipped at the rim.** On a round spot 200 wide, a sidehop 95 to 99 units off its middle worked from 22 to 44 of 60
  distances. That is a strip about 5 units wide on each side, so expect many tries.
- By hand: the Deku spin asks for almost no aim. The sidehop over a small spot should work about every second try. These are guesses from
  the distances above, not from a person playing.

## What makes it fail

- **One frame on the ground inside the spot.** Tatl speaks and everything is normal.
- **The other kind of spot.** The game checks the sign of one number in the spot's data. With the sign turned round, nothing froze in any test.
- **The spot belongs to a real camera scene.** Both real ones do. The scene has no end, so the clock still stops, but the camera is stuck.
- **Tatl is not with Link**, or she has said it already.

## What the state does

Same crossing and same buttons each time. The control differs only in that one sign.

| Tried in the run | Control | Time stopped |
|---|---|---|
| Clock after one minute | 79 game minutes later | not moved |
| Clock after 20 minutes | not measured | not moved |
| Talk to someone with A | text opens | nothing happens |
| Wooden door with A | goes through | door is offered, Link stays |
| Ocarina | comes out | does not come out (see below) |
| Another actor asks for its cutscene | gets it | never, in 60 frames |
| Transformation mask | works | works, clock still stopped |
| Drink a potion, pick up a heart piece | works | works, clock still stopped |
| Pause menu | opens | opens |
| Walk into an exit to another area | leaves | leaves |
| Fall into a void | void-out starts | void-out starts |
| Drown as Deku Link | back on the shore | back on the shore, **clock still stopped** |
| Lose the last heart | dies | stands alive, controller dead, pause opens. One heart back and he runs again |
| Lose the last heart, area without a death camera | dies | dies |

The ocarina and the zero hearts depend on the area having its own camera scene for them. The made-up room had them. An area without one lets
the ocarina out and lets him die. Which areas have them is in the game file.

**What ends it** (all but the last seen in the run):

- walking into the same spot again, or into any other where Tatl speaks by herself: close her text and the clock runs;
- loading an area: the game clears the scene list each time;
- a few characters and objects that tidy up conversations on their own (61 actor files have such a line; from reading only).

If he has no hearts at that moment, he dies then.

## Against the known Time Stop

Known version, from our catalogue (`catalog/known-a.md`, zeldaspeedruns): interrupt a bottle with shield and target. The camera sticks beside
Link and he moves relative to it. The clock stops and cutscene triggers do not fire. It is used to skip Mikau's scene. We did not run it.

| | Known | This one |
|---|---|---|
| Needs | a bottle and tight timing | a spot of the right kind, one hop or spin |
| Where | nearly anywhere | only where such a spot is |
| Camera and movement | stuck camera, odd movement | stuck camera, normal movement |
| Clock, cutscene triggers | stopped, blocked | stopped, blocked |
| Skips Tatl's text | no | yes |

So it can do nothing the known one cannot, and in the real maps it cannot be reached.

**Best use, had there been a reachable spot.** Blocking a cutscene trigger in the same area with normal controls, or simply skipping the text. 176 actor files ask the cutscene
manager for a turn first, and in this state none of them gets one. The timed part of a single area is the other use. In the
opening woods runners already get past a Tatl text with a spin or by walking backwards round its edge, so at least one real spot is narrow enough
to spin through. Its kind is known now: it only skips the text.

## Code trace

- `z_elf_msg.c:100-131`: inside the cylinder the spot sets a forced Tatl text and queues the conversation scene. If the text is forced and
  `home.rot.x < 0`, the next frame calls `CutsceneManager_Start` with no look at whether Link can listen. `z_elf_msg3.c:101-128` is the same with
  a square. `z_elf_msg4.c` (`func_80AFD668`) is the same with a second marker, Elf_Msg5.
- Size (`z_elf_msg.c:67-86`): radius 4 x |rot.x| units, height 4 x rot.z units, 40 if zero. Only heights above the spot's own base count.
- `z_eventmgr.c:29-30`: the conversation scene has length -1, so it never runs out. It has no camera either.
- `z_player.c:7978` (`Player_ActionHandler_Talk`): this is where Link starts to listen. It needs the ground (about `:8030`). Hops, falls, the
  hookshot pull, the glide and the Deku spin never call it.
- `z_player.c:16071`: closing the text is what stops the scene.
- `z_kankyo.c:1199-1215`: the clock moves only if no scene is current.
- Refused: talking `z_player.c:8043`, doors `:6803-6808`, ocarina `:7924`, all through `CutsceneManager_IsNext`. Death `:12594-12598`
  through `func_808323C0` (`:4729`), which says yes at once if the area has no such scene.
- Zero hearts: `z_player.c:12901-12905` blanks the controller when health is 0.
- Drowning Deku: `z_player.c:8994-9000` and `Player_Action_1` (`:14159`) put him back without loading the area.
- Epona: `z_en_horse.c:4249` sets her speed to 0 while any scene is current. Then `z_player.c:16748` lets Link talk.
- Area load: `z_scene.c:485` calls `CutsceneManager_Init`.

## Where such spots could be

The source has no positions. All it gives is this:

- Texts are 0x200 to 0x2FF, one per spot. The text file itself is not in the source tree.
- `z_elf_msg6.c` is a **different** kind, for story hints: Clock Tower opening, after each boss's remains, the Zora Mask, Epona's Song. It forces the
  text but starts no endless scene, so those cannot stop the clock.
- `Elf_Msg2` is the kind where Tatl waits for C-up. It is no use here.
- A spot can wait for a switch, or for all enemies in the room to be beaten (`z_elf_msg.c:37-65`). Rooms where Tatl comments after a fight or a
  puzzle are worth a try.
- From the catalogue: the end of the opening woods has a Tatl text on a trigger people walk round.

**From the game file:** the maps hold 39 of these spots. In 10 of them Tatl forces her text, and only the two above have the right sign as well.

To run the made-up room again: `harness-tatl-time-stop/README.md`.
