#!/usr/bin/env python3
"""Builds catalog/known-b.json and catalog/known-b.md (half B of the known-glitch catalogue).

Usage: python3 build_known_b.py [/path/to/zeldaret/mm]
Function names in an entry's refs are resolved to their defining file in the decomp; names that
cannot be resolved are dropped (and reported), so every code_ref in the output exists in the tree.
conf: "S" = stated in web search results retrieved while building this file (see sources),
      "R" = recalled from general knowledge of the game/community, NOT re-verified; treat as a lead.
"""
import json, os, re, subprocess, sys

MM = sys.argv[1] if len(sys.argv) > 1 else "/home/user/zeldaret/mm"
HERE = os.path.dirname(os.path.abspath(__file__))

Z = "https://www.zeldaspeedruns.com/mm/"
U = dict(
    bd=Z + "tech/bottle-duplication", es=Z + "tech/equip-swap", asw=Z + "tech/action-swap",
    oi=Z + "tech/ocarina-items", ss=Z + "tech/song-storage", gim=Z + "misc/get-item-manipulation",
    d0=Z + "misc/0th-day", wb=Z + "misc/weird-b", bb=Z + "misc/b-button-item-glitches",
    iw=Z + "warpglitches/index-warp", d0w=Z + "warpglitches/0th-day-warp",
    cww=Z + "warpglitches/cutscene-wrong-warp", srm=Z + "srm/srm-primer",
    gro=Z + "srm/grotto-overlay-srm", owl=Z + "srm/owl-statue-srm", dg=Z + "srm/deku-guard-srm",
    mov=Z + "knowledge/movement-mechanics",
    zw="https://zeldawiki.wiki/wiki/Glitches_in_Majora%27s_Mask",
    zw3="https://zeldawiki.wiki/wiki/Glitches_in_Majora%27s_Mask_3D",
    tb="https://tcrf.net/Bugs:The_Legend_of_Zelda:_Majora%27s_Mask",
    tr="https://tcrf.net/The_Legend_of_Zelda:_Majora's_Mask/Program_Revision_Differences",
    tcd="https://tcrf.net/The_Legend_of_Zelda:_Majora%27s_Mask/Crash_Debugger",
    tc="https://tcrf.net/The_Legend_of_Zelda:_Majora%27s_Mask",
    zc="https://www.jaytheham.com/zcw/Majora%27s_Mask_Miscellaneous_Glitches",
    zce="http://jaytheham.com/zcw/Majora%27s_Mask_Any_Item_Epona",
    zx="https://www.zeldaxtreme.com/majoras-mask/glitches/",
    za="https://zelda-archive.fandom.com/wiki/The_Legend_of_Zelda:_Majora's_Mask_Glitches",
    gf="https://gamefaqs.gamespot.com/n64/197770-the-legend-of-zelda-majoras-mask/faqs/10492",
    gc="https://gamefaqs.gamespot.com/n64/197770-the-legend-of-zelda-majoras-mask/cheats",
    gw="https://glitches.fandom.com/wiki/The_Legend_of_Zelda:_Majora's_Mask",
    z10="https://www.zeldadungeon.net/10-fun-majoras-mask-glitches/",
    zsc="https://www.zeldadungeon.net/speedrunners-and-glitch-miners-discover-long-sought-trick-in-majoras-mask/",
    zhid="https://www.zeldadungeon.net/zelda-runners-majoras-masks-hidden-architecture/",
    ztest="https://www.zeldadungeon.net/recently-discovered-glitch-allows-players-to-travel-to-majoras-mask-developer-test-room/",
    k1="https://kotaku.com/majoras-mask-speedrunners-get-world-record-under-an-hou-1837521070",
    k2="https://kotaku.com/players-find-holy-grail-of-majoras-mask-speedrunning-1839861856",
    k3="https://kotaku.com/majoras-mask-glitch-warps-players-into-developer-test-r-1840199065",
    re="https://www.resetera.com/threads/new-majoras-mask-glitch-allows-for-debug-menu-access-index-warp-text-overflow.134231/",
    xe="https://x.com/exodus_122/status/1124791282684059648",
    zu="https://zeldauniverse.net/2014/01/21/majoras-mask-glitch-uncovered-after-13-years/",
    nl="https://www.nintendolife.com/news/2014/01/speedrunner_alert_majoras_mask_glitch_allows_unexpected_warps",
    sf="https://www.speedrun.com/mm/forums/30lp3",
    gs="https://goldsplit.substack.com/p/week-5",
    t76="https://tasvideos.org/7685S", t49="https://tasvideos.org/4930M", t56="https://tasvideos.org/5678S",
    t95="https://tasvideos.org/9546S", tf46="https://tasvideos.org/Forum/Posts/461837",
    tf48="https://tasvideos.org/Forum/Posts/487119", tf460="https://tasvideos.org/Forum/Posts/460181",
    tft="https://tasvideos.org/Forum/Topics/267",
    gr="https://www.gamesradar.com/games/the-legend-of-zelda/after-28-years-new-zelda-ocarina-of-time-glitch-completely-changes-2-major-boss-fights-and-speedrunners-are-scrambling-to-figure-out-the-implications/",
    rd="https://retrododo.com/new-glitch-found-in-majoras-mask-that-lets-you-blow-up-boulder-with-water/",
    pg="https://pastebin.com/FqqFQLvA", pr="https://pastebin.com/QTLsN52h",
    tg="https://www.twingalaxies.com/archive/index.php/t-142533.html",
    y0="https://www.youtube.com/watch?v=PnP3479I1jw", ycw="https://www.youtube.com/watch?v=FO7xezyKoS0",
    ydb="https://www.youtube.com/watch?v=oQqOHQBL3Ts", yiw="https://www.youtube.com/watch?v=fTiBeDuGuns",
    ts3=Z.replace("/mm/", "/mm3d/") + "tech/time-stop", ri3=Z.replace("/mm/", "/mm3d/") + "tech/restricted-items-glitch",
    wb3=Z.replace("/mm/", "/mm3d/") + "tech/weird-b", bd3=Z.replace("/mm/", "/mm3d/") + "tech/bottle-duplication",
    n3a="https://www.nintendolife.com/news/2015/02/majoras_mask_3d_glitch_unlocks_fierce_deity_link_anywhere",
    n3b="https://www.nintendolife.com/news/2015/02/video_more_bizzare_majoras_mask_3d_glitches_surface",
    ra="https://retroachievements.org/game/29800",
    gfd="https://gamefaqs.gamespot.com/boards/197770-the-legend-of-zelda-majoras-mask/50983315",
    gbd="https://gamefaqs.gamespot.com/boards/197770-the-legend-of-zelda-majoras-mask/54943608",
    gml="https://gamefaqs.gamespot.com/boards/197770-the-legend-of-zelda-majoras-mask/67212600",
    gn="https://gonintendo.com/stories/342905-first-sub-50-minute-any-speedrun-in-the-legend-of-zelda-majora",
    ns="https://nintendosoup.com/videos-majoras-mask-glitch-that-can-warp-players-directly-to-the-final-dungeon-or-developer-test-room/",
    em="https://www.emutalk.net/threads/majoras-mask-glitches.41077/",
    do1="https://bugs.dolphin-emu.org/issues/13498", do2="https://bugs.dolphin-emu.org/issues/10487",
    zd4="https://www.zeldadungeon.net/wiki/Astral_Observatory",
)

N64 = "N64 JP 1.0/1.1, US, PAL (and GC/VC ports) unless noted"
E = []


def e(name, aliases, versions, do, effect, cause, refs, year, src, cat, conf):
    E.append(dict(name=name, aliases=aliases, versions=versions, do=do, effect=effect, cause=cause,
                  _refs=refs, year=year, sources=[U[s] if s in U else s for s in src], category=cat,
                  confidence={"S": "search-confirmed", "R": "recalled-unverified"}[conf]))


# ---------------------------------------------------------------- items / inventory / pause menu
e("Bottle Duplication (catch method)", ["bottle dupe", "ESS bottle dupe", "bottle adventure (BA)"], N64,
  "Start catching something with a bottle and, during the swing, make a different C item the 'held' one (ESS/backflip timing).",
  "The caught contents are written over the other item's inventory slot, turning it into a (filled) bottle.",
  "Inventory_UpdateBottleItem(play, item, btn) writes to items[GET_CUR_FORM_BTN_SLOT(btn)] using player->heldItemButton; if that button changed mid-catch the wrong slot is overwritten. Player_UpdateBottleHeld passes heldItemButton unchecked.",
  ["Inventory_UpdateBottleItem", "Player_UpdateBottleHeld"], None, ["bd", "bd3", "gbd"], "items", "S")
e("Bottle Duplication (Curiosity Shop method)", ["shop dupe", "bottle overwrite"], N64,
  "Sell a bottle's contents to the Curiosity Shop man and swap a different item onto that C slot before the bottle is emptied.",
  "Any C-equippable item becomes an empty bottle and you are paid; ZSR calls it the general method that works on any C item.",
  "The shop empties 'the bottle on the held button' after the sale; the game does not expect a non-bottle there (same heldItemButton -> slot write as the catch method).",
  ["Inventory_UpdateBottleItem", "Player_UpdateBottleHeld", "EnFsn_Update"], None, ["bd", "gbd"], "items", "S")
e("Stale Cursor Bottle Duplication", ["stale cursor", "workable equip swap (2026)"], "N64 (versions not stated in source)",
  "Move the pause cursor onto the empty Ocarina slot right as a bottle is emptied.",
  "The bottle is duplicated into the Ocarina slot; the Clock Tower then treats you as holding the Ocarina. Reported as route-changing for Any% NMG.",
  "Not explained in sources reached. Decomp lead: Inventory_UpdateBottleItem also writes play->pauseCtx.cursorItem[PAUSE_ITEM] = item, so the pause cursor state and the bottle write are coupled.",
  ["KaleidoScope_UpdateItemCursor", "KaleidoScope_UpdateItemEquip", "Inventory_UpdateBottleItem"], 2026, ["zsc"], "recent", "S")
e("Equip Swap", ["slot swap"], N64,
  "In the item subscreen, equip while moving the cursor so the C button is linked to a different inventory slot than the item shown.",
  "An item can be placed over certain other slots: used to duplicate Zora Eggs and to save items a slot glitch would erase; dumping can delete the item in the slot the bottle lands on.",
  "Each C button stores an item id (buttonItems) and separately a slot index (cButtonSlots, C_SLOT_EQUIP); the two can be desynchronised in the equip animation code.",
  ["KaleidoScope_UpdateItemEquip", "KaleidoScope_UpdateItemCursor", "=include/z64save.h:C_SLOT_EQUIP"], None, ["es"], "pause-menu", "S")
e("Zora Egg duplication", ["egg dupe"], N64,
  "Use Equip Swap / bottle duplication so several slots hold a Zora Egg bottle, then deposit them all.",
  "Fewer trips for the seven eggs.", "Bottle contents are per-slot item ids; duplicated slots each count as an egg.",
  ["EnZoraegg_Update", "Inventory_UpdateBottleItem"], None, ["es", "tft"], "items", "S")
e("Action Swap", [], N64, "ZSR technique page; steps not retrieved this session.",
  "Link performs one item's action while another item is the equipped/held one.",
  "Likely heldItemAction vs heldItemId desync in the player's item-change state; not confirmed.",
  ["Player_UseItem", "Player_ItemToItemAction"], None, ["asw"], "items", "S")
e("Ocarina Items", ["playing another item as ocarina"], N64 + "; also MM3D",
  "Bottle trick that leaves Link 'playing' a non-ocarina item.",
  "Songs can be played with another item, typically after the real Ocarina slot was overwritten by a bottle.",
  "Ocarina use is an item action on the held button; the action persists while the slot's item id has changed.",
  ["Player_UseItem", "Message_HandleOcarina"], None, ["oi"], "ocarina", "S")
e("Item Crap / Stick Crap", ["ammo preservation through Song of Time"], N64,
  "Use bottle duplication on an ammo item slot before playing the Song of Time.",
  "Item counts are preserved through the cycle reset.",
  "Sram_SaveEndOfCycle clears ammo per item slot by item id; a slot that currently holds a bottle id is skipped while the ammo array entry survives.",
  ["Sram_SaveEndOfCycle"], None, ["bd", "tft"], "items", "S")
e("45 Bottles", ["bottles in every slot"], N64, "Repeat bottle duplication over every overwritable slot.",
  "Inventory filled with bottles (ZeldaChaos page title).", "Same slot overwrite as bottle duplication.",
  ["Inventory_UpdateBottleItem"], None, ["zc"], "items", "S")
e("Bottle Corruption", [], N64, "ZeldaChaos subpage; steps not retrieved.", "Bottle slots end up holding invalid contents.",
  "Unknown here.", ["Inventory_UpdateBottleItem"], None, ["zc"], "items", "S")
e("Get Item Manipulation (GIM)", ["GIM", "item manipulation"], N64,
  "Pick up an item drop while in a state that delays the get-item animation (Get Item Delay, e.g. underwater), walk in front of a chest/catchable object, then surface.",
  "You receive the other object's item instead. Great Bay Temple chests give Light Arrows or 'Item 222'; the Giant's Mask chest gives Light Arrows; a catchable bottle object gives the Ocarina of Time.",
  "Player's pending getItemId/interactRangeActor is overwritten by any nearby actor calling Actor_OfferGetItem while the first pickup has not been processed.",
  ["Actor_OfferGetItem", "EnBox_Update"], None, ["gim", "tf460", "pg"], "items", "S")
e("Collection Delay / Get Item Delay", ["GID"], N64, "Enter a state where an item pickup is pending but its cutscene cannot start (water, ledge, etc.).",
  "Link moves freely with a pending pickup; prerequisite for GIM and banned in glitchless rules.",
  "The pickup cutscene only starts from specific player actions; getItemId stays latched.",
  ["Actor_OfferGetItem"], None, ["gim", "t95", "pr"], "items", "S")
e("Weird B", ["blank B"], N64 + " (result item differs US vs JP); also MM3D",
  "Get a transformation with a blank B button, then press B.",
  "The game uses an 'item' whose id equals the B-button action value (Punch, March, Dance, Pound, Dive...), including unused item ids; e.g. pulls a bombchu as Zora, bottle on Zora/Goron B.",
  "B for non-human forms holds a do-action id rather than an item; with the slot blank the action value is read as an item id by the button-press handler.",
  ["Player_ProcessItemButtons", "Interface_UpdateButtonsPart1", "Interface_UpdateButtonsPart2"], None, ["wb", "wb3", "t56"], "pause-menu", "S")
e("Blank B via Epona Storage", ["epona storage"], N64, "Keep the on-horse button state after leaving Epona (ZSR lists Epona Storage as a blank-B method).",
  "B is blank for the current form; enables Weird B.", "Horse/minigame B state is restored from a saved copy that no longer matches.",
  ["EnHorse_Update", "Interface_UpdateButtonsPart1"], None, ["bb", "wb"], "pause-menu", "S")
e("Blank B via Cremia's carriage ride", [], N64, "Use the milk-run cutscene ride to end up with no B item.", "Blank B.",
  "Minigame B item swap not undone.", ["Interface_UpdateButtonsPart1"], None, ["bb"], "minigame", "S")
e("Blank B via Honey & Darling", [], N64, "Leave/abort the Honey & Darling minigame so the temporary B item is not restored.", "Blank B (or minigame item kept).",
  "Minigame B item swap (bombs/bombchu/bow by day) not undone on abnormal exit.", ["EnFu_Update", "Interface_UpdateButtonsPart1"], None, ["bb"], "minigame", "S")
e("Blank B via Epona + Alternate Ranch", ["alternate ranch"], N64, "Combine Epona with the Alternate Ranch state.", "Blank B.",
  "See Alternate Ranch.", ["EnHorse_Update"], None, ["bb", "zc"], "pause-menu", "S")
e("Ocarina on B (Honey & Darling)", [], "N64; equivalent MM3D bug patched in 3DS v1.1", "Exit Honey & Darling with the Ocarina placed on B.",
  "Ocarina usable from B, including in forms/places where C items are locked.", "Minigame B restore writes the wrong saved item.",
  ["EnFu_Update", "Interface_UpdateButtonsPart1"], None, ["bb", "tr"], "minigame", "S")
e("Ocarina on B (Epona wrong warp to Mayor's Residence)", [], N64, "ZSR lists an Epona wrong warp to the Mayor's Residence as an Ocarina-on-B method.",
  "Ocarina on B.", "Unknown here.", ["Horse_Spawn"], None, ["bb"], "warp", "S")
e("Ocarina on B after Koume's archery", [], "JP/US N64; fixed in PAL per TCRF", "Finish Koume's boat archery in a way that leaves the minigame B item wrong.",
  "Ocarina on B.", "Boat archery B-item restore; fixed in PAL revision.", ["Interface_UpdateButtonsPart1"], None, ["tr"], "minigame", "S")
e("Deku Sword / sword on Deku B", ["Great Fairy Sword on Deku B"], N64 + "; MM3D via Mask Storage",
  "Do Mask Storage with the Deku Mask on Epona, dismount.", "Deku Link has a sword on B while Human Link has nuts.",
  "Per-form B item table (buttonItems[form][B]) written for the wrong form.", ["Player_ProcessItemButtons"], None, ["wb3", "t95"], "transformation", "S")
e("Mask Storage", [], "MM3D (and listed in N64 TAS glitch definitions)", "Buffer a mask change so the mask is applied in a state that forbids it.",
  "Transformation/mask state carried into Epona, minigames etc.; also a Time Stop method in MM3D.", "Queued mask item action is not cancelled by the state change.",
  ["Player_UseItem"], None, ["ts3", "wb3", "t95", "tft"], "masks", "S")
e("False Mask", [], "N64 (named in TASVideos glitchless definitions)", "Not described in sources reached.", "Mask worn/shown does not match the game's current mask.",
  "Unknown here.", [], None, ["t95"], "masks", "S")
e("Restricted Items", ["use any item anywhere"], N64 + "; MM3D has its own Restricted Items Glitch",
  "Reach a state where button restrictions are not re-applied (0th Day, B-button glitches, minigame exits).",
  "Scene/form-restricted items (Fierce Deity, Giant's Mask, Powder Keg, ocarina...) can be used.",
  "Button enable flags (gSaveContext.buttonStatus) are recomputed only by the interface update using scene restriction flags; stale statuses let C presses through.",
  ["Interface_UpdateButtonsPart2", "Interface_SetSceneRestrictions"], None, ["y0", "ri3", "t95", "d0"], "items", "S")
e("Fierce Deity outside boss rooms (Epona owl save)", ["FD anywhere"], "US N64 and VC only (needs owl saves)",
  "Save at the Milk Road or Southern Swamp owl while riding Epona and reload; about one reload in ten resumes on Epona with C buttons live; press the FD mask.",
  "Fierce Deity Link in the overworld. The mask cannot be removed outside a boss room; Moon Children recognise it; reset to recover.",
  "Owl-save reload restores the horse state without re-running the scene's mask restriction pass.",
  ["Interface_UpdateButtonsPart2", "Horse_Spawn", "Sram_OpenSave"], None, ["gc", "zw", "gfd"], "transformation", "S")
e("Fierce Deity outside boss rooms (leaving Clock Town variant)", [], "original JP and US N64 only per Zelda Archive", "Variant performed while leaving Clock Town.",
  "FD anywhere.", "Not explained.", ["Interface_UpdateButtonsPart2"], None, ["za"], "transformation", "S")
e("Fierce Deity outside boss rooms (C-swap during screen split)", [], "disputed between guides", "Swap the FD mask onto a C button while a normal mask is worn, then pause during the screen transition.",
  "FD anywhere.", "Not explained.", ["KaleidoScope_UpdateMaskEquip"], None, ["zx"], "transformation", "S")
e("Fierce Deity via horse race / Sakon's Hideout timing", [], N64, "Forum-reported variants using the horse race or Sakon's Hideout.", "FD anywhere.", "Unverified forum reports.",
  [], None, ["gfd"], "transformation", "S")
e("Swordless Fierce Deity", [], N64, "Per Zelda Dungeon: stand in front of a ChuChu holding up the sword (details partial).", "Fierce Deity Link without his sword.", "Not explained.",
  [], None, ["z10"], "transformation", "S")
e("Invisible Great Fairy Sword", [], N64, "Listed in Zelda Dungeon's article.", "Great Fairy's Sword model not drawn while usable.", "Not explained.", [], None, ["z10"], "items", "S")
e("Giant's Mask outside Twinmold", [], N64, "Put on the Giant's Mask through a restricted-items method.", "The game repeatedly fails to complete the transformation.",
  "Giant's Mask transformation is driven by the Twinmold boss actor; without it the player state never completes.", ["Interface_UpdateButtonsPart2"], None, ["gml"], "masks", "S")
e("Any Item on Epona", [], N64, "ZeldaChaos page; method not retrieved.", "Normally locked items usable while riding.", "Button restriction bypass on horse.",
  ["Interface_UpdateButtonsPart2"], None, ["zce", "gw"], "items", "S")
e("Epona in Clock Town", ["riding Epona in Clock Town"], N64, "Listed on the Glitches wiki.", "Epona present in a scene that forbids her.", "Horse spawn data carried across an entrance.",
  ["Horse_Spawn"], None, ["gw"], "warp", "S")
e("Remote Control Epona", [], "N64 (TASVideos definitions)", "Not described in sources reached.", "Epona is steered while Link is elsewhere.", "Unknown here.", ["EnHorse_Update"], None, ["t95"], "items", "S")
e("All Item Zora", [], N64, "ZeldaChaos entry.", "Zora Link uses human-only items.", "Restriction bypass.", ["Interface_UpdateButtonsPart2"], None, ["zc"], "transformation", "S")
e("Ghost Zora", [], N64, "ZeldaChaos entry.", "Unknown (name only).", "Unknown.", [], None, ["zc"], "transformation", "S")
e("First-person Deku variants", [], N64, "ZeldaChaos lists several.", "Deku Link stuck in / using first-person view.", "Unknown.", [], None, ["zc"], "transformation", "S")
e("Goron Missile", [], N64, "Have the first-person-shooting flag set while in Goron form.", "Goron Link launches like a projectile.",
  "A player state flag tied to first-person aiming is not cleared before Goron roll code reads it.", [], None, ["tft", "t95"], "transformation", "S")
e("Extended Bow/Hookshot", ["weirdshot"], N64, "Named in TASVideos definitions; Twin Galaxies rules list Weirdshot.", "Projectile/hook fired from a displaced origin or with extended reach.",
  "Unknown here.", ["ArmsHook_Shoot", "EnArrow_Update"], None, ["t95", "tg"], "items", "S")
e("Infinite Sword Glitch", ["ISG"], N64 + "; MM3D", "Interrupt a crouch stab (bomb blast or enemy hit).", "Sword hitbox stays active permanently.",
  "The melee-weapon active state is not cleared when the attack action is interrupted.", [], None, ["zx", "gml", "pr"], "items", "S")
e("Crouch stab glitch (JP)", ["power crouch stab"], "JP N64; fixed in US per TCRF", "Crouch stab after another attack.", "Crouch stab inherits the previous attack's damage.",
  "Crouch stab does not set its own damage value.", [], None, ["tr"], "items", "S")
e("Powder Keg damage from spin + spring water", ["damage value override"], "N64 cartridge and NSO; found in OoT first", "Do a magic spin attack, then use bottled spring water as the hitbox disappears.",
  "The water deals 'powder keg' damage: destroys the boulders to the Goron Racetrack and Romani Ranch without a keg.",
  "Using a bottled item at the moment a collider vanishes lets it reuse the collider's damage info; depends on memory load/unload order (ZFG).",
  [], 2026, ["gr", "rd"], "recent", "S")
e("Mailbox item disappears", [], N64, "Go to a Clock Town mailbox while holding an item such as the Hookshot or Bow.", "The held item disappears.", "Not explained.", [], 2001, ["gf"], "items", "S")
e("Deku Stick model oddity", [], N64, "Hold a Deku Stick.", "Stick looks wrong.", "Leftover equipment-subscreen data used by the draw (TCRF).", [], None, ["tb"], "items", "S")
e("Song of Storms Malfunction", [], N64, "ZeldaChaos subpage.", "Song of Storms effect misbehaves.", "Unknown.", ["EnOkarinaEffect_Update"], None, ["zc"], "ocarina", "S")
e("Long Range Game", [], N64, "ZeldaChaos subpage.", "A minigame continues/gets triggered from far away.", "Unknown.", [], None, ["zc"], "minigame", "S")
e("Sakon's Hideout at any time", ["Sakon's Hideout early"], N64, "Glitch FAQ entry 1.", "Enter the hideout outside its scheduled window.", "Door open state is time-gated by one actor only.",
  [], 2001, ["gf", "zx", "gw"], "trade-shop", "S")
e("Sun's Mask frozen in place", [], N64, "Glitch FAQ entry.", "The Sun's Mask on the conveyor does not move.", "Unknown.", [], 2001, ["gf"], "masks", "S")
e("Deku Palace music glitch", [], N64, "Glitch FAQ entry.", "Wrong/stuck music in Deku Palace.", "Unknown.", [], 2001, ["gf"], "crash-softlock", "S")
# ---------------------------------------------------------------- warps / day / saves
e("Index Warp", ["hidden owl warp"], N64,
  "With only the Hidden Owl Statue (West Clock Town) activated, put the pause-map cursor over the region matching a target owl, then play the Song of Soaring.",
  "Warp to owl statues that were never activated; all 10 owls reachable. Some map regions must be visited first (e.g. Milk Road/Romani Ranch for Snowhead).",
  "The world-map cursor point from the normal map is reused as the owl-warp selection; with no selectable owl flag the Soaring map does not correct it.",
  ["KaleidoScope_UpdateWorldMapCursor", "KaleidoScope_UpdateOwlWarpNamePanel", "Message_LoadOwlWarpText"], 2014, ["iw", "zu", "nl", "zhid", "yiw"], "warp", "S")
e("Index Warp: Stone Tower cursor = dungeon entrance", [], N64, "Index Warp with the cursor on the Stone Tower owl value.", "Warps to the start of the current dungeon instead.",
  "Out-of-range owl index reads the 'dungeon entrance' pseudo-warp.", ["Message_LoadOwlWarpText"], 2014, ["iw", "zhid"], "warp", "S")
e("Index Warp out-of-index softlock", [], N64, "Select the remaining out-of-index warp value.", "Game softlocks.", "Invalid owl-warp entrance.", ["Message_LoadOwlWarpText"], 2014, ["iw", "zhid"], "crash-softlock", "S")
e("Dungeon Entrance warp softlock", [], N64, "Warp to 'Dungeon Entrance' through an unusual warp point and answer yes.", "Softlock in Link's ocarina animation.",
  "TCRF bug; the warp is valid only inside dungeons.", ["Message_LoadOwlWarpText"], None, ["tb"], "crash-softlock", "S")
e("Index Warp Text Overflow (debug menu)", ["debug menu glitch", "inventory editor"], "opens on N64 (then crashes) and Wii/Wii U VC; usable only where the D-pad is mapped (Wii U VC)",
  "After a set-up, play the Song of Soaring with Index Warp values whose destination text is garbage thousands of bytes long (early route: 2,618 plays, later 63).",
  "Text overruns the ~200-byte text buffer and sets the variable that opens the retail-leftover debug inventory editor; items/remains can be edited.",
  "Owl-warp name text is copied into the message decode buffer without a length check; memory after it includes pauseCtx->debugEditor.",
  ["Message_LoadOwlWarpText", "Message_Decode", "KaleidoScope_UpdateInventoryEditor", "KaleidoScope_DrawInventoryEditor"], 2019, ["re", "xe", "k1", "iw", "tf48", "gn", "ydb"], "debug", "S")
e("Stick input crash during overflowed Soaring menu", [], N64, "Press a direction while the Soaring prompt is up after the text overflow.", "Crash.", "Corrupted message context.",
  ["Message_Decode"], 2019, ["re"], "crash-softlock", "S")
e("Owl Save Storage", ["owl storage"], "US/PAL N64 (versions with owl saves)", "Save at an owl statue, then never spawn at it (e.g. void out right after saving).",
  "The 'this is an owl save' flag stays set during play; prerequisite for 0th Day.",
  "Verified in decomp: gSaveContext.save.isOwlSave is cleared only in Player_StartMode_Owl, i.e. when Link actually spawns at the owl.",
  ["Player_StartMode_Owl", "Sram_ActivateOwl"], None, ["tf46", "owl", "d0"], "save", "S")
e("Owl ID overflow gives Owl Save Storage", [], "US N64", "SRM an owl statue's id out of range and save at it.", "Owl Save Storage without the void.", "Owl id indexes past the owl tables.",
  ["ObjWarpstone_Update", "Sram_ActivateOwl"], 2019, ["owl"], "memory-srm", "S")
e("Song of Time Storage", ["Song Storage"], N64, "Play the Song of Time and cancel/store its effect.", "Song of Time cutscene is skipped; used to skip Giants cutscenes after temples. Cancelled by death or pulling out the ocarina.",
  "The pending ocarina song result stays latched in the message context.", ["Message_HandleOcarina", "Sram_SaveEndOfCycle"], None, ["ss", "d0"], "ocarina", "S")
e("Mayor's Warp", [], "US/PAL N64", "Save at the Hidden Owl Statue to arm it (ZSR 0th Day set-up).", "Respawn/warp target becomes the Mayor's Residence; used with Song of Time Storage.",
  "Hidden owl index maps outside the owl spawn table.", ["Sram_ActivateOwl"], None, ["d0", "d0w"], "warp", "S")
e("0th Day", ["Day 0"], "US/PAL N64 only (needs owl saves)", "With Owl Save Storage and Song of Time Storage active (via Mayor's Warp), trigger the stored song.",
  "Time becomes 5:59 AM on Day 0 and stays there; saved state is copied back after 41 frames, so C-button states desync and restricted items become usable. Talking to NPCs with day-specific dialogue can softlock or crash.",
  "End-of-cycle save path runs with the owl-save flag set, restoring a save image instead of advancing to Day 1.",
  ["Sram_SaveEndOfCycle", "Sram_IncrementDay", "Sram_ClearFlagsAtDawnOfTheFirstDay"], None, ["d0", "t56", "zw", "y0"], "day-time", "S")
e("0th Day Warp", [], "US/PAL N64", "Activate 0th Day, then die, void or take a loading zone.", "The previous entrance is reloaded instead of the new area; dying in an area first lets you load its first entrance; a loading zone taken exactly 3 seconds after activation is a frame-perfect variant.",
  "State-restoring copy overwrites the pending entrance/respawn data.", ["Sram_SaveEndOfCycle"], None, ["d0w"], "warp", "S")
e("Cutscene Wrong Warp", [], N64, "Use 0th Day Warping around a dungeon-exit cutscene.", "Loads the previous entrance instead of the one outside the dungeon.",
  "Next-entrance and cutscene index are set at different times.", ["Cutscene_HandleEntranceTriggers"], None, ["cww"], "warp", "S")
e("The 4th Day", ["Fourth Day", "New Day"], N64 + "; MM3D via Time Stop + Inverted Song of Time",
  "On the Final Night look through the Astral Observatory (or Pirates' Fortress) telescope until the last seconds, then exit (some guides: dance with the scarecrow to pass time).",
  "Play continues into a 4th day with no time limit, blue fog and missing NPCs; pausing can be blocked; talking to Mayor Dotour or other day-scripted NPCs crashes.",
  "Moon-crash check is made by the day/time actor (En_Test4), which does not fire while in telescope view; the day counter then simply increments.",
  ["EnTest4_HandleEvents", "Interface_StartMoonCrash", "Sram_IncrementDay"], None, ["zc", "z10", "zd4", "ra", "zw", "n3b"], "day-time", "S")
e("4th Day scarecrow variant goes to Day 0", [], "N64 (RetroAchievements comment, unconfirmed)", "Do the telescope trick with the scarecrow dance.", "Reported to land on Day 0 rather than Day 4.", "Unconfirmed.",
  ["EnKakasi_Update"], None, ["ra"], "day-time", "S")
e("12 Hour Time Traveler", [], N64, "ZeldaChaos entry.", "Time jumps 12 hours.", "Unknown.", [], None, ["zc"], "day-time", "S")
e("Time passes; nobody moves", [], N64, "Press Start many times (Glitch FAQ).", "Clock advances while NPCs stay frozen.", "Pause open/close frames advance time but not actors.", [], 2001, ["gf"], "day-time", "S")
e("Time Stop", [], "MM3D", "Interrupt a bottle use or death (Bottle, Mask Storage or Landing Exploit methods).", "Camera sticks to Link, time does not advance and cutscene triggers do not fire; cancelled with the Pictobox button.",
  "3DS-specific.", [], 2015, ["ts3"], "day-time", "S")
e("Day Reset", [], "N64 (TASVideos definitions)", "Not described in sources reached.", "The day/cycle is reset without the normal Song of Time path.", "Unknown here.", ["Sram_ResetSaveFromMoonCrash"], None, ["t95"], "day-time", "S")
e("Alternate Ranch", [], N64, "ZeldaChaos subpage.", "Romani Ranch loads in the wrong day/state variant.", "Scene set-up index chosen from stale event flags.", [], None, ["zc"], "warp", "S")
e("Savewarp", ["save and reset"], N64, "Save (Song of Time on JP, owl statue on US/PAL) and reset to change Link's position.", "Position reset to the save spawn; banned in some glitchless rules.", "Intended save behaviour.",
  ["Sram_OpenSave"], None, ["pr"], "save", "S")
e("Extra Clock Town owl statue erases the save", [], "N64 (TCRF bug)", "Use the extra owl statue in Clock Town.", "Save data erased.", "Owl save written with an invalid owl id.",
  ["ObjWarpstone_Update", "Sram_ActivateOwl"], None, ["tb"], "save", "S")
e("Cutscene skip by pause buffer + Blast Mask death", [], "N64 (TAS)", "Pause-buffer to delay a cutscene and die to a Blast Mask explosion first.", "Cutscene skipped.", "Death takes priority over the queued cutscene.",
  [], None, ["t56"], "warp", "S")
e("Happy Mask Salesman cutscene stop (Z-slide)", ["HMS skip"], "N64; 0-frame leniency on BizHawk", "Z-slide through the Salesman's trigger in the Clock Tower.", "His cutscene does not start.", "Trigger volume passed between frames.",
  [], None, ["t56", "ra"], "warp", "S")
# ---------------------------------------------------------------- SRM / ACE / memory
e("Stale Reference Manipulation (SRM)", ["SRM"], N64 + " (set-ups are version-specific)",
  "Keep a pointer to an actor (held, hooked, shot) while that actor unloads, then let new data be allocated at the same address.",
  "The game keeps writing the stale actor's position and angle to that address, overwriting nearly anything on the actor heap.",
  "Use-after-free: holders such as player->heldActor are not cleared when the actor is freed by room unload; the arena reuses the block.",
  ["Actor_Delete", "Actor_UpdateAll", "ZeldaArena_Malloc", "ZeldaArena_Free"], 2019, ["srm", "k2"], "memory-srm", "S")
e("Carry SRM", [], N64, "Carry an actor across a loading plane so it unloads in Link's hands.", "Easiest SRM form; a Carry SRM owl set-up by Tuerkenheimer and fullgrowngaming needs no Hookshot.",
  "player->heldActor stays set after the actor is killed.", ["Actor_OfferCarry", "Actor_Delete"], 2019, ["srm", "owl"], "memory-srm", "S")
e("Zora Fin SRM", [], N64, "Throw Zora fins and have the fin actor reference go stale.", "Used first to edit an owl statue's params via Z position; the only SRM form not known before the SRM renaissance.",
  "En_Boom keeps writing position through a freed pointer.", ["EnBoom_Update", "func_808A2918"], 2019, ["srm", "owl"], "memory-srm", "S")
e("Arrow SRM", [], N64, "In Boat Archery, shoot Koume's target as she crosses the loading plane so the hit actor unloads.", "Stale reference from the arrow; only known in Boat Archery. Found by fullgrowngaming.",
  "En_Arrow stores the actor it stuck into and updates it after the actor is freed.", ["EnArrow_Update"], 2019, ["srm"], "memory-srm", "S")
e("Hookshot SRM (swamp owl set-up)", [], N64, "Hook an actor that unloads.", "Original swamp owl SRM needed the Hookshot.", "Arms_Hook keeps its grabbed-actor pointer.", ["ArmsHook_Shoot"], 2019, ["owl"], "memory-srm", "S")
e("Owl Statue SRM", ["moon warp", "Majora's Lair warp"], "US N64 for the moon warp", "Use SRM to overwrite an owl statue's actor params so its owl id becomes 0xE, play six ocarina notes first, then save/warp with it.",
  "Direct warp to Majora's Lair (or the Moon); first SRM application in MM. The object bank index (35 slots) must be accounted for.",
  "Obj_Warpstone takes its owl id from params; the id indexes spawn tables out of bounds.", ["ObjWarpstone_Update", "ObjWarpstone_OpenedIdle", "Sram_ActivateOwl"], 2019, ["owl", "k2", "ns"], "memory-srm", "S")
e("Developer test room warp", [], "JP N64 only", "Owl-save variable overwritten with SRM to a test-map value.", "Warp into a developer test room.", "Same save-owl variable as the moon warp.",
  ["Sram_ActivateOwl"], 2019, ["k3", "ztest", "ns"], "memory-srm", "S")
e("Deku Guard SRM", [], N64, "In Deku Palace, SRM the guard that sends you out.", "Wrong warp from Deku Palace to a subset of all entrances. Found by MrCheeze.",
  "Verified in decomp: the guard sets play->nextEntrance = Entrance_CreateFromSpawn(this->spawnIndex); spawnIndex is a field of the actor instance on the heap.", ["EnLookNuts_SendPlayerToSpawn"], 2020, ["dg"], "memory-srm", "S")
e("Grotto Overlay SRM", ["wrong warp anywhere"], N64, "SRM data used by the grotto hole actor's overlay.", "Raw entrance indices can be written: first true Wrong Warp Anywhere without ACE. Found by MrCheeze.",
  "Verified in decomp: Door_Ana sets play->nextEntrance = sEntrances[destinationIdx], a u16 table in its overlay data, which is loaded on the actor heap.", ["DoorAna_WaitOpen", "DoorAna_GrabLink"], 2020, ["gro"], "memory-srm", "S")
e("Entrance index offset overflow", [], N64, "Give an entrance index whose low nybble exceeds the scene's entry count.", "Indexes past the scene's entrance table into other data.",
  "Entrance = scene (7 bits) | spawn | offset; no bounds check on the offset.", ["Entrance_GetTableEntry", "Entrance_GetSceneId"], None, ["owl", "dg"], "warp", "S")
e("SRM to ACE credits warp (third controller)", ["any% ACE", "game end glitch"], "JP 1.0 for the TAS; RTA route differs",
  "Use SRM to redirect execution and unlock inputs on a third controller, then enter a payload with it.", "Code jumps straight to the credits; TAS 22:44.10 (BruceShankle, Fox, andzura, Seedborn).",
  "A stale write corrupts a function pointer/overlay so controller data is executed.", ["Actor_UpdateAll"], 2022, ["t76", "t49"], "ace", "S")
e("First-cycle credits warp (N64)", ["Any% Unrestricted route"], "N64", "Combine Exodus's first-cycle technique with MrCheeze's new ACE method.", "Credits reached inside the first cycle; JTown2909 17:21. Earlier JP route could not do it in first cycle because Link could not become human.",
  "Not detailed in sources reached.", [], 2024, ["gs", "sf"], "ace", "S")
e("Credits Warp (No Fins)", [], "N64", "Tool-assisted demo of a credits warp without Zora fins.", "Credits warp.", "Not detailed.", [], None, ["ycw"], "ace", "S")
e("Crash debugger", [], "retail N64", "Crash the game, then enter the button combination (TCRF: D-Pad Left + C-Right + L + R + Start).", "Developer crash screen with registers/stack.",
  "Fault thread waits for a controller combo before drawing.", ["Fault_WaitForButtonCombo", "Fault_ThreadEntry"], None, ["tcd"], "debug", "S")
e("Map select present in retail", [], "all N64", "Reach it with ACE/codes.", "Warp to any map.", "MapSelect gamestate still linked.", ["MapSelect_Init", "MapSelect_LoadGame"], None, ["tc"], "debug", "S")
# ---------------------------------------------------------------- crashes / version bugs
e("Pause crash after transformation mask equip (TAS)", [], "N64/BizHawk", "Pause right after equipping a transformation mask in the low% route's glitched state.", "Crash; the TAS routes around it.", "Not explained.",
  ["KaleidoScope_Update"], None, ["t56"], "crash-softlock", "S")
e("Swallowed by eel glitch", [], "JP N64; fixed in US", "Get swallowed by a Deep Python in Pinnacle Rock.", "Glitched state.", "Fixed in US revision.", [], None, ["tr"], "crash-softlock", "S")
e("Zora ledge grab in Stock Pot Inn", [], "JP N64; fixed in US", "Ledge-grab as Zora at a spot in the Inn.", "Clip/softlock.", "Fixed in US revision.", [], None, ["tr"], "crash-softlock", "S")
e("US 1.0 script control-character bug", [], "US 1.0; fixed from PAL 1.0", "Read text using certain control characters.", "Characters not processed correctly.", "Message decoder.", ["Message_Decode"], None, ["tr"], "crash-softlock", "S")
e("Water dive/jump crash", [], "N64 (Zelda Wiki, needs verification)", "Keep diving and jumping out of the water onto the left side of a platform.", "Eventual crash.", "Unknown.", [], None, ["zw"], "crash-softlock", "S")
e("Deku King talk crash", [], "emulator report", "Talk to the Deku King after rescuing the Princess.", "Crash.", "Old emulator-specific report.", [], None, ["em"], "crash-softlock", "S")
e("Goron spikes crash (Wii VC on Dolphin)", [], "emulator", "Roll as Goron until spikes appear.", "Invalid memory read crash.", "Emulator bug.", [], None, ["do1"], "crash-softlock", "S")
e("Muted-song replay softlock (VC on Dolphin)", [], "emulator", "Play a song while audio has gone mute.", "Softlock in the song replay.", "Ocarina playback waits on audio state.", ["Message_HandleOcarina"], None, ["do2"], "crash-softlock", "S")
e("Metal torch base corrupted texture", [], "N64; fixed in MM3D", "Look at the torch base.", "Garbage texture.", "Loads wrong texture data.", [], None, ["tb"], "crash-softlock", "S")
e("Stuck Camera", [], N64, "ZeldaChaos entry.", "Camera stops following Link.", "Unknown.", [], None, ["zc"], "crash-softlock", "S")
# ---------------------------------------------------------------- MM3D
e("Fierce Deity Anywhere (MM3D)", [], "MM3D", "Enter Pictobox first person, then swap the FD mask with a usable item in the menu and press both buttons.", "FD outside boss rooms; opening doors as FD crashes.",
  "3DS item-restriction refresh skipped in first person.", [], 2015, ["zw3", "n3a", "ri3"], "transformation", "S")
e("ESS bottle dupe patched (MM3D 1.1)", [], "MM3D 1.0 only", "ESS-method bottle dupe over masks.", "Masks overwritten with bottles; patched in 1.1, Curiosity Shop method remains.", "3DS.", [], 2015, ["bd3", "tr"], "items", "S")
e("Bank softlock (MM3D)", [], "MM3D 1.0", "Bank interaction.", "Softlock; fixed in 1.1.", "3DS.", [], 2015, ["tr"], "crash-softlock", "S")
# ---------------------------------------------------------------- unsolved goals / recent
e("GOAL: mask in the first cycle without SRM/ACE", ["Keaton Mask first cycle"], "N64", "Exodus's method: advance to Day 3 as Deku and obtain Keaton's Mask.",
  "Solved for Keaton's Mask (video by Exodus); community is looking for uses beyond Defeat Majora.", "Not detailed in sources reached.", [], None, ["sf", "zsc"], "unsolved-goal", "S")
e("GOAL: human in first cycle (fast, US, no ACE)", [], "JP fast; US open", "On JP, turn human in Honey & Darling after getting a mask.", "Non-ACE human in first cycle is only fast on JP, where the moon warp is slower; a fast US method is open.",
  "Honey & Darling minigame swaps form/B items on JP.", ["EnFu_Update"], None, ["sf"], "unsolved-goal", "S")
e("GOAL: credits warp not started by the Ocarina", [], "N64", "-", "The Any% Unrestricted credits warp is initiated with the ocarina, so first-cycle variants needed a new one; later met by the MrCheeze/Exodus route.",
  "-", [], None, ["sf", "gs"], "unsolved-goal", "S")
e("GOAL: Stone Tower Temple in first cycle", [], "N64", "Theorised: several very long hovers.", "Possible in theory, far too slow.", "-", [], None, ["sf"], "unsolved-goal", "S")
e("GOAL: usable debug menu on real N64", [], "N64", "Index Warp Text Overflow opens it but the console crashes; VC lacks D-pad except Wii U.", "Open problem as of the 2019 reports.", "-",
  ["KaleidoScope_UpdateInventoryEditor"], 2019, ["xe", "tf48"], "unsolved-goal", "S")
e("Ocarina from Skull Kid as human", [], "N64", "Reach the Clock Tower top in first cycle as human.", "Works, but saves only seconds over the normal first cycle.", "-", [], None, ["sf"], "recent", "S")
# ---------------------------------------------------------------- recalled, not re-verified this session
e("Lottery numbers fixed per file", [], N64, "Note the winning numbers, reset the cycle, bet them.", "Guaranteed 50 rupees daily.",
  "lotteryCodes are generated once when the file is created.", ["Sram_GenerateRandomSaveFields", "EnKujiya_Update", "Message_ControlLotteryCodeInput"], None, [], "minigame", "R")
e("Bombers' code fixed per file", [], N64, "Enter the remembered code at the hideout guard without playing hide-and-seek.", "Skips the Bombers game on later cycles.",
  "bomberCode is generated once per file.", ["Sram_GenerateRandomSaveFields", "Message_ControlBomberCodeInput"], None, [], "minigame", "R")
e("Spider House mask order fixed per file", [], N64, "Reuse the remembered colour order.", "Skips talking to the stalchildren.", "spiderHouseMaskOrder generated once per file.",
  ["Sram_GenerateRandomSaveFields"], None, [], "minigame", "R")
e("Postman's game with Bunny Hood", [], N64, "Wear the Bunny Hood in the 10-second game.", "Timer stays visible.", "En_Mm3 checks PLAYER_MASK_BUNNY.", ["=src/overlays/actors/ovl_En_Mm3/z_en_mm3.c:Player_GetMask==PLAYER_MASK_BUNNY checks"], None, [], "minigame", "R")
e("Moon crash returns to last save", [], N64, "Let the moon fall.", "Progress reverts to the last Song of Time save.", "Sram_ResetSaveFromMoonCrash reloads the file.", ["Sram_ResetSaveFromMoonCrash", "Interface_StartMoonCrash"], None, [], "save", "R")
e("Owl save deleted on load", [], "US/PAL N64", "Load an owl save.", "The owl save is consumed; resetting afterwards returns to the last Song of Time save.", "isOwlSave cleared and flash rewritten on load.",
  ["Sram_OpenSave", "Sram_StartWriteToFlashOwlSave"], None, [], "save", "R")
e("JP has no owl saves", [], "JP 1.0/1.1", "-", "Only Song of Time saves; three files; 0th Day/Owl Save Storage impossible.", "Separate JPN sram/file-select code.", ["=src/code/z_sram_JPN.c:(file)"], None, ["t56"], "save", "S")
e("Bank balance survives the cycle reset", [], N64, "Deposit before the Song of Time.", "Rupees kept across cycles (intended, basis of rupee routing).", "Bank rupees are outside the fields cleared at end of cycle.",
  ["Sram_SaveEndOfCycle", "Message_ControlBankInput", "EnGinkoMan_Update"], None, [], "trade-shop", "R")
e("Doggy race with Mask of Truth", [], N64, "Read the dogs' thoughts.", "Pick the likely winner.", "Intended hint.", ["EnRacedog_Update"], None, [], "minigame", "R")
e("Elegy statue holds switches across forms", [], N64, "Leave statues on switches.", "Up to four statues (one per form) persist in a room.", "En_Torch2 actor per form.", ["EnTorch2_Update"], None, [], "ocarina", "R")
e("Death warp", [], N64, "Die deliberately.", "Respawn at the last set respawn point, saving travel time.", "Respawn data set on entrance.", ["Play_SetupRespawnPoint"], None, [], "warp", "R")
e("Void warp", [], N64, "Fall into a void.", "Return to the room entry point, sometimes one that skips an obstacle.", "Void respawn data is set by entrances and some doors.", ["func_80169EFC"], None, [], "warp", "R")
e("Actor heap manipulation", ["heap manip"], N64, "Load/unload rooms, drop items and spawn actors in a planned order.", "Controls which actor or overlay is allocated at a stale pointer's address; the basis of every SRM set-up.",
  "First-fit arena allocator with predictable node headers.", ["ZeldaArena_Malloc", "ZeldaArena_Free"], 2019, ["srm"], "memory-srm", "S")
e("Object bank index dependence", [], N64, "-", "Owl SRM set-ups depend on which of the 35 object slots the owl's object occupies.", "Object slot indices are stored in actors and shift with room load order.", [], 2019, ["owl"], "memory-srm", "S")
e("GameCube Collector's Edition instability", [], "GC", "Normal play.", "More frequent freezes than N64.", "Emulation issues.", [], None, [], "crash-softlock", "R")
e("0th Day day-specific NPC crash", [], "US/PAL N64", "Talk to townspeople with day-indexed dialogue on Day 0.", "Softlock or crash.", "Day index 0 underflows per-day tables (day-1 used as index).", ["Schedule_RunScript"], None, ["d0", "zw"], "crash-softlock", "S")
e("4th Day Mayor Dotour crash", [], "N64", "Talk to the Mayor on the 4th Day.", "Crash/softlock.", "Day index 4 exceeds per-day tables.", [], None, ["zw"], "crash-softlock", "S")
e("Fierce Deity cannot be removed outside boss rooms", [], "US N64/VC", "Become FD in the overworld.", "Mask button is disabled again, so the form is stuck until reset.", "Restriction pass re-disables the FD button once it runs.",
  ["Interface_UpdateButtonsPart2"], None, ["zw"], "crash-softlock", "S")
e("Seamwalking", [], N64, "Walk along collision seams.", "Listed in TAS definitions (movement; see half A).", "-", [], None, ["t95"], "other-half", "S")
e("Superswim", [], N64, "Zora speed storage in water.", "Listed as glitchless-allowed (movement; see half A).", "-", [], None, ["mov"], "other-half", "S")

# ---- resolve refs
_cache = {}


def definer(fn):
    if fn in _cache:
        return _cache[fn]
    try:
        out = subprocess.run(["grep", "-rlE", r"^[A-Za-z_][A-Za-z_0-9 \*]* \**%s\(.*\) \{$" % re.escape(fn), "src",
                              "--include=*.c"], cwd=MM, capture_output=True, text=True).stdout.split()
    except Exception:
        out = []
    _cache[fn] = out[0] if out else None
    return _cache[fn]


missing = []
for d in E:
    refs = []
    for r in d.pop("_refs"):
        if r.startswith("="):
            refs.append(r[1:])
        else:
            f = definer(r)
            if f:
                refs.append("%s:%s" % (f, r))
            else:
                missing.append((d["name"], r))
    d["code_refs"] = refs

order = ["name", "aliases", "versions", "do", "effect", "cause", "code_refs", "year", "sources", "category", "confidence"]
E2 = [{k: d[k] for k in order} for d in E]
json.dump(E2, open(os.path.join(HERE, "known-b.json"), "w"), indent=1, ensure_ascii=False)

cats = {}
for d in E2:
    cats.setdefault(d["category"], []).append(d)
with open(os.path.join(HERE, "known-b.md"), "w") as f:
    f.write("# Known Majora's Mask glitches, half B (items, warps/saves, memory, 2022+)\n\n")
    f.write("Generated by build_known_b.py. %d entries; %d search-confirmed, %d recalled-unverified; %d have code refs.\n\n" % (
        len(E2), sum(d["confidence"] == "search-confirmed" for d in E2),
        sum(d["confidence"] != "search-confirmed" for d in E2), sum(bool(d["code_refs"]) for d in E2)))
    f.write("Code refs point at where the mechanism lives in zeldaret/mm; they are my reading of the decomp, not community citations. Cause text is the community explanation where one was retrieved; otherwise it is my inference from the decomp ('Verified in decomp' marks lines I checked) or says Unknown / Not explained.\n\n")
    for c in sorted(cats):
        f.write("## %s (%d)\n\n" % (c, len(cats[c])))
        for d in cats[c]:
            f.write("- **%s**%s [%s; %s%s]: %s -> %s Cause: %s%s%s\n" % (
                d["name"], (" (" + ", ".join(d["aliases"]) + ")") if d["aliases"] else "", d["versions"],
                d["year"] or "year n/a", "" if d["confidence"] == "search-confirmed" else "; RECALLED",
                d["do"], d["effect"], d["cause"],
                (" Code: " + ", ".join("`%s`" % r for r in d["code_refs"])) if d["code_refs"] else "",
                (" Src: " + " ".join(d["sources"])) if d["sources"] else ""))
        f.write("\n")
SOURCES = """## Community sources found (all via web search result summaries; none could be opened directly)

The session network refused every non-package host (www.zeldaspeedruns.com failed DNS), so no page below was read in full;
entries rest on search-engine summaries of these pages plus the decomp.

- ZeldaSpeedRuns MM wiki (also mirrored at zsr.gg): https://www.zeldaspeedruns.com/mm/ - tech/, misc/, warpglitches/, srm/ pages (best technical source)
- ZeldaSpeedRuns MM3D wiki: https://www.zeldaspeedruns.com/mm3d/
- TASVideos game page, submissions 5678S, 7685S, 9546S, movie 4930M, forum topic 267: https://tasvideos.org/399G
- TCRF bugs / revision differences / crash debugger: https://tcrf.net/Bugs:The_Legend_of_Zelda:_Majora%27s_Mask
- ZeldaChaos wiki (old glitch pages): https://www.jaytheham.com/zcw/Majora%27s_Mask_Miscellaneous_Glitches
- Zelda Wiki glitch pages: https://zeldawiki.wiki/wiki/Glitches_in_Majora%27s_Mask and https://zelda.fandom.com/wiki/Glitches_in_Majora%27s_Mask
- Zelda Archive, Glitches wiki, ZeldaXtreme, GameFAQs Glitch FAQ (Anju/dvdmth, 2001), GameFAQs boards
- speedrun.com MM forum (human in first cycle thread): https://www.speedrun.com/mm/forums/30lp3
- News: Zelda Dungeon (Oct 2026 Stale Cursor article, Zelda Runners column), Kotaku (2019 x3), GamesRadar/RetroDodo (2026), The Gold Split, ResetEra, Zelda Universe, Nintendo Life
- Not found at all: the MM speedrun Discord (where most 2022+ finds are first posted), any SRM/ACE payload write-up, a full ZSR page index.
"""
with open(os.path.join(HERE, "known-b.md"), "a") as f:
    f.write(SOURCES)
print(len(E2), "entries;", "unresolved refs:", missing)
