# Headless N64 emulators for the glitch hunt

Runs a Nintendo 64 program without window, sound or speed limit, frame by frame, with full access to its memory:
press buttons, read what happened, jump back to a savestate, try again, on several cores at once.

**Since 25 December 2026 it also runs the real game**, from the owner's own US file: see `../real/README.md`. The text below
was written before that. Everything marked "proven" in it was proven with a tiny test program written for this project
("the homebrew ROM"), partly with made-up game memory placed in it (`standin.py`).

## The one command

    ./run_rom_checks.sh /path/to/your/rom

The file must be your own copy of the US version for Nintendo 64, `.z64`, `.v64` or `.n64`, original (md5
`2a0a8acb61538235bc1094d297fb6556`) or decompressed (md5 `f46493eaa0628827dbd6ad3ecd8d65d6`), kept anywhere outside
this repository. It is only read, never copied. The command says in plain words what it does:

| step | what happens | if it goes wrong |
|---|---|---|
| 1 | is it the right file? any byte order, checked by checksum | says what the file is instead and which checksum is needed; exit 3 (4: the file lies inside the repository) |
| 2 | builds the emulator if it is not there (a minute or two, needs GitHub) | shows the end of the build messages; exit 5 |
| 3 | starts the game, measures speed and savestate times, checks that 3,000 frames repeat byte for byte | exit 5 |
| 4 | plays from power-on into the game: title screen, new file "A", opening, until the stick really moves Link | says where it got stuck, keeps a savestate of that moment, says how to go on; exit 6 |
| 5 | runs `../search/selfcheck.py` on the live memory (17 checks) | names the failed checks; exit 7 if the vital ones fail |
| 6 | runs every runnable lead in `../../leads/`, lists what the others still lack, then 2 minutes of the explorer | a lead that is "not confirmed" is a normal answer; exit 0 |

Savestates and results go to `/home/user/ext/glitch-hunt-emu/runs/game/` (`--run-dir` changes it; inside the repository
is refused, because savestates contain game memory). `--state FILE` starts from your own savestate instead of step 4.
Rehearsal without the game, less than a minute: `./run_rom_checks.sh --homebrew`

## Measured speed

24 December 2026, Xeon 2.1 GHz, 4 cores, **homebrew ROM: far lighter than a commercial game, which will be slower.**
Other agents kept the machine busy (load about 7 on 4 cores), so there are two columns: what the clock showed, and
frames per second of processor time, which is what one free core delivers. `results/speed_homebrew.json`

| | frames per CPU second | on the clock, busy machine |
|---|---|---|
| recompiler core (`cpu=2`, the default, recommended) | 2,262 | 1,951 |
| cached interpreter (`cpu=1`) | 764 | 536 |
| pure interpreter (`cpu=0`) | 371 | 294 |
| fleet of 1 emulator, with savestate loads and results | 2,086 | 1,558 |
| fleet of 2 | 2,102 per core | 2,078 together |
| fleet of 4 | 2,070 per core | 2,227 together |
| explorer loop (snapshot and all checks after every frame) | 642 | 510 |

- A console shows 60 frames per second.
- Four emulators cost each other nothing (2,070 against 2,086 per core), so four free cores should give about four
  times the speed of one. That is a projection: the machine was never free, and 2,227 is what was seen.
- Hunting is limited by the checks, not the emulator: in the explorer only 41 % of the time is emulation.
- Savestate (17.1 MB): 2.2 ms to save and 3.0 ms to load in memory; 70 ms and 44 ms as a file.

With the game: `python3 measure.py --rom ROM --state .../runs/game/in_game.ghs --json FILE`

## What is proven, with the homebrew ROM only

- **It repeats exactly.** Same ROM, savestate and input give identical memory (SHA-256 of all 8 MB, and of the complete
  machine state) over 3,000 frames: in one process, in separate processes, from power-on, with a save and load half way,
  and frame by frame. Holds for all three CPU cores, which also agree with each other, on two test ROMs; one changed
  stick bit does change the result. `test_determinism.py`, `results/determinism_all_cpus.json`
- **Input, memory, savestates, crash and hang detection, reset button, power switch, paks, fleet:** 39 checks,
  `test_plumbing.py`
- **Movie files:** `.m64` and `.bk2` are read and written, byte for byte the same after a round trip, with start type,
  controller flags and frame counts: 29 checks, `test_movies.py`. The formats were checked against the source code of
  Mupen64-rr and BizHawk. No published movie has been opened.
- **Replay log:** scene, entrance, position and health come out right, compared with a separate calculation from the
  movie file; one missing input shows from the next line on: 14 checks, `test_replay.py` (made-up memory)
- **The one command:** all byte orders, ten kinds of wrong file, and all six steps in rehearsal, where a planted
  "glitch" is confirmed through real emulated frames: 25 checks, `test_rom_checks.py`
- **The way into the game (step 4)** has only been tried on a scripted copy of the menus made from the decompilation:
  6 checks, `test_gameplay.py`. This is the step most likely to need a correction with the real game.

Two faults found and fixed on the way: a second emulator in one process started with leftovers of the first one's
sound state (so it did not repeat exactly), and it was reported as crashed if the first one had crashed.

## The pieces

| file | what it is for |
|---|---|
| `build.sh` | builds everything into `/home/user/ext/glitch-hunt-emu` from fixed versions of mupen64plus (GitHub) plus our patches |
| `emu.py` | one emulator: `run`, `read_*`, `write_*`, `save_state`, `load_state`, `reset`, `health`. One at a time per process |
| `fleet.py` | many emulators fed from a job queue; `python3 fleet.py --rom ROM --bench` |
| `movies.py` | movie files; `python3 movies.py info FILE` |
| `replay.py` | replays a movie from power-on, one line every 600 frames: `python3 replay.py --rom ROM --movie FILE` |
| `run_rom_checks.sh`, `rom_checks.py`, `rom_id.py`, `gameplay.py` | the one command and its steps |
| `measure.py` | the speed table |
| `standin.py`, `testrom/` | pretend game memory; the homebrew ROM (its source is ours, no game data) |
| `host/`, `patches/` | the C parts: input, null renderer, and the hooks added to mupen64plus |

All tests: `for t in plumbing movies replay gameplay rom_checks determinism; do python3 test_$t.py; done`

## Runnable leads

Step 6 runs a lead when its JSON file has these three parts (the format of `../search/explore.py`, `confirm_lead`):

    {"name": "...", "start_state": "/path/outside/the/repo.ghs" or null (= where step 4 ended),
     "inputs": [["A", 0, 60, 480], ["", 0, 0, 30]],            buttons, stick x, stick y, video frames
     "confirm": [{"field": "save.save.day", "op": ">", "value": 3}, {"oracle": "out_of_bounds"}]}

Today **no lead has them**: the `*.plan.json` files are instructions for people, and each still needs a savestate at its
starting place, an exact button script and machine-readable conditions. Mind the unit: those plans count game updates
(20 per second), scripts here count video frames (60 per second), so 160 updates are 480 frames in normal play.

## Not done, and limits

- Everything that needs the game: speed, step 4, the 17 memory checks, real movies, any lead.
- **A published movie will probably not stay in sync.** The game seeds its random numbers from the console's clock at
  every scene load (`Play_Init`, `z_play.c`), and this emulator takes different times over loading and drawing than the
  one the movie was made on. Movies recorded with this emulator replay exactly (proven on the homebrew ROM).
- Nothing is drawn. Glitches that depend on drawing time (lag) or on what the picture chip writes back to memory cannot
  be trusted here; the null renderer reports every picture as finished at once.
- A `.bk2` movie starts counting frames slightly earlier than this emulator; `replay.py` corrects by one frame, which is
  an assumption (`--shift` changes it). Movies that start from a savestate are refused.
- The explorer keeps a 17 MB savestate per place it finds; the command stops it at 120 places (about 2 GB).
