# machine/real: trying the finds in the real game

`lab.py` runs your own US Majora's Mask file without a window (about 40 times real speed), puts Link anywhere with any items, and then
plays with controller buttons. Setting up a scene writes memory. The glitch itself must be done with buttons (`play`, `go`, `walk_to`, `wait`),
always next to a control run where the trick is left out. The game file and savestates never go into this repository.

    MM_ROM=/path/to/your/game.z64 python3 play_milk_bar_door.py

Results are in `results/`, one JSON per find: `{"find", "works": true|false|"partly", "what_happened", "control", "setup_by_memory", "buttons", "differs_from_writeup"}`.
