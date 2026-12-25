# Masks given away on the moon count in the next file, but no player can get there (c048-1)

Status, 25 Dec 2026: the carry-over was seen in the game's own code run on a PC. The way to use it that this page first gave ("die and answer No") is
wrong, and no other is known. **Do not spend console time on it.**

The game counts the masks you give to the moon children in a piece of memory that no save file covers. If you could get from the moon back to
the file select screen without a reset, the next file would start with that count, and with 20 masks the child in Majora's Mask would hand
over the Fierce Deity's Mask, even to a file that owns no masks. The missing part is the way from the moon to file select.

Commands: `cd machine/native-warps && ./build.sh && ./run.sh`. Lines starting with `MOON` in `results/cross_file_run.txt`, `DEATH` in `results/death_run.txt`.

---

### Short answers
- **Dying never asks whether to continue.** Run natively, 8 deaths (the moon, Majora's room, a moon trial and South Clock Town): Link starts again in the
  same place every time and the menu with the question never opens. The question is still in the game's code, but nothing leads to it.
- **An owl save** does go back to the title without a reset, but there is no statue on the moon, and the only way back to one is the Song of Time,
  which puts the count back to 0 (run).
- **A console reset** also puts it back to 0 (run).
- The only other scene changes to the title or file select in the code are the start-up logo and the title screen itself (read).

### Try it
Nothing to try.

### What the native run showed
File B owned no masks in any of these. "Straight" means the title was reached without a reset, which the test did by itself, not through a player action.

| File A gave | Then | File B is told | Fierce Deity's Mask |
|---|---|---|---|
| 20 | straight to file B | 20 given | yes, in the inventory |
| 20 | straight, file B owl-saves and reloads | 20 given | yes |
| 20 | console reset | 0 given | no |
| 20 | straight, Song of Time in file B | 0 given | no |
| 19 | straight | 19 given | no |
| 10 or 1 | straight | 10 or 1 given | no |

Once given, the mask was removed by a Song of Time and kept by the game's own ending save.

### Code trace
All in `src/`. "js" is `overlays/actors/ovl_En_Js/z_en_js.c`, "sram" is `code/z_sram_NES.c`.
1. `EnJs_TakeMask` sets bits in `gSaveContext.masksGivenOnMoon` (offset 0x48CA), js:378-407. That lies past both save formats (0x100C and 0x3CA0 bytes).
2. Only the boot code (`code/title_setup.c`:57) and `Sram_SaveEndOfCycle` (sram:478-480) clear it. Loading a file does not.
3. The child in Majora's Mask only checks that 20 were counted (js:880, 1011-1018, 913). He never looks at the inventory.
4. Death: `GameOver_Update` (`code/z_game_over.c`) reloads the area through `func_80169F78` (`code/z_play.c`:1931). The branch that answers No goes to the title
   (`overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c`:3421-3423), but no line in the game sets the menu states that lead there.

### Limits
- Known already? Not in our catalogue of about 300 glitches; the web was not searched for it.
- Stand-ins in the run: text boxes were answered automatically and the masks were handed over by calling `EnJs_TakeMask` directly.

Numbers: `machine/native-warps/results/cross_file_run.txt` and `death_run.txt`.
Run it again: `cd machine/native-warps && ./build.sh && ./run.sh` (about 2 minutes, one core).
