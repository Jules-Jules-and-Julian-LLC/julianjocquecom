# Shop gap with a live fish or bugs

Runs the game's own code on a PC to see how long Link stays free between the shopkeeper's last text box and the payment, and what he can do.
Leads c105-0 and c035-0. Write-up: `../shop-gap-bugs.md`.

    ./build.sh          # needs gcc -m32 and the decompilation at /home/user/zeldaret/mm (read only)
    ./run_all.sh        # rewrites results/
    ./build/shopgap who=1 thing=1 act=1 delay=20     # one run, told frame by frame

`who` 0 Kotake, 1 Curiosity Shop. `thing` 0 none, 1 fish, 2 bugs. `act` 0 nothing, 1 the emptied fish bottle's C button, 2 START and move the
sold bottle to the empty C button, 3 START and put beans on the held button, 4 walk away, 7 B. `delay` = free frames before Link acts.
`seed`, `box` (length of a text box), `hand` (how far in front the fish drops, minus 5), `v=2` lists the stand-ins that were called.

- **Real, unmodified files:** z_player.c, z_en_trt.c, z_en_fsn.c, z_en_fish.c, z_en_mushi2.c, z_actor.c, z_player_lib.c, z_eventmgr.c (cutscene
  manager), collision, z_kaleido_setup.c, z_kaleido_item.c (cursor and equip code). Copied word for word by the build script: Message_GetState,
  Message_ShouldAdvance, Message_CloseTextbox, Inventory_UpdateBottleItem, Inventory_GetBtnBItem, Play_InCsMode.
- **Made up:** the room (flat floor, one counter), the camera scenes, the shopkeepers' places, how long a text box takes, Kotake's animation
  lengths, where Link's hand is when he pours, and the pause menu's opening and closing (skipped).
- Link is driven by stick and buttons only, from pouring the bottle to the payment. Each run is its own process with its own random seed.
- Results: `0` single runs, `1` how long Link is free, `2` talk speed and distance, `3` what Link does with the time, `4` the leftover button of
  c035-0, `5` the one-frame version without an animal.
- "failed" in the tables means the talk never began, because this rig's simple walking left Link outside the talk spot. It says nothing about the trick.
- Pipeline copied from `../harness-stale-cursor/window`. That rig reported the "closing" state on every closing frame, so it put the free frame
  at +4. With the real Message_GetState it is +6. Its other results stand.
