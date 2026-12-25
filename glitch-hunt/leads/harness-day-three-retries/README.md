# Harness: day-three retries

For `leads/day-three-retries.md` (leads c005-1 and c126-0). The game's own files, read from the decomp and not changed, compiled as 32-bit PC programs.
No game file is involved.

- `build.sh [MM_DIR]` builds `build/retry` and `build/postman` (gcc-multilib, python3, one core, under a minute). `run.sh` builds, runs all, fills `results/`.
- `harness/retry.c`: made-up rooms for the canyon, the hideout and a town, a made-up attack that hurts Link, the modes. `harness/glue.c`, `sim.h`, `tools/`: stand-ins
  and generators, copied from `../harness-room-loads-twice` and `../harness-c005-1` (that one was never finished and is not needed).
- `harness/postman.c`: the last night's clock with the postman's own stages and schedules.

**Real in `retry`:** `z_player.c`, `z_game_over.c`, `z_play.c` (main loop, respawn helpers, fade), `z_scene.c`, `z_scene_table.c` (the entrance table), `z_room.c`,
`z_actor.c`, `z_parameter.c`, `z_inventory.c`, collision, heap, `z_en_test3.c` (Kafei) with its schedule, `z_obj_nozoki.c` (mask on the belt), `z_en_bom.c`.
**Made up:** rooms, positions, switch numbers (80 = forgotten, 16 = remembered), the blow, cutscenes, text, sound, camera. Actor memory is reset by hand at a scene
change, where the console reloads the actor's file. `Play_Init` itself is replaced by a short copy of its order of calls. The clock is a plain 3 per frame.
**Real in `postman`:** `z_kankyo.c`, `z_en_pm.c`, `z_schedule.c`, `z_common_data.c`. Handing over the letter sets the flag his text script sets. An owl save is a copy
of the save block; a reset clears the one variable that `src/boot/idle.c:89` clears on the console.

| run | result |
|---|---|
| `retry` | hideout again, same spot, belt back at its start |
| `finish`, `lost` | Kafei gets the mask on the second visit, also when it was lost on the first |
| `loop` | four rounds in a row |
| `void`, `voidin` | a fall in the canyon does not spoil it; a fall or time-out inside replaces the first game over |
| `kept` | if the game remembers the first switch, the belt starts by itself |
| `nevermet`, `town`, `soar`, `soarout`, `fairy` | controls: Link stays in the canyon |
| `otherdoor` | if the hideout's door were the other kind of exit, it does not work |
| `pit` | a fall that ends on the ground of a pit inside: Link lands in the canyon at the hideout's coordinates |
| `bombs` | one Blast Mask blast costs half a heart |

Checked 25 December 2026. Not done: any real room, any console or emulator, owl-save code, Anju and the wedding.
