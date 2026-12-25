# File 2's uncounted rupees are paid into file 1

Status, 25 Dec 2026: **works in the real game** (US version, in an emulator, played with buttons only). Not tried on a console.
Reader's find c048-2; the same leak turned up separately in `machine/native-warps` (finding B-1).

## In the real game

| Run | File 2 at the owl save | Brand-new file 1 |
|---|---|---|
| Save while counting | 389 shown, 111 still to count | **99 rupees** |
| Save while counting, then RESET | the same | **99 rupees** |
| Control: wait until the counter stops, then save | 500 shown | 0 rupees |

- File 2 took out 500 rupees at the bank, ran to South Clock Town and saved. File 1 was made in the menu right after.
- **File 2 loses nothing.** Opened afterwards, it still counts up to its own 500.
- **The Adult's Wallet is too small for this route.** Of its 200 rupees only 13 were left to count at the gate of West Clock Town, with the way to the
  statue and the save still ahead (8 seconds in this run; 13 rupees last under 1). Use the Giant's Wallet.
- A file 1 with a Song of Time save got 114, and 114 again after another reset. The wrong way round (slot 1 to slot 2) gave 0.
- **Written into memory:** file 2's items, wallet, bank balance, time of day and the walk to the bank. All the rest is buttons, the menus included.
- **Rerun:** `machine/real/play_new-file-rupees.py`; details in `machine/real/results/new-file-rupees.json`.

## Short version

When Link gains rupees, the counter climbs by one per frame and the rest waits in a hidden "still to count" number.
Save file 2 at an owl statue while it is still climbing, then open file 1. File 1 gets the rest, even if it is a brand-new file.
It works again after every trip to file select, console reset included, until you open file 2.

## What to try

You need a US or European copy (the code only offers owl saves from the US version on) and these two files:

- **File 2**, in the second slot: 500 or more rupees in the bank, the **Giant's Wallet**, and an empty wallet.
- **File 1**, in the first slot: either empty, or a file whose last save was the Song of Time.
- **The owl statue** in South Clock Town already awake in file 2 (struck once with the sword, in any earlier cycle).

1. In file 2, withdraw 500 rupees. They take 25 seconds to count. (200 take 10 seconds, which is too short for this way.)
2. Go straight to the owl statue in South Clock Town. The counter keeps climbing in text boxes, in menus and through doors.
3. Save while it is still climbing. Saving is the second answer, so move the cursor down first. The moment you confirm is what counts.
4. You are back at the title. Press Start. **Do not open file 2.**
5. Create a new file in slot 1 and open it, or open the file that is there.

**What you should see:** file 1's rupees climb by themselves. A new file ends up with what was left to count, at most 99, because of
its small wallet. The counting runs during the opening scenes, so look at the number when the display first appears.

**To try it with less:** any big gain close to a statue will do. After 100 rupees you have 5 seconds, after 50 only 2.5.

## What makes it fail

- **You were too late.** The counter had stopped.
- **File 2's wallet filled up.** The game throws the rest away.
- **The files are the wrong way round.** It only goes from slot 2 to slot 1. File 1 to file 2 gave nothing in all 8 runs, also with slot 2 empty.
- **File 1 has its own owl save.** It then loads its own numbers. Opening it uses that owl save up, so the next try works.
- **You opened file 2.** That erases its owl save, and the leak with it.

## What the native run showed

File 2 gets 200 rupees and saves 60 frames (3 seconds) later, with 140 still to count.

| Opened next, in slot 1 | Without a reset | After a console reset |
|---|---|---|
| New file | 99 rupees | 99 rupees |
| File with a Song of Time save | 140 | 140 |
| First-cycle file that had 20 | 160 | 160 |
| File with its own owl save, which had 20 | 20 (140 on the next try) | 20 (140 on the next try) |

- **Time you have:** a new file still got all 99 when 200 rupees were saved within 100 frames (5 s), and 500 within 400 frames (20 s).
- **Money loop:** 400 left in file 2, file 1 with the Adult's Wallet. Open file 1, bank the rupees, play the Song of Time, reset, repeat.
  The bank went 200, 400, 600, 800, 1000 in five rounds. File 2 still got its own 400 afterwards. The deposit itself was copied by hand
  from the banker's code; everything else was the real code.
- **Counter going down:** if file 2 saves while it is still paying, file 1 pays the rest. New files and Song of Time files have 0 rupees, so
  nothing happens. A first-cycle file with 90 went to 55 (35 left to pay) and to 0 (150 left to pay).

## Code trace

All in `src/`. "sram" is `code/z_sram_NES.c`, "param" is `code/z_parameter.c`.

1. `Rupees_ChangeBy` adds to `gSaveContext.rupeeAccumulator` (offset 0x1018), param:3431.
2. `Interface_Update` moves one rupee per frame, param:6954-6981. `Play_UpdateMain` calls it every frame, paused or not (`code/z_play.c`:1026).
3. An owl save writes the first 0x3CA0 bytes, counter included (`code/z_message.c`:6046-6058).
4. At file select, `func_801457CC` reads every slot into the one live `gSaveContext`: file 1, file 2, file 1's owl save, file 2's owl save
   (sram:1386-1660). File 2's owl save comes last and stays there. If file 2 does not exist, that step blanks the memory instead (sram:1649-1654).
5. Name entry only rebuilds the first 0x100C bytes (`Sram_InitSave`, sram:1783). So does loading a file without an owl save
   (`Sram_OpenSave`, sram:1228 on). `FileSelect_LoadGame` does not touch the counter.
6. File 1's first frame carries on counting. Only a Song of Time clears the number (sram:650).

## Everything else that leaks the same way

From file 2's owl save into file 1, console reset or not. The leak itself was run for all of them; the last column is from reading.

| Field (offset) | What it is | What it would do in file 1 |
|---|---|---|
| `rupeeAccumulator` (0x1018) | rupees still to count | this lead |
| `jinxTimer` (0x1016) | Blue Bubble curse, up to 1200 frames | Link starts cursed and cannot use his sword for up to 60 seconds |
| `bButtonStatus` (0x1015) | B button blocked, e.g. by a cooling Blast Mask | put right by the next button check, so probably nothing |
| `unk_1014` (0x1014) | Link is carrying a certain rock (`En_Mm`) | he would start with the rock in his hands. No way found to owl-save while carrying it |
| bottle timers (0x101A-0x10DF) | hot spring water cooling | nothing: file 1's bottles are empty and a new scoop restarts the timer |
| `pictoPhotoI5` (0x10E0-0x3C9F) | file 2's photo | nothing: file 1 has no "photo taken" mark after a Song of Time |

`eventInf` (0x100C) is the only other field in that range. It is cleared on load.

Past 0x3CA0 nothing is stored in the save chip, so a console reset clears it. Without a reset, the load code leaves 25 more fields alone.
Most are display or scene leftovers that the title demo's own start-up may reset; that start-up was not run and I did not check them one by one.
The one with a clear effect is `masksGivenOnMoon`: see `moon-masks-carry-over.md`.

## How sure this is

- **Known already?** Not in our catalogue of about 300 glitches. Two web searches on 25 December 2026 found nothing
  about rupees. The closest is a player's report of a new file that began with a full magic meter, which may be a cousin of the same flaw.
- **Seen in the real game:** the title demo, the file menu and the run from the bank to the statue. About 19 seconds from the first rupee to the save, some of it
  lost to Tatl's text.
- **Speedruns:** 99 rupees at the start of a new file could save time, but it needs a prepared second file. Whether the rules allow that is not checked.
- **Rerun:** `machine/native-warps/build/b_cross` after `build.sh`; output in `machine/native-warps/results/cross_file_run.txt`.
