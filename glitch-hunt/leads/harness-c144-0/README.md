# Harness for lead c144-0 (Beamos killed during a hookshot pull)

Runs the game's own code natively to compare a normal pull with one where the Beamos is blown up part-way. Write-up: `../c144-0.md`.

- `build.sh [MM_DIR] [BUILD_DIR]`: builds `build/c144` (git-ignored). Needs gcc with 32-bit support, python3 and the decomp.
- `harness.c`: synthetic room, frame driver, scenarios. `host.c`: plain-C helpers.
- `tools/gen_assets.py`: stand-ins for headers that need a ROM. `tools/gen_stubs.py`: stand-ins for functions not built; each counts
  its calls (`stubs=1` prints them).
- `tools/scan.py NAME`: tables for timing, dist, hookpoint, head, hand, ledge, ceiling, chu, pad.
- `results.txt`: output of all scans on 2026-12-24.

Options: `kind` (0 none, 1 bomb, 2 Bombchu), `dist`, `aim`, `headH`, `shoot`, `ledge`, `ledgeZ`, `ceil`, `above`, `stick`, `seed`, `v=1` (frame by
frame), `pad=1` with `fB fA fC fC2` (button presses only).

Verified: normal pull ends at 29.2 units, with the Beamos blown up 139.7 to 189.2 (hook on the head, 700 units away).
Not done: real room, real skeleton, lock-on, first-person aim, ROM or console run.
