# Harness: a room that loads twice

For `leads/room-loads-twice.md`. The game's own code (read from the decomp, unmodified, compiled as a 32-bit PC program) walks
Link through a **made-up scene**. There is no game file in it.

- `build.sh [MM_DIR]` builds `build/twice` (gcc-multilib, python3, one core); `run.sh` builds, runs everything and writes `results/run.txt`.
- `harness/twice.c`: the made-up scenes, the stand-in cartridge, the text box, one frame of the game loop, the walks.
- `harness/glue.c`, `harness/sim.h`, `tools/`: stand-ins and generators, started as a copy of `../harness-c074-0`.

Real: `z_room.c`, `z_scene.c`, `z_play.c` (scene start, grotto return point), `z_actor.c`, `z_en_holl.c`, `z_door_ana.c`, `z_en_item00.c`,
`z_en_elforg.c`, `z_en_box.c`, `z_player.c`, `z_parameter.c`, collision, actor heap.
Made up: the rooms (flat floor, a wall, doorways), file contents, load time (2 frames unless said), camera, sound, drawing, the inside of
the grotto (Link drops in through the real hole and the real "back to where you came from" exit is called at once).

Checked on 25 December 2026, all from `results/run.txt` (loose heart piece / key / stray fairy picked up by Link himself):

| run | copies | counted |
|---|---|---|
| `control`: straight through | 1 | 1 / 1 / 1 |
| `repair`: sideways out, front in | 1 | 1 / 1 / 1 |
| `grotto 0` | 2 | 2 / 2 / 2 |
| `grotto 3`: three more steps in and out | 5 | 5 / 5 / 5 |
| `around 0`: back beside the hall | 2 | 2 / 2 / 2 |
| `transparent`, `twohalls`: the first room itself | 2 | 2 / 2 / 2 |

The chest in the same room gives its heart piece once in every run, however many copies of it there are.
Not done: sliding doors next to a hall, falling into a void while a room loads (both only read), any real room, any console or emulator.
