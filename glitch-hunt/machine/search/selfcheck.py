"""First thing to run once a real ROM is up in the emulator: does RAM look the way the map says?

    from selfcheck import selfcheck, format_report
    print(format_report(selfcheck(adapter)))      # with the game in normal gameplay

Every assumption in ramap.json that could only be derived, not observed, is tested here
against live RAM: the fixed addresses (by looking for function prologues where functions
should start), how the PlayState and Player are found, the arena node layout, the Player
code overlay relocation, the derived address of the entrance table (and that the table
parsed from the decompilation equals the one in RAM), and that controller input sent
through step() arrives in the game. Nothing below has been run on the real game yet.
"""
from __future__ import annotations

import struct
from typing import Any, Dict, List, Optional

from ramap import RamMap, default_map
from ramio import BTN_DRIGHT, Pad, is_ram_ptr, u32
from snapshot import Snapshotter


def _row(name: str, ok: bool, detail: str) -> Dict[str, Any]:
    return {"check": name, "ok": bool(ok), "detail": detail}


def read_entrance_table(ram, m: RamMap) -> List[List[List[List[int]]]]:
    """sSceneEntranceTable as it is in RAM, shaped like ramap.json's entrance_table spawns.
    Row counts are not stored in RAM (tableCount is the number of spawns), so the layer
    count of each spawn is taken from the map and only those rows are compared."""
    base = m.symbols["sSceneEntranceTable"]
    esz = m.size("SceneEntranceTableEntry")
    out = []
    for i, e in enumerate(m.doc["entrance_table"]):
        table = u32(ram, base + i * esz + m.off("scene_entrance.table"))
        spawns = []
        if e["spawns"] and is_ram_ptr(table):
            for j, layers in enumerate(e["spawns"]):
                p = u32(ram, table + 4 * j)
                rows = []
                if is_ram_ptr(p):
                    raw = ram.read(p, 4 * len(layers))
                    rows = [list(struct.unpack_from(">bbH", raw, 4 * k)) for k in range(len(layers))]
                spawns.append(rows)
        out.append(spawns)
    return out


def selfcheck(ram, ramap: Optional[RamMap] = None, probe_input: bool = True) -> List[Dict[str, Any]]:
    m = ramap or default_map()
    sn = Snapshotter(ram, m)
    res: List[Dict[str, Any]] = []

    # 1. is this the build the addresses are for? functions should start with "addiu sp, sp, -N"
    bad = []
    for fn in ("Play_Main", "Play_Init", "Play_Update", "Actor_Spawn"):
        w = u32(ram, m.functions[fn])
        if w >> 16 != 0x27BD or not w & 0x8000:
            bad.append(f"{fn}@{m.functions[fn]:#010x}={w:#010x}")
    res.append(_row("code addresses (function prologues)", not bad, "all 4 look like function starts" if not bad
                    else "not function starts: " + ", ".join(bad) + " (wrong ROM version, or code not loaded yet)"))

    snap = sn.take(0)
    # 2. PlayState
    res.append(_row("PlayState found through sEffectContext.play", snap.in_play,
                    f"PlayState at {snap.play['addr']:#010x}" if snap.in_play
                    else f"game state is {snap.game_state['kind']}; run this during normal gameplay"))
    if not snap.in_play:
        return res
    node = snap.arenas["system_arena"].node_containing(snap.play["addr"])
    ok = node is not None and not node.is_free and node.data == snap.play["addr"] and node.size >= m.size("PlayState")
    res.append(_row("PlayState is a system-arena block of the right size", ok,
                    f"block {node.addr:#010x} size {node.size:#x}, sizeof(PlayState) {m.size('PlayState'):#x}" if node
                    else "no system arena block contains it"))
    # 3. arenas
    for name, ai in snap.arenas.items():
        res.append(_row(f"{name} node list is well-formed", bool(ai.nodes) and not ai.errors,
                        f"{len(ai.nodes)} nodes" + (f"; first error: {ai.errors[0]}" if ai.errors else "")))
    # 4. player
    p = snap.player
    if p is None:
        res.append(_row("Player actor found", False, "actor list 2 is empty"))
        return res
    pa = snap.actor_by_addr()[p["addr"]]
    ok = pa.id == m.enums["actor"]["ACTOR_PLAYER"] and pa.update == m.functions["PlayerCall_Update"]
    res.append(_row("Player actor found (id 0, update = PlayerCall_Update)", ok,
                    f"at {p['addr']:#010x}, id {pa.id}, update {pa.update:#010x}"))
    node = snap.arenas["zelda_arena"].node_containing(p["addr"])
    ok = node is not None and node.data == p["addr"] and node.size >= m.size("Player")
    res.append(_row("Player is a ZeldaArena block of the right size", ok,
                    f"block size {node.size:#x}, sizeof(Player) {m.size('Player'):#x}" if node else "not in ZeldaArena"))
    ovl, po = p["overlay"], m.doc["player_overlay"]
    ok = (ovl["vramStart"] == po["vram_start"] and is_ram_ptr(ovl["loadedRamAddr"])
          and ovl["offset"] == (ovl["loadedRamAddr"] - ovl["vramStart"]) & 0xFFFFFFFF)
    res.append(_row("Player code overlay row in gKaleidoMgrOverlayTable", ok,
                    f"loaded at {ovl['loadedRamAddr']:#010x}, vram {ovl['vramStart']:#010x}"))
    name = p["actionFunc.name"]
    res.append(_row("Player.actionFunc resolves to a function start", "+" not in name and "(" not in name and name != "none", name))
    ok = p["transformation"] == snap.save["playerForm"] and 0 <= p["transformation"] <= 4
    res.append(_row("Player form agrees with the save context", ok,
                    f"player {p['transformation']}, save {snap.save['playerForm']}"))
    # 5. save context
    newf = bytes(snap.save["newf"][:6]) if not isinstance(snap.save["newf"], bytes) else snap.save["newf"][:6]
    res.append(_row("save context holds a loaded file ('ZELDA3' marker)", newf == b"ZELDA3", repr(newf)))
    ok = 0 < snap.save["health"] <= snap.save["healthCapacity"] <= 0x140 and snap.save["day"] in (0, 1, 2, 3)
    res.append(_row("health, capacity and day are plausible", ok,
                    f"health {snap.save['health']:#x}/{snap.save['healthCapacity']:#x}, day {snap.save['day']}"))
    # 6. scene data
    sc = snap.scene
    res.append(_row("scene collision readable from RAM", bool(sc and sc.polys and sc.floors),
                    f"{len(sc.polys)} polygons, {len(sc.floors)} floors, {len(sc.vertices)} vertices" if sc else "no collision header"))
    if sc:
        valid = [e for e in sc.exits if m.doc["entrance_table"][(e >> 9) & 0x7F]["spawns"]] if all((e >> 9) < 0x6E for e in sc.exits) else []
        res.append(_row("scene exit list looks like entrances", bool(sc.exits) and len(valid) == len(sc.exits),
                        f"{[hex(e) for e in sc.exits]} (length from {sc.exit_count_source}); a scene with no exits fails this harmlessly"))
        x, y, z = p["actor.world.pos"]
        fl = sc.floor_heights_at(x, z)
        near = [f for f in fl if abs(f - p["actor.floorHeight"]) < 2.0]
        res.append(_row("our floor height under the player matches the game's (stand on static ground)", bool(near),
                        f"ours {sorted(round(f, 1) for f in fl)[:5]}, game's {p['actor.floorHeight']:.1f}"))
    # 7. entrance table
    want = [e["spawns"] for e in m.doc["entrance_table"]]
    got = read_entrance_table(ram, m)
    diffs = [i for i, (a, b) in enumerate(zip(want, got)) if a != b]
    res.append(_row("entrance table in RAM equals the one parsed from the decompilation", not diffs,
                    f"all {len(want)} entries equal (table at {m.symbols['sSceneEntranceTable']:#010x})" if not diffs
                    else f"{len(diffs)} entries differ, first index {diffs[0]:#x}: derived table address is wrong or parse error"))
    # 8. input reaches the game (advances the emulator by a few frames)
    if probe_input:
        state = ram.save_state()
        seen = False
        for _ in range(4):
            ram.step(Pad(BTN_DRIGHT))
            play = sn.find_play()
            if play is not None and m.read(ram, "play.state.input[0].cur.button", play) & BTN_DRIGHT:
                seen = True
                break
        ram.load_state(state)
        res.append(_row("controller input sent through step() arrives in the game", seen,
                        "D-pad right seen in play.state.input[0].cur.button" if seen else "not seen within 4 frames"))
    return res


def format_report(rows: List[Dict[str, Any]]) -> str:
    lines = [f"[{'ok' if r['ok'] else 'FAIL'}] {r['check']}: {r['detail']}" for r in rows]
    lines.append(f"{sum(r['ok'] for r in rows)}/{len(rows)} checks passed")
    return "\n".join(lines)


if __name__ == "__main__":
    from fakegame import FakeGame
    print("FAKE RAM (test plumbing only, not the game):")
    print(format_report(selfcheck(FakeGame().ram)))
