> **CORRECTION, being rewritten:** step 3 below is wrong. Dying never asks whether to continue: Link just restarts on the moon. No way back to the title is known. Do not try this on a console.

# Masks given away on the moon count in the next file too

Status, 24 Dec 2026: seen in the game's own save, load, title and moon-child code, run natively on a PC. Not tried on a ROM or a console.
Reader's find c048-1.

## Short version

Give all 20 masks to the moon children in one file, die, and choose not to continue. Without resetting the console, open a second file and go to
the moon. The game still thinks 20 masks were given, so the child in Majora's Mask hands over the Fierce Deity's Mask, even if that file owns no masks.

## What to try

You need:

- **File A** on the moon with all 20 masks: every mask except Deku, Goron, Zora and Fierce Deity.
- **File B** that can reach the moon without playing the Song of Time: four boss remains and the Oath to Order. Quickest is an owl save on the
  last night, close to the Clock Tower.

1. In file A, give all 20 masks. The four children at the tree take 1, 2, 3 and 4, and each takes the same number again at the end of his maze.
2. Do not play the Song of Time and do not reset.
3. Die, with no fairy in a bottle. Answer **No** when the game asks whether to continue. It goes to the title. File A loses what it had not saved.
4. Press Start and open file B. **Do not play the Song of Time in it.**
5. Go to the moon and talk to the child in Majora's Mask as human Link. The four children at the tree should be gone, because they count as paid.

**What you should see:** he offers to play, and gives file B the Fierce Deity's Mask.

**Keeping it:** finish the game with file B. The Song of Time takes the mask away again, as it does normally.

**A quick test first.** One mask is enough to see the carry-over. In file A, give one mask to the child who takes one, die in his maze and answer No.
Open a second file that owns the same mask: it should be missing from its mask screen until you play the Song of Time or reset.

## What makes it fail

- **A console reset or power-off** in between: the count went back to 0.
- **A Song of Time** in file B before the talk: also 0.
- **19 masks instead of 20:** no mask, the normal fight starts.
- **Talking to him in another form.** He only asks for human Link (from reading).

An owl save and reload of file B does no harm: the count was still 20.

## What the native run showed

File B owned no masks in any of these.

| File A gave | Then | File B is told | Fierce Deity's Mask |
|---|---|---|---|
| 20 | title without reset | 20 given | yes, in the inventory |
| 20 | title without reset, file B owl-saves and reloads | 20 given | yes |
| 20 | console reset | 0 given | no |
| 20 | title without reset, Song of Time in file B | 0 given | no |
| 19 | title without reset | 19 given | no |
| 10 or 1 | title without reset | 10 or 1 given | no |

- The first four rows gave the same answer from a Song of Time save and from an owl save.
- After the mask was given: a Song of Time removed it. The game's own ending save kept it, and it was still there after a reset.
- With fewer masks given, the children already paid in file A counted as paid in file B, so file B could not enter those mazes.

## Code trace

All in `src/`. "js" is `overlays/actors/ovl_En_Js/z_en_js.c`, "sram" is `code/z_sram_NES.c`.

1. `EnJs_TakeMask` sets bits in `gSaveContext.masksGivenOnMoon` (offset 0x48CA), js:378-407. The masks themselves stay in the inventory.
2. That offset lies past both save formats (0x100C and 0x3CA0 bytes), so no load ever overwrites it.
3. Answering No goes straight to `TitleSetup_Init` (`overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c`:3421-3423). The title set-up only
   rebuilds the saved part (`overlays/gamestates/ovl_opening/z_opening.c`:21).
4. `FileSelect_LoadGame` and `Sram_OpenSave` do not mention the field. Only two places clear it: the boot code (`code/title_setup.c`:57) and
   `Sram_SaveEndOfCycle` (sram:478-480).
5. The Majora child only checks that count: 20 or more leads to the mask (js:880, 1011-1018, 913). He never looks at the inventory.
6. The tree children remove themselves if their second payment was made (js:127-129).
7. The mask screen hides given masks (`overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_mask.c`:158, 225, 379).
8. The ending clears the "take the mask back" flag before saving, so the mask stays (sram:1903). The Song of Time does not (sram:482).

## How sure this is

- **Known already?** Not in our catalogue of about 300 glitches. The nearest is "Teleport Epona (two files)", which carries other data between files.
  I did not search the web for it.
- **Not run:** dying, the continue question, the title demo and the mask screen. These are from reading. No code in the title demo's path writes the field.
- **Stand-ins:** text boxes were answered automatically, and the masks were handed over by calling the game's own `EnJs_TakeMask`.
- **Rerun:** `machine/native-warps/build/b_cross` after `build.sh`; output in `machine/native-warps/results/cross_file_run.txt`, lines starting with MOON.
