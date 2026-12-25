# Open goal: reach a late place early with a wrong warp

Status, 25 Dec 2026: **no new wrong warp that a player can use.** Partly run in the game's own code on a PC, partly read. Nothing was tried on a ROM or a console.
Full results: `machine/native-warps/findings.md`.

## What we hoped for

Some scene changes carry a hidden number. The game adds 1 to 16 to the next destination and never checks whether that place exists
(`z_play.c:2211-2226`, `z_scene_table.c:2686-2692`). The right exit with the right number lands somewhere else entirely:

| Leaving | with +6 loads |
|---|---|
| Mayor's Residence (first spot) | Majora's Lair |
| Astral Observatory (first spot) | the Deku trial on the moon |
| Tourist Information (first two spots) | Stone Tower |

These come from a model of the whole table. It gives the already known Mayor's Residence case correctly.

## Why it does not work out

- The number and the exit must meet in **one single frame**. Earlier, the number's own scene change wins. Later, the area is already gone.
- Every line of the game that sets such a number was checked against everything that can change the destination at that moment. Almost always Link is held still.
- What is left adds 4 at most, and not near those exits:

| Moment | Adds | Lands on |
|---|---|---|
| Owl save while an exit is under way | 1 | another spot or version of the same area, or a crash. Known |
| Romani Ranch, night 1: an alien reaches the barn while Link leaves | 4 | another spot of Milk Road. Known, no gain |
| Goron Racetrack: a racer has crossed the line and Link leaves | 1 | the next spot of Twin Islands. Not in our catalogue, no gain |

- Dying on a blue warp was the last open idea. It is ruled out: the warp does not take a dying Link, and once it holds him he cannot start to die.

## What would change this

- Any way to walk through an exit **while one of the big numbers is pending**. The Song of Time carries +8 and Romani's "describe them" scene +6, but Link is held in both.
- The game file. It holds the scripts of the scenes, and one of them may set a number at a moment when Link is free.
