# Open goal: early items and late places (after the first cycle)

Status: DRAFT, being filled in. Source read: /home/user/zeldaret/mm (US, commit c632c7af). No ROM, nothing run in a game.

Working result so far: the entrance number that Play_Init loads is `save.entrance + ((nextCutsceneIndex & 0xF) + 1)`
with no bounds check (src/code/z_play.c:2211-2226, src/code/z_scene_table.c:2686-2692), so any path that changes the
entrance after the index was set, or sets the index after the entrance was committed, lands k entries further on.
A layout model of the whole table (k = 1..16 for every entrance) reproduces the known Mayor's Residence + 6 = Majora's Lair.
