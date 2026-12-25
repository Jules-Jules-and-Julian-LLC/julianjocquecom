# Has anyone skipped the Sonata of Awakening / early Woodfall Temple?

Researched 25 Dec 2026. Labels: QUOTED (text of the source, read by us), EXCERPT (seen only through a search engine's summary; tasvideos.org and youtube.com are blocked here), COMPUTED (from the game's own source tables), INFERRED (our joining of the pieces).

## Answer
Yes, it is known since 2014-2015, but nobody was found ENTERING Woodfall Temple without raising it. The known "Sonata skip" goes straight into ODOLWA'S BOSS ROOM (entrance 3800) by the Epona wrong warp from Snowhead Temple. The temple is never entered or raised. No SRM in it.

## Sources
1. TASVideos submission 5678 (omgatree6 & Eumeus14, "low%", 1:59:01.88, submitted 21 Oct 2017), https://tasvideos.org/5678S , same sentence in forum post https://tasvideos.org/Forum/Posts/461837 . EXCERPT, sentence quoted by two separate searches: "required to open Woodfall Temple. This can be skipped, but requires Epona, Pictograph Box, and Hookshot, so it increases the total item count." The run itself does NOT use it: it plays the Sonata. The excerpts give no steps. Post 463183 (same run's thread): no Sonata text surfaced.
2. YouTube "wrong warp to odolwa/sonata skip - Majoras Mask Randomizer", https://www.youtube.com/watch?v=-NHjJ9QTOwc (date not shown). EXCERPT of the description: "Faschz had the theory at the end of 2014 and GnS uploaded a video at the end of 2015 to show that it is possible." The uploader says it is not their discovery. (GnS = GlitchesAndStuff.) This title ties the two names together: Sonata skip = wrong warp to Odolwa.
3. ZeldaSpeedRuns "Epona Wrong Warp" (updated 21 Dec 2023 by Exodus), https://www.zeldaspeedruns.com/mm/warpglitches/epona-wrong-warp . QUOTED:
   - "caused by loading Epona in certain areas she is not intended to be loaded in. This can be easily accomplished with saving at owl statues on the US version, then reloading the save and playing the song of soaring while still on Epona."
   - "the exit data for the current area gets overwritten with incorrect values ... This is currently known to occur in Snowhead Temple and Stone Tower Temple."
   - "Attempting to open a door will crash the game."
   - US N64 row: Snowhead Temple, exit "To Goht" -> "Inner Pirate's Fortress (394D)"; "Void: Milk Road (380D)"; "Day Transition: Odolwa (3800)". JP: crash. GCN: Purified Southern Swamp.
   - "Day transitions after a wrong warp will set the last two hexadecimal digits to 0 and load the new entrance. Day transitions only occur in certain areas, such as Milk Road and Termina Field. They do not occur in dungeons or Southern Swamp. Night transitions have no effect."
   - Section "Wrong Warp to Pirate's Fortress, Milk Road, and Odolwa": video id o2zcK-H3Puo.
4. ZeldaSpeedRuns "0th Day Warp" (4 Apr 2019, Exodus), https://www.zeldaspeedruns.com/mm/warpglitches/0th-day-warp . QUOTED: "If you die in that area before doing a 0th day warp, you can load the first entrance of it, regardless of the entrance you came from." and "With Death and Pictograph Box: This method works in areas without Title Cards." The video embedded there is the SAME id, o2zcK-H3Puo.
5. ZeldaSpeedRuns "Alternate Exit", https://www.zeldaspeedruns.com/mm/lz/alternate-exit . QUOTED, Pirate's Fortress Interior: "it was used in the very first Wrong Warp to Odolwa [links to 0th Day Warp, With Death and Pictograph Box] in order to change Link's coordinates such that he wouldn't fall out of bounds and void after the wrong warp."

## Steps
Version A, the original (Epona + Pictograph Box + Hookshot; US only). Pieces QUOTED above, order INFERRED:
 1. Have Epona. Owl save while on her, reload, soar to Snowhead still mounted; ride into Snowhead Temple.
 2. Take the "To Goht" exit without opening any door -> Pirate's Fortress interior, entrance value 394D.
 3. Alternate exit / move out of bounds there to get good coordinates (the likely use of the Hookshot; not stated anywhere we could read).
 4. Mayor's Warp state + stored Song of Time (0th day), die, use the Pictograph Box to bring up the stored text during the death, choose Yes -> first entrance of the "area" -> 3800, Odolwa.
Version B, simpler (ZSR table; no Pictograph Box or 0th day named): steps 1-2, void in Pirate's Fortress -> Milk Road (380D), wait there for a night-to-day change -> 3800, Odolwa. The change must be to day 2 or 3; the last night ends in the moon crash.

## Check against the game's source (COMPUTED, /home/user/zeldaret/mm)
394D is entrance scene index 0x1C (Odolwa's Lair), spawn 20, layer 13: far past the end of a one-entry table. Walking z_scene_table.c in memory order gives:
 394D -> Pirate's Fortress interior, spawn 3 | 380D -> Milk Road, spawn 3 | 3800 -> Odolwa's room | 3801 -> bad data
That is exactly the ZSR table, from the source alone. Play_SetRespawnData zeroes the spawn (void: 394D -> 380D); EnTest4_HandleEvents uses Entrance_CreateFromSpawn(0) at dawn, which also zeroes the layer (380D -> 3800). Not played in the emulator by us.
What puts 394D in the exit list was not traced.

## Rules
 - Epona wrong warp, 0th day, alternate exit, owl save: none is SRM, debug menu or text overflow; ZSR files it under Warp Glitches, apart from Stale Reference Manipulation. INFERRED legal in NMG; no ruling naming it was found. Since the exit list is "overwritten", someone should ask a moderator before a run.
 - Used by: a randomizer player (source 2); named and declined by the low% TAS (source 1). No any% or NMG run or route found that uses it. The current NMG route plays the Sonata.

## The other searches
 - Moon without remains: known only by SRM (Deku Guard "Moonwarp 2", Grotto Overlay, both ZSR /mm/srm/) or ACE. The 5-item low% (https://www.zeldaspeedruns.com/mm/routes/low-rta-obsolete, 24 Mar 2024) uses Woods of Mystery grotto SRM: "Enter the grotto to end up at Deku Trial on the Moon". Banned in NMG.
 - Observatory: "Majora's Mask - Astral Observatory Credits Warp" https://www.youtube.com/watch?v=El47iOS2fzQ . EXCERPT: uses ACE, from Astral Observatory/Bomber's Hideout to the credits. Not NMG. Nothing found for "4C24".
 - Giants cutscene skip: known (ZSR /mm/misc/skip-the-giants-cutscenes, and Remains Escape). ZSR: "The first giant's cutscene should never be skipped in any category that completes the game, as this will prevent them from ever learning the Oath to Order".
 - Temple-cleared flag early: nothing found.
 - reddit is closed to the search tool; the Discord cannot be searched. So "nobody has entered the temple itself early" means not found, not proven.

## What it means for the NMG route (INFERRED, not timed)
 - It is not a way under the sunken temple, so it does not help the blocked lead in work/logic.md. That note's "saved ZSR pages do not describe a Sonata skip" is right by name only: epona-wrong-warp + 0th-day-warp describe it.
 - The route collects the Hero's Bow inside Woodfall Temple (Dinofols); landing at Odolwa skips that chest, and the bow is used later (Goht).
 - The route never gets Epona, so that quest is an added cost. It also has to reach Goht's exit in Snowhead Temple on Epona's load without opening doors.
