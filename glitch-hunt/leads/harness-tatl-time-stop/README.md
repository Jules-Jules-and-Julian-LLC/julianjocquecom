# Harness for lead c070-0 (Tatl's "stop and listen" spots crossed in the air stop the clock)

Runs the game's own code on a PC in a **made-up room**. Write-up: `../tatl-time-stop.md`.

- `./build.sh [MM_DIR]`: builds `build/tatl` (git-ignored). Needs gcc with 32-bit support, python3 and the decompilation, which is only read.
- `./build/tatl TEST`, TEST one of `moves sweep spin demo clock refused zero leave ends epona hookshot glide`, or `all`.
- `tatl.c`: room, frame driver, tests. `glue.c`, `sim.c`: stand-ins. `tools/`: makes stand-ins for missing assets and functions.
- `results/*.txt`: saved output, 25 Dec 2026.

**Real, unchanged:** Link, Elf_Msg, Elf_Msg3, Elf_Msg4 with Elf_Msg5, Tatl (En_Elf), Epona, hookshot tip, wooden door, actor code, collision,
cutscene manager, the clock function, health, item check, void-out requests, pause start-up.

**Made up:** floor, ledge, pit, water, hookable wall, exit strip, every zone's size, the scene's cutscene list (11 entries), all animation
data (right lengths where known, blank poses), the text box, the camera, the villager, Epona's skeleton. Hand height and hookshot aim are set
by hand. The Deku glide starts from a push of wind given by the harness, not from a flower.

For moves with a run-up the spot is placed when the run-up ends, so 'starting distance' is the distance to its edge when A is pressed.

**The control** is the same zone, same size, same buttons, with the sign of one number (rot.x) turned round. That is the kind of zone that
does not start a scene.

Main numbers: sidehop over a 32 wide zone 40 of 60 starting distances; Deku spin through 80 wide 60 of 60, 120 wide 58 of 60, 160 wide 18 of 60;
control always 0. Clock after a minute: 0 steps against 3600.

Not done: a real room, a real zone, the text drawn on screen, music, a ROM or a console.
