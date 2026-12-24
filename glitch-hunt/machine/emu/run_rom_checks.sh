#!/usr/bin/env bash
# The one command for the day the game file is there:
#
#     ./run_rom_checks.sh /path/to/your/rom
#
# It checks that the file is the US version of Majora's Mask, builds the emulator if needed, starts the game,
# gets to the point where Link can walk, checks the game's memory with ../search/selfcheck.py and starts the
# lead tests. The ROM is only read, never copied. Rehearsal without the game:  ./run_rom_checks.sh --homebrew
# Options and exit codes: ./run_rom_checks.sh --help
exec python3 "$(cd "$(dirname "$0")" && pwd)/rom_checks.py" "$@"
