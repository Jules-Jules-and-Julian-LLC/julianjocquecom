# Actor-heap simulator and stale-pointer search (Majora's Mask, N64 US)

## Quick use: "what lands in the hole?"

    cd machine/heap && ./build.sh
    build/holes data/scenes/observatory.txt 0 --size 264 --to 1

Answers: in this scene, standing in room 0, a block of 0x264 bytes was just freed (a Fire Arrow's flame; Ice and Light
Arrow use `--size 164`). Link then walks into room 1. Which new actor starts exactly on the freed address, and in what
share of the heap states a player can plausibly be in?

| Option | Meaning |
|---|---|
| `--size X` | size in hex of the freed block |
| `--before Y` | block that was allocated just before it and is still alive (default 278 = the arrow itself; `0` = none) |
| `--to R`, `--drop`, `--bomb`, `--explode`, `--hook`, `--spawners`, `--spawn ID` | what happens after the block is freed, in the order given; results are printed after each event |
| `--max N` | length of the histories tried before the shot, in player actions (default 3; 4 is still quick) |
| `--start r,r` | rooms the scene may have been entered in (default: any) |
| `--dump`, `--tsv` | show one example heap; machine-readable output |

`EXACTLY` means the new actor's address equals the freed one, so code that still holds the old pointer acts on the new
actor. `overlaps` means the old pointer lands in the middle of something else.

Scenes available (`data/scenes/`): deku_palace, observatory, beneath_graveyard, graveyard_night1. Their room lists are
transcribed by hand from a community tool (Project Oceanside), not read from a game. Other scenes need a room list in the
same text format.

(work in progress: the rest of this file is being written)
