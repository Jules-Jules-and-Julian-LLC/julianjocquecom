"""RAM map for Majora's Mask (N64, US): what a glitch hunter watches, with addresses.

Two halves:

* `generate()` builds ramap.json from the decompilation (symbol addresses from
  tools/disasm/n64-us/*.txt, struct offsets from layout.py which runs clang). Run
  `python3 ramap.py --generate` to rebuild; needs clang and the decomp checkout.
* `RamMap` loads ramap.json and is all the runtime needs (no clang, no decomp).

Field entries are keyed "<base>.<path>", e.g. "save.save.day" or "player.stateFlags1".
A base is either a fixed RAM address (gSaveContext), a pointer chain (the PlayState is
found through sEffectContext.play, the Player through play->actorCtx.actorLists[2].first)
or a template (an Actor, an ArenaNode: offsets to apply to any pointer of that type).
"""
from __future__ import annotations

import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from typing import Any, Dict, List, Optional, Tuple

HERE = os.path.dirname(os.path.abspath(__file__))
JSON_PATH = os.path.join(HERE, "ramap.json")

# ---------------------------------------------------------------------------------------
# What gets mapped.  base -> (root struct, how to find it, [paths])
# ---------------------------------------------------------------------------------------

SYMBOLS = [
    "gSaveContext", "sEffectContext", "sZeldaArena", "malloc_arena", "gSystemHeap", "gFaultStruct",
    "sFaultInstance", "gActorOverlayTable", "gGameStateOverlayTable", "gGraphNumGameStates",
    "gSceneTable", "gBitFlags", "gGraphThread", "sGraphStack", "gKaleidoMgrOverlayTable", "gKaleidoMgrCurOvl",
]
FUNCTIONS = [
    "Play_Main", "Play_Init", "Play_Update", "Player_Init", "Player_Update", "Actor_Spawn", "Actor_Kill",
    "Fault_ThreadEntry", "Fault_AddHungupAndCrash", "Fault_AddHungupAndCrashImpl",
    "Entrance_GetTableEntry", "Entrance_GetSceneId", "FileSelect_Init", "FileSelect_Main",
    "ConsoleLogo_Init", "MapSelect_Init", "TitleSetup_Init", "DayTelop_Init",
    "PlayerCall_Init", "PlayerCall_Update", "PlayerCall_Draw",
]

BASES: Dict[str, Dict[str, Any]] = {
    "save": {"struct": "SaveContext", "kind": "static", "symbol": "gSaveContext"},
    "play": {"struct": "PlayState", "kind": "pointer", "symbol": "sEffectContext", "symbol_struct": "EffectContextHead",
             "note": "sEffectContext.play (first field, offset 0) is set by Effect_Init(play) in Play_Init; "
                     "valid only while play.state.main == Play_Main"},
    "player": {"struct": "Player", "kind": "pointer", "from": "play.actorCtx.actorLists[2].first",
               "note": "ACTORCAT_PLAYER list head"},
    "zelda_arena": {"struct": "Arena", "kind": "static", "symbol": "sZeldaArena",
                    "note": "actor/overlay heap (ZeldaArena_Malloc)"},
    "system_arena": {"struct": "Arena", "kind": "static", "symbol": "malloc_arena",
                     "note": "system heap; the game state itself is one of its blocks"},
    "fault": {"struct": "FaultMgr", "kind": "static", "symbol": "gFaultStruct"},
    "actor": {"struct": "Actor", "kind": "template"},
    "arena_node": {"struct": "ArenaNode", "kind": "template"},
    "colheader": {"struct": "CollisionHeader", "kind": "template", "note": "at play.colCtx.colHeader"},
    "poly": {"struct": "CollisionPoly", "kind": "template"},
    "surface": {"struct": "SurfaceType", "kind": "template"},
    "waterbox": {"struct": "WaterBox", "kind": "template"},
    "bgactor": {"struct": "BgActor", "kind": "template", "note": "elements of play.colCtx.dyna.bgActors"},
    "respawn": {"struct": "RespawnData", "kind": "template", "note": "elements of save.respawn"},
    "camera": {"struct": "Camera", "kind": "template", "note": "elements of play.cameraPtrs"},
    "actor_overlay": {"struct": "ActorOverlay", "kind": "template", "note": "elements of gActorOverlayTable"},
    "gamestate_overlay": {"struct": "GameStateOverlay", "kind": "template", "note": "elements of gGameStateOverlayTable"},
    "scene_entrance": {"struct": "SceneEntranceTableEntry", "kind": "template"},
    "entrance_entry": {"struct": "EntranceTableEntry", "kind": "template"},
    "actor_entry": {"struct": "ActorEntry", "kind": "template"},
    "list_entry": {"struct": "ActorListEntry", "kind": "template"},
    "thread": {"struct": "OSThread", "kind": "template"},
    "kaleido_overlay": {"struct": "KaleidoMgrOverlay", "kind": "template",
                        "note": "elements of gKaleidoMgrOverlayTable; [1] is the Player code overlay"},
    "gamestate": {"struct": "GameState", "kind": "template",
                  "note": "header of every game state; PlayState starts with one (play.state.*)"},
}

PATHS: Dict[str, List[str]] = {
    "save": [
        "save.entrance", "save.equippedMask", "save.isFirstCycle", "save.linkAge", "save.cutsceneIndex",
        "save.time", "save.owlWarpId", "save.isNight", "save.timeSpeedOffset", "save.day",
        "save.eventDayCount", "save.playerForm", "save.snowheadCleared", "save.hasTatl", "save.isOwlSave",
        "save.saveInfo.playerData.newf", "save.saveInfo.playerData.threeDayResetCount",
        "save.saveInfo.playerData.healthCapacity", "save.saveInfo.playerData.health",
        "save.saveInfo.playerData.magicLevel", "save.saveInfo.playerData.magic",
        "save.saveInfo.playerData.rupees", "save.saveInfo.playerData.swordHealth",
        "save.saveInfo.playerData.isMagicAcquired", "save.saveInfo.playerData.isDoubleMagicAcquired",
        "save.saveInfo.playerData.doubleDefense", "save.saveInfo.playerData.owlActivationFlags",
        "save.saveInfo.playerData.savedSceneId",
        "save.saveInfo.equips.buttonItems", "save.saveInfo.equips.cButtonSlots", "save.saveInfo.equips.equipment",
        "save.saveInfo.inventory.items", "save.saveInfo.inventory.ammo", "save.saveInfo.inventory.upgrades",
        "save.saveInfo.inventory.questItems", "save.saveInfo.inventory.dungeonItems",
        "save.saveInfo.inventory.dungeonKeys", "save.saveInfo.inventory.defenseHearts",
        "save.saveInfo.inventory.strayFairies",
        "save.saveInfo.permanentSceneFlags", "save.saveInfo.skullTokenCount", "save.saveInfo.stolenItems",
        "save.saveInfo.weekEventReg", "save.saveInfo.regionsVisited", "save.saveInfo.bombersCaughtNum",
        "save.saveInfo.checksum",
        "eventInf", "jinxTimer", "rupeeAccumulator", "fileNum", "powderKegTimer", "gameMode", "sceneLayer",
        "respawnFlag", "respawn", "timerStates", "buttonStatus", "magicState", "magicCapacity",
        "minigameStatus", "nextCutsceneIndex", "cutsceneTrigger", "nextDayTime", "nextTransitionType",
        "sunsSongState", "healthAccumulator", "cycleSceneFlags", "masksGivenOnMoon",
    ],
    "play": [
        "state.gfxCtx", "state.main", "state.destroy", "state.init", "state.size", "state.running",
        "state.frames", "state.tha.size", "state.tha.start", "state.tha.head", "state.tha.tail",
        "state.alloc.base.next", "state.alloc.base.prev", "state.alloc.head",
        "state.input[0].cur.button", "state.input[0].cur.stick_x", "state.input[0].cur.stick_y",
        "sceneId", "sceneConfig", "sceneSegment", "cameraPtrs", "activeCamId",
        "colCtx.colHeader", "colCtx.minBounds", "colCtx.maxBounds", "colCtx.dyna.bgActors",
        "colCtx.dyna.bgActorFlags", "colCtx.dyna.polyList", "colCtx.dyna.vtxList", "colCtx.flags",
        "actorCtx.freezeFlashTimer", "actorCtx.flags", "actorCtx.halfDaysBit", "actorCtx.totalLoadedActors",
        "actorCtx.actorLists", "actorCtx.sceneFlags.switches", "actorCtx.sceneFlags.chest",
        "actorCtx.sceneFlags.clearedRoom", "actorCtx.sceneFlags.clearedRoomTemp",
        "actorCtx.sceneFlags.collectible", "actorCtx.absoluteSpace", "actorCtx.elegyShells",
        "csCtx.state", "csCtx.curFrame", "csCtx.scriptIndex", "csCtx.script",
        "msgCtx.currentTextId", "msgCtx.msgMode", "msgCtx.msgLength", "msgCtx.ocarinaMode", "msgCtx.ocarinaAction",
        "pauseCtx.state", "pauseCtx.debugEditor", "gameOverCtx.state", "envCtx.sceneTimeSpeed",
        "objectCtx.numEntries", "objectCtx.spaceStart", "objectCtx.spaceEnd",
        "roomCtx.curRoom.num", "roomCtx.curRoom.segment", "roomCtx.prevRoom.num", "roomCtx.prevRoom.segment",
        "roomCtx.status", "playerCsIds", "gameplayFrames", "soaringCsOrSoTCsPlaying", "haltAllActors",
        "numSetupActors", "linkActorEntry", "setupActorList", "setupEntranceList", "setupExitList",
        "transitionTrigger", "nextEntrance", "transitionType", "curSpawn", "transitionMode", "loadedScene",
    ],
    "player": [
        "actor.id", "actor.category", "actor.room", "actor.flags", "actor.params", "actor.home.pos",
        "actor.world.pos", "actor.world.rot", "actor.prevPos", "actor.velocity", "actor.speed", "actor.gravity",
        "actor.shape.rot", "actor.wallPoly", "actor.floorPoly", "actor.wallBgId", "actor.floorBgId",
        "actor.floorHeight", "actor.depthInWater", "actor.bgCheckFlags", "actor.colChkInfo.health",
        "actor.freezeTimer", "actor.parent", "actor.child", "actor.update", "actor.draw",
        "currentShield", "currentBoots", "heldItemButton", "heldItemAction", "heldItemId", "itemAction",
        "transformation", "currentMask", "heldActor", "doorType", "doorTimer", "getItemId",
        "interactRangeActor", "rideActor", "csAction", "csActor", "focusActor", "actionFunc",
        "ageProperties", "stateFlags1", "stateFlags2", "stateFlags3", "autoLockOnActor",
        "zoraBoomerangActor", "tatlActor", "csId", "exchangeItemAction", "talkActor", "talkActorDistance",
        "upperActionFunc", "speedXZ", "yaw", "parallelYaw", "underwaterTimer", "meleeWeaponState",
        "av1.actionVar1", "av2.actionVar2", "fallStartHeight", "pushedSpeed", "pushedYaw", "invincibilityTimer",
    ],
    "zelda_arena": ["head", "start", "allocFailures", "isInit", "flag"],
    "system_arena": ["head", "start", "allocFailures", "isInit", "flag"],
    "fault": ["exit", "msgId", "faultHandlerEnabled", "faultedThread", "clients"],
    "actor": [
        "id", "category", "room", "flags", "home.pos", "params", "objectSlot", "world.pos", "world.rot",
        "velocity", "speed", "gravity", "wallPoly", "floorPoly", "floorBgId", "floorHeight", "bgCheckFlags",
        "colChkInfo.health", "shape.rot", "prevPos", "textId", "freezeTimer", "isDrawn",
        "parent", "child", "prev", "next", "init", "destroy", "update", "draw", "overlayEntry",
    ],
    "arena_node": ["magic", "isFree", "size", "next", "prev"],
    "colheader": ["minBounds", "maxBounds", "numVertices", "vtxList", "numPolygons", "polyList",
                  "surfaceTypeList", "bgCamList", "numWaterBoxes", "waterBoxes"],
    "poly": ["type", "vtxData", "normal", "dist"],
    "surface": ["data"],
    "waterbox": ["minPos", "xLength", "zLength", "properties"],
    "bgactor": ["actor", "colHeader", "minY", "maxY"],
    "respawn": ["pos", "yaw", "playerParams", "entrance", "roomIndex", "data", "tempSwitchFlags", "tempCollectFlags"],
    "camera": ["at", "eye", "play", "focalActor", "status", "setting", "mode", "stateFlags", "camId"],
    "actor_overlay": ["vramStart", "vramEnd", "loadedRamAddr", "profile", "allocType", "numLoaded"],
    "gamestate_overlay": ["loadedRamAddr", "vramStart", "vramEnd", "init", "destroy", "instanceSize"],
    "scene_entrance": ["table", "name"],
    "entrance_entry": ["sceneId", "spawnNum", "flags"],
    "actor_entry": ["id", "pos", "rot", "params"],
    "list_entry": ["length", "first", "categoryChanged"],
    "kaleido_overlay": ["loadedRamAddr", "vramStart", "vramEnd", "offset"],
    "gamestate": ["gfxCtx", "main", "destroy", "init", "size", "tha.size", "tha.start", "tha.head", "tha.tail",
                  "running", "frames"],
    "thread": ["state", "id", "priority", "context.pc", "context.sp", "context.ra", "context.cause", "context.badvaddr"],
}

FMT = {
    "u8": "B", "s8": "b", "char": "B", "u16": "H", "s16": "h", "u32": "I", "s32": "i", "f32": "f",
    "int": "i", "size_t": "I", "uintptr_t": "I", "u64": "Q", "s64": "q", "OSPri": "i", "OSId": "i",
    "Vec3f": "3f", "Vec3s": "3h",
}


def _fmt_for(ctype: str, size: int) -> Tuple[str, int, str]:
    """(struct format for one element, element count, kind) for a C type."""
    import layout
    base, dims = layout.split_array(ctype)
    count = 1
    for d in dims:
        count *= d
    b = base.replace("struct ", "").strip()
    esize = size // count if count else size
    if b.endswith("*") or "(*)" in b:
        return "I", count, "ptr"
    if b in FMT:
        return FMT[b], count, "vec" if b.startswith("Vec3") else "int" if b != "f32" else "float"
    if esize == 4 and re.fullmatch(r"\w*Func\w*", b):
        return "I", count, "ptr"          # typedef'd function pointer (ActorFunc, PlayerActionFunc...)
    return f"{esize}s", count, "bytes"    # nested struct: raw bytes, decoded by the snapshot code


# ---------------------------------------------------------------------------------------
# Generation
# ---------------------------------------------------------------------------------------

def _read_symbols(decomp: str) -> Dict[str, int]:
    syms: Dict[str, int] = {}
    d = os.path.join(decomp, "tools/disasm/n64-us")
    for fn in ("functions.txt", "variables.txt"):
        for line in open(os.path.join(d, fn)):
            m = re.match(r"(\w+)\s*=\s*0x([0-9A-Fa-f]+);", line)
            if m:
                syms[m.group(1)] = int(m.group(2), 16)
    return syms


def _enum_from_comments(path: str, prefix: str) -> Dict[str, int]:
    out: Dict[str, int] = {}
    for line in open(path):
        m = re.match(r"\s*/\*\s*(-?0x[0-9A-Fa-f]+|-?\d+)\s*\*/\s*(" + prefix + r"\w+)", line)
        if m and m.group(2) not in out:
            out[m.group(2)] = int(m.group(1), 0)
    return out


def _player_flags(decomp: str) -> Dict[str, Dict[str, Any]]:
    out: Dict[str, Dict[str, Any]] = {}
    prev = ""
    for line in open(os.path.join(decomp, "include/z64player.h")):
        m = re.match(r"#define (PLAYER_STATE([123])_\w+)\s+\(1 << (\d+)\)", line)
        if m:
            out[m.group(1)] = {"reg": int(m.group(2)), "bit": int(m.group(3)),
                               "doc": prev.strip().lstrip("/").strip() if prev.strip().startswith("//") else ""}
        prev = line
    return out


def _entrance_table(decomp: str, scenes: Dict[str, int], entr_scenes: Dict[str, int]) -> List[Dict[str, Any]]:
    """sSceneEntranceTable from z_scene_table.c as numbers: per entrance-scene, per spawn, per layer."""
    text = open(os.path.join(decomp, "src/code/z_scene_table.c")).read()
    layers: Dict[str, List[List[int]]] = {}
    for m in re.finditer(r"static EntranceTableEntry (\w+)\[\] = \{(.*?)\};", text, re.S):
        rows = []
        for r in re.finditer(r"\{\s*(-?)\s*(\w+)\s*,\s*(-?\w+)\s*,\s*(0x[0-9A-Fa-f]+|\d+)\s*\}", m.group(2)):
            sid = scenes.get(r.group(2), -999)
            spawn = scenes[r.group(3)] if r.group(3) in scenes else int(r.group(3), 0)   # one row uses a scene name here
            rows.append([-sid if r.group(1) else sid, spawn, int(r.group(4), 0)])
        layers[m.group(1)] = rows
    tables: Dict[str, List[str]] = {}
    for m in re.finditer(r"static EntranceTableEntry\* (\w+)\[\] = \{(.*?)\};", text, re.S):
        tables[m.group(1)] = re.findall(r"(\w+)\s*,", m.group(2))
    body = re.search(r"static SceneEntranceTableEntry sSceneEntranceTable\[\] = \{(.*?)\n\};", text, re.S).group(1)
    names = {v: k for k, v in entr_scenes.items()}
    out = []
    for i, m in enumerate(re.finditer(r"SCENE_ENTRANCE(_NONE)?\((?:(\w+),\s*\"([^\"]*)\")?\)", body)):
        entry: Dict[str, Any] = {"index": i, "name": names.get(i, ""), "spawns": []}
        if not m.group(1):
            entry["file"] = m.group(3)
            entry["spawns"] = [layers.get(n, []) for n in tables.get(m.group(2), [])]
        out.append(entry)
    return out


def _hardcoded_entrances(decomp: str, entr_scenes: Dict[str, int]) -> Dict[str, List[str]]:
    """Every ENTRANCE(SCENE, spawn) written in the game's C source: destinations code can set directly."""
    found: Dict[int, set] = {}
    src = os.path.join(decomp, "src")
    pat = re.compile(r"\bENTRANCE\(\s*(\w+)\s*,\s*(\d+)\s*\)")
    for dirpath, _, files in os.walk(src):
        for fn in files:
            if not fn.endswith((".c", ".h")):
                continue
            text = open(os.path.join(dirpath, fn), errors="replace").read()
            for m in pat.finditer(text):
                key = "ENTR_SCENE_" + m.group(1)
                if key in entr_scenes:
                    val = ((entr_scenes[key] & 0x7F) << 9) | ((int(m.group(2)) & 0x1F) << 4)
                    found.setdefault(val, set()).add(fn)
    return {f"0x{k:04X}": sorted(v)[:4] for k, v in sorted(found.items())}


def _clang_assert_check(decomp: str, entries: List[Tuple[str, str, int, int]]) -> None:
    """Second, independent check: have clang itself assert offsetof()/sizeof() of every mapped field."""
    import layout
    lines = []
    for i, (root, path, off, size) in enumerate(entries):
        lines.append(f"typedef char off_assert_{i}[(__builtin_offsetof({root}, {path}) == {off}) ? 1 : -1];")
        lines.append(f"typedef char size_assert_{i}[(sizeof((({root}*)0)->{path}) == {size}) ? 1 : -1];")
    layout.run_clang_dump(decomp, extra_c="\n".join(lines) + "\n")   # raises if any assert fails


def _player_overlay(decomp: str, syms: Dict[str, int]) -> Dict[str, Any]:
    """Where the Player code overlay sits in virtual memory and the names of its functions, so
    a relocated pointer such as Player.actionFunc can be reported by name."""
    d = os.path.join(decomp, "tools/disasm/n64-us")
    for line in open(os.path.join(d, "file_addresses.csv")):
        c = line.strip().split(",")
        if c[0] == "ovl_player_actor":
            start = int(c[5], 16)
            end = start + int(c[2], 16) - int(c[1], 16)
            break
    funcs = []
    for line in open(os.path.join(d, "functions.txt")):
        m = re.match(r"(\w+)\s*=\s*0x([0-9A-Fa-f]+);", line)
        if m and start <= int(m.group(2), 16) < end:
            funcs.append([int(m.group(2), 16), m.group(1)])
    return {"vram_start": start, "vram_end": end, "kaleido_index": 1, "functions": sorted(funcs)}


def _size_checks(decomp: str, records, n_actors: int, n_gamestates: int) -> Dict[str, Any]:
    """Sizes in variables.txt come from the ROM's own symbol layout: an independent check."""
    text = open(os.path.join(decomp, "tools/disasm/n64-us/variables.txt")).read()

    def stated(sym):
        return int(re.search(sym + r" = 0x[0-9A-F]+; // size:0x([0-9A-F]+)", text).group(1), 16)
    out = {}
    for label, computed, sym in (
            ("sizeof(SaveContext)", records["SaveContext"].size, "gSaveContext"),
            ("sizeof(ActorOverlay) * number of actors", records["ActorOverlay"].size * n_actors, "gActorOverlayTable"),
            ("sizeof(GameStateOverlay) * number of game states", records["GameStateOverlay"].size * n_gamestates,
             "gGameStateOverlayTable"),
            ("sizeof(FaultMgr) rounded to 16", (records["FaultMgr"].size + 0xF) & ~0xF, "gFaultStruct"),
            ("sizeof(Arena) rounded to 16", (records["Arena"].size + 0xF) & ~0xF, "sZeldaArena")):
        out[label] = {"computed": computed, "symbol": sym, "symbol_size": stated(sym), "equal": computed == stated(sym)}
    return out


def generate(decomp: str = None, out_path: str = JSON_PATH) -> Dict[str, Any]:
    import layout
    decomp = decomp or layout.DECOMP
    records, stubbed = layout.compute(decomp)
    syms = _read_symbols(decomp)
    comment_check = layout.verify_against_comments(records, decomp)
    comments = layout.parse_header_comments(decomp)

    fields: Dict[str, Dict[str, Any]] = {}
    assert_entries: List[Tuple[str, str, int, int]] = []
    comment_confirmed = 0
    for base, paths in PATHS.items():
        root = BASES[base]["struct"]
        for path in paths:
            off, ctype = layout.resolve(records, root, path)
            size = layout.type_size(ctype, records)
            fmt, count, kind = _fmt_for(ctype, size)
            # Is the *top-level* member this path starts in confirmed by a header comment?
            top = re.match(r"\w+", path).group(0)
            stated = dict(comments.get(root, [])).get(top)
            top_off = records[root].get(top).offset
            conf = stated is not None and stated == top_off
            comment_confirmed += conf
            fields[f"{base}.{path}"] = {
                "base": base, "struct": root, "path": path, "offset": off, "ctype": ctype,
                "size": size, "fmt": fmt, "count": count, "kind": kind,
                "comment_checked": bool(conf),
            }
            assert_entries.append((root, path, off, size))
    _clang_assert_check(decomp, assert_entries)

    bases: Dict[str, Dict[str, Any]] = {}
    for name, b in BASES.items():
        e = dict(b)
        e["size"] = records[b["struct"]].size
        if b.get("kind") == "static":
            e["addr"] = syms[b["symbol"]]
        if b.get("kind") == "pointer" and "symbol" in b:
            e["ptr_addr"] = syms[b["symbol"]]
        bases[name] = e

    inc = os.path.join(decomp, "include")
    scenes_fixed: Dict[str, int] = {}
    idx = 0
    for line in open(os.path.join(inc, "tables/scene_table.h")):
        m = re.match(r"\s*(?:/\*.*?\*/\s*)?DEFINE_SCENE(_UNSET)?\(([^)]*)", line)
        if m:
            args = [a.strip() for a in m.group(2).split(",")]
            scenes_fixed[args[0] if m.group(1) else args[1]] = idx
            idx += 1
    actors: Dict[str, int] = {}
    idx = 0
    for line in open(os.path.join(inc, "tables/actor_table.h")):
        m = re.match(r"\s*(?:/\*.*?\*/\s*)?DEFINE_ACTOR(_INTERNAL|_UNSET)?\(([^)]*)", line)
        if m:
            args = [a.strip() for a in m.group(2).split(",")]
            name = args[0] if m.group(1) == "_UNSET" else args[1]
            if name in actors: continue          # listed twice, once for each game version (actor 0x4E)
            actors[name] = idx
            idx += 1
    gamestates: Dict[str, int] = {}
    for line in open(os.path.join(inc, "tables/gamestate_table.h")):
        m = re.match(r"\s*(?:/\*.*?\*/\s*)?DEFINE_GAMESTATE(_INTERNAL)?\(([^)]*)", line)
        if m:
            gamestates[m.group(2).split(",")[1].strip()] = len(gamestates)
    entr_scenes = _enum_from_comments(os.path.join(inc, "z64scene.h"), "ENTR_SCENE_")
    items = _enum_from_comments(os.path.join(inc, "z64item.h"), "ITEM_")
    slots = _enum_from_comments(os.path.join(inc, "z64item.h"), "SLOT_")
    quest = _enum_from_comments(os.path.join(inc, "z64item.h"), "QUEST_")
    cats = _enum_from_comments(os.path.join(inc, "z64actor.h"), "ACTORCAT_")
    masks = _enum_from_comments(os.path.join(inc, "z64player.h"), "PLAYER_MASK_")
    forms = _enum_from_comments(os.path.join(inc, "z64player.h"), "PLAYER_FORM_")

    # sSceneEntranceTable is a static with no entry in variables.txt. z_scene_table.c's data
    # (gSceneTable, then every entrance row and spawn-pointer array, then sSceneEntranceTable)
    # is covered by the one symbol gSceneTable; its stated size must equal the sum of the parts
    # (up to 16-byte padding), which both locates the table and checks the parsed row counts.
    etab = _entrance_table(decomp, scenes_fixed, entr_scenes)
    n_rows = sum(len(layer) for e in etab for layer in e["spawns"])
    n_ptrs = sum(len(e["spawns"]) for e in etab)
    parts = len(scenes_fixed) * records["SceneTableEntry"].size + 4 * n_rows + 4 * n_ptrs
    total = parts + len(etab) * records["SceneEntranceTableEntry"].size
    stated = int(re.search(r"gSceneTable = 0x[0-9A-F]+; // size:0x([0-9A-F]+)",
                           open(os.path.join(decomp, "tools/disasm/n64-us/variables.txt")).read()).group(1), 16)
    derived = {"sSceneEntranceTable": {
        "addr": syms["gSceneTable"] + parts,
        "how": "gSceneTable + sizeof(scene table) + all entrance rows and spawn pointer arrays",
        "size_check": {"sum_of_parts": total, "gSceneTable_symbol_size": stated,
                       "consistent": (total + 0xF) & ~0xF == stated},
        "verified_against_rom": False}}

    doc = {
        "meta": {
            "game": "The Legend of Zelda: Majora's Mask, N64 US (decomp version tag n64-us)",
            "generator": "ramap.py --generate",
            "decomp_commit": subprocess.run(["git", "-C", decomp, "rev-parse", "HEAD"], capture_output=True,
                                            text=True).stdout.strip(),
            "abi": "clang -target mips-linux-gnu -mabi=32 (big-endian, ILP32)",
            "stubbed_generated_headers": stubbed,
        },
        "verification": {
            "fields_mapped": len(fields),
            "clang_offsetof_sizeof_asserts_passed": 2 * len(assert_entries),
            "fields_whose_top_member_matches_header_comment": comment_confirmed,
            "header_comment_crosscheck_all_structs": {k: v for k, v in comment_check.items() if k != "mismatches"},
            "header_comment_mismatches": comment_check["mismatches"],
            "struct_sizes_vs_symbol_table": _size_checks(decomp, records, len(actors), len(gamestates)),
        },
        "symbols": {s: syms[s] for s in SYMBOLS},
        "derived_symbols": derived,
        "functions": {s: syms[s] for s in FUNCTIONS},
        "bases": bases,
        "fields": fields,
        "struct_sizes": {b["struct"]: records[b["struct"]].size for b in BASES.values()},
        "constants": {
            "ARENA_NODE_MAGIC": 0x7373, "BGCHECK_Y_MIN": -32000.0, "ITEM_NONE": 0xFF,
            "TRANS_TRIGGER_OFF": 0, "TRANS_TRIGGER_START": 20, "TRANS_TRIGGER_END": -20,
            "CS_INDEX_FIRST_SCENE_LAYER": 0xFFF0, "NEXT_CS_INDEX_NONE": 0xFFEF,
            "KSEG0_BASE": 0x80000000, "RAM_SIZE": 0x800000,
        },
        "enums": {"scene": scenes_fixed, "actor": actors, "entrance_scene": entr_scenes, "item": items,
                  "slot": slots, "quest": quest, "actor_category": cats, "player_mask": masks,
                  "player_form": forms, "gamestate": gamestates},
        "player_state_flags": _player_flags(decomp),
        "player_overlay": _player_overlay(decomp, syms),
        "entrance_table": etab,
        "hardcoded_entrances": _hardcoded_entrances(decomp, entr_scenes),
    }
    with open(out_path, "w") as fh:
        json.dump(doc, fh, indent=1, sort_keys=False)
        fh.write("\n")
    return doc


# ---------------------------------------------------------------------------------------
# Runtime
# ---------------------------------------------------------------------------------------

class RamMap:
    def __init__(self, path: str = JSON_PATH):
        with open(path) as fh:
            self.doc = json.load(fh)
        self.fields: Dict[str, Dict[str, Any]] = self.doc["fields"]
        self.bases: Dict[str, Dict[str, Any]] = self.doc["bases"]
        self.symbols: Dict[str, int] = dict(self.doc["symbols"])
        for k, v in self.doc.get("derived_symbols", {}).items():
            self.symbols[k] = v["addr"]
        self.functions: Dict[str, int] = self.doc["functions"]
        self.const: Dict[str, Any] = self.doc["constants"]
        self.enums: Dict[str, Dict[str, int]] = self.doc["enums"]
        self._names: Dict[str, Dict[int, str]] = {}

    def f(self, key: str) -> Dict[str, Any]:
        return self.fields[key]

    def off(self, key: str) -> int:
        return self.fields[key]["offset"]

    def size(self, struct_name: str) -> int:
        return self.doc["struct_sizes"][struct_name]

    def static_addr(self, base: str) -> int:
        return self.bases[base]["addr"]

    def name(self, enum: str, value: int) -> str:
        if enum not in self._names:
            self._names[enum] = {}
            for k, v in self.enums[enum].items():
                self._names[enum].setdefault(v, k)
        return self._names[enum].get(value, f"{enum}#{value:#x}")

    def player_func(self, vram: int) -> str:
        """Name of the Player overlay function at this (un-relocated) address."""
        po = self.doc["player_overlay"]
        if not (po["vram_start"] <= vram < po["vram_end"]):
            return f"{vram:#010x} (outside the player overlay)"
        import bisect
        addrs = [a for a, _ in po["functions"]]
        i = bisect.bisect_right(addrs, vram) - 1
        if i < 0:
            return f"{vram:#010x}"
        a, n = po["functions"][i]
        return n if a == vram else f"{n}+{vram - a:#x}"

    def flag(self, name: str) -> int:
        return 1 << self.doc["player_state_flags"][name]["bit"]

    # -- decoding ------------------------------------------------------------------------
    def decode(self, key: str, raw: bytes) -> Any:
        e = self.fields[key]
        fmt, count, kind = e["fmt"], e["count"], e["kind"]
        if kind == "bytes":
            return bytes(raw[: e["size"]])
        vals = struct.unpack(">" + fmt * count, raw[: e["size"]])
        if kind == "vec":
            vecs = [tuple(vals[i:i + 3]) for i in range(0, len(vals), 3)]
            return vecs[0] if count == 1 else vecs
        if count == 1:
            return vals[0]
        return list(vals)

    def encode(self, key: str, value: Any) -> bytes:
        e = self.fields[key]
        fmt, count, kind = e["fmt"], e["count"], e["kind"]
        if kind == "bytes":
            return bytes(value)
        if kind == "vec":
            flat = list(value) if count == 1 else [c for v in value for c in v]
            return struct.pack(">" + fmt * count, *flat)
        if count == 1:
            return struct.pack(">" + fmt, value)
        return struct.pack(">" + fmt * count, *value)

    def read(self, ram, key: str, base_addr: Optional[int] = None) -> Any:
        """Read one mapped field. `base_addr` is required for pointer/template bases."""
        e = self.fields[key]
        b = self.bases[e["base"]]
        if base_addr is None:
            if b["kind"] != "static":
                raise ValueError(f"{key}: base {e['base']} is not static, pass base_addr")
            base_addr = b["addr"]
        return self.decode(key, ram.read(base_addr + e["offset"], e["size"]))

    def write(self, ram, key: str, value: Any, base_addr: Optional[int] = None) -> None:
        e = self.fields[key]
        b = self.bases[e["base"]]
        if base_addr is None:
            base_addr = b["addr"]
        ram.write(base_addr + e["offset"], self.encode(key, value))

    def keys(self, base: str) -> List[str]:
        return [k for k, e in self.fields.items() if e["base"] == base]


_default: Optional[RamMap] = None


def default_map() -> RamMap:
    global _default
    if _default is None:
        _default = RamMap()
    return _default


if __name__ == "__main__":
    if "--generate" in sys.argv:
        doc = generate()
        print(json.dumps(doc["verification"], indent=1))
        print("wrote", JSON_PATH, os.path.getsize(JSON_PATH), "bytes")
    else:
        m = RamMap()
        print(len(m.fields), "fields;", ", ".join(f"{k}={v:#x}" for k, v in m.symbols.items()))
