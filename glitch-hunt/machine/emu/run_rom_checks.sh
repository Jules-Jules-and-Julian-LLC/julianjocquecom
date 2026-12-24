#!/usr/bin/env bash
# First-contact checks for a ROM, e.g. the day the real Majora's Mask (US) image arrives:
#   ./run_rom_checks.sh /path/to/rom.z64 [frames=2000] [cpu=2]
# Boots it headless, runs <frames> frames, saves a state, runs <frames> more with scripted input,
# reloads the state (same process and a fresh process), re-runs and compares SHA-256 of all RAM,
# prints frames per second and savestate timings. Exit code 0 = deterministic.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
if [ $# -lt 1 ]; then echo "usage: $0 <rom> [frames] [cpu: 0 pure interp, 1 cached interp, 2 dynarec]"; exit 2; fi
ROM="$1"; FRAMES="${2:-2000}"; CPU="${3:-2}"
[ -f "$ROM" ] || { echo "no such file: $ROM"; exit 2; }
LIBDIR="${GH_EMU_LIBDIR:-/home/user/ext/glitch-hunt-emu}"
if [ ! -f "$LIBDIR/libmupen64plus.so.2" ] || [ ! -f "$LIBDIR/libm64host.so" ]; then
  echo "native libraries missing in $LIBDIR - building"; "$HERE/build.sh"
fi
exec python3 "$HERE/rom_checks.py" "$ROM" --frames "$FRAMES" --cpu "$CPU"
