# harness-boss-and-spider

Two leads run with the game's own code on a PC, no game file, nothing on a console: c114-0 (Igos du Ikana's guards) and c135-0 (the cursed man of
the Swamp Spider House). The write-up is `../boss-and-spider.md`.

    ../../machine/sandbox/build.sh   # once, if machine/sandbox/build/o is missing (only read from here)
    ./build.sh                       # a few seconds, one core; needs gcc-multilib and python3
    ./run_all.sh                     # about 15 seconds; writes results-*.txt
    ./build/rig trace 1              # one fight, move by move;  `strace 30`: one walk up to the cursed man;  `pound`, `nut`: single moves

| File | What it is |
|---|---|
| `rig.c` | room, Link's set-up, one frame, and what the drawing pass would have written |
| `knights.inc`, `spider.inc` | the tests |
| `tools_assets.py` | stand-in animations; their lengths are estimated from the public address list |
| `results-guards.txt`, `results-spider.txt`, `results-walls.txt` | saved output |

**Real, unchanged:** z_player.c, z_actor.c, z_collision_check.c, z_bgcheck.c, z_en_knight.c (Igos and both guards), z_en_ssh.c, z_en_arrow.c and
z_en_m_fire1.c (Deku Nut and its flash, arrows), z_en_m_thunder.c (spin wave).

**Stand-ins:** flat made-up rooms; camera; magic meter always full; health only counted; curtains are a flag; Fire Arrow glow does nothing.
Taken from drawn models in the game and set by hand here: the guards' body, shield and sword spheres, Link's blade (45 units, level slash), hand,
head and feet, arrow height 40. Guard animation lengths are estimates; the test was repeated at half and double length.
Forms other than Goron cannot pound, so for them the test sets the same one flag the pound sets, once per 156 frames.

**Not done:** the real rooms, the curtain scene itself, the Mirror Shield finish, Zora fins, any console or emulator run.
