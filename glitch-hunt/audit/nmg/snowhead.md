# Snowhead Temple (from Lullaby Skip on): what was tried

Result: **no new time save that works.** The arrow + bottle idea is dead for the icy door and for Goht. Reasons and numbers below.
Labels: [seen] = played in the real game (N64 US, emulator). [code] = read in the source / computed from the game file. [guess] = argued only.
1 update = 1/20 s. Test scripts: /tmp/claude-0/s/758334020455/scratchpad/nmg/work/snow/ (t3, t8, t9, t10, t11, t12, fuzz).

## What Goht's room costs now [seen, one run, buttons only, room entered by the game's own loader]
| From entering the room | Updates |
|---|---|
| Control back after the entrance scene | 125 |
| First press at which stick then C-up gives Tatl's text | 725 (600 after control) |
| Text closed, swap stored | about 755 |
| Lit arrow frees Goht | 780 (39 s) |
| Control back after his wake-up scene | 1080 (scene 300 = 15 s) |
| Fight, floor: 15 arrows, one hit per 16 updates | about 225 [code] |
Most that a swap without Tatl could save here: 600 updates = 30 s, minus the work done in the wait (arrows, magic, damage). [guess] 15 to 25 s.

## Icy door, from just past the block (0, 1225) with a stored swap written in [seen, one run]
Last stick press -> melted 61, scene over 84, standing at the door 160 (plain running, no rolls).

## Ideas
| Idea | Outcome |
|---|---|
| Arrow + fish / bugs / spring water on Goht's ice | No. He does keep reading the dead arrow's memory [seen], but he wants exactly 0x00000800. He got fish 0C03FB9C, bugs AE20034C, cold spring water 00000000 (an earlier torch test read AFB20034). Fairy left 00000020 in place. Bottle one update earlier or later: he never kept the hit. |
| Same on the icy door | No. FISH, BUG, SPRING_WATER, HOT_SPRING_WATER, bottle on updates 1 to 5, and arrow alone: never melted [seen]. The door's melt check ignores any hit without the fire bit [code]. |
| Any bottle content that could write 0x800 | None of the overlays (fish, bugs, fairy, spring water, princess, seahorse, egg, arrow) holds that word [code]. Left over: a creature's facing angle of exactly 0x0800 landing on the right spot. Not practical. |
| Kill Goht in one hit by the same trick | No. He reads the damage from the attacker's memory, but the bottle freeze first wipes the effect number, and then the hit counts as harmless [code]. |
| Action swap from being frozen by the ice | No. The freeze finishes the item change, so Link simply holds the stick [code]. |
| Action swap from ocarina, bottle, mask, bomb pressed during the stick pull | No. Presses are ignored until the stick is out [seen, 12 + 9 timings with the ocarina]. |
| Any action swap in Goht's room without text | None in 2886 random button tries over 10 item sets [seen]. The code leaves three ways: Link is in a conversation, Link is swimming, or the stick count is 0 when the pull ends. Only the first exists there, and only Tatl can talk. |
| Carry Tatl's text into the room | The timer goes back to 0 at every load if below 3000, and the text needs 600 to 3000. Only exactly 3000 passes both; it would then last one update. Useless [code]. |
| "Goht's intro seen" flag from elsewhere | Only Goht sets it, and it is wiped on loading any scene that is not a dungeon or boss room [code]. |
| Skip the icy door through the bridge room | Slower. Reaching that room took 105 updates from (0, 1225) [seen]; what is left is about 1500 units at about 8 per update, roughly 180 updates [guess]. Straight on is about 200 to the central room. |
| Shoot the icy door over the block | Not with a swap shot from the hip: it flies level and hit the icicles from all four spots before the block where it could be shot [seen]. First-person aim not tried. |
| Open the icy door through the ice | No. Link gets about 27 units in, 46 or more are needed [code]. |
| Faster Goht kill with runner items | Arrows, bombs, chus all do 2, and he cannot be hit again for 15 updates. Stick jump slash does 4 but only while he is down, and breaks a stick each time [code]. Needs about 7 sticks. |

## Not covered
Remote hookshot jump, scarecrow skip, boss key skip, remains escape and Lullaby Skip: pages read only, nothing run. No verdict on them.
Milk: the jump needs the "remote hookshot" state, which comes from drinking full milk. Great Bay Temple uses full milk again, so dropping it here would not drop the trip to buy it [route text].
What else in the temple reacts to arrow + bottle (pillars, switches, Wizrobe, Eeno): not run.
My own arrow loop for the fight never hit him, so the fight number is from the code only.

## Best ideas left
1. First-person aim over the block with a lit arrow, so the swap need not survive the block clip. Reliability more than time.
2. Remote hookshot jump: whether another way to the same state is quicker than drinking.
