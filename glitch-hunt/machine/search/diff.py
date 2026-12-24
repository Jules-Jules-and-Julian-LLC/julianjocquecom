"""Describe in plain words what changed between two GameSnapshots."""
from __future__ import annotations

from typing import Any, Dict, List, Optional

from ramap import RamMap, default_map
from snapshot import GameSnapshot, N_ITEM_SLOTS

TIME_PER_FRAME_MAX = 40        # normal clock speed is 3 units per frame; anything above this is a jump
TELEPORT_DISTANCE = 150.0      # units moved in one frame that no normal movement reaches


def clock(t: int) -> str:
    minutes = int((t & 0xFFFF) * 1440 / 0x10000)
    return f"{minutes // 60:02d}:{minutes % 60:02d}"


def _hex(v: int, width: int = 8) -> str:
    return f"0x{v & (16 ** width - 1):0{width}X}"


def _bits(old: int, new: int) -> (List[int], List[int]):
    gained = [i for i in range(32) if (new >> i) & 1 and not (old >> i) & 1]
    lost = [i for i in range(32) if (old >> i) & 1 and not (new >> i) & 1]
    return gained, lost


def _slot_name(m: RamMap, index: int) -> str:
    return m.name("slot", index).replace("SLOT_", "").lower()


def _item_name(m: RamMap, value: int) -> str:
    return "empty" if value == 0xFF else m.name("item", value).replace("ITEM_", "").lower()


def _flag_names(m: RamMap, reg: int, bits: List[int]) -> str:
    table = {(v["reg"], v["bit"]): k for k, v in m.doc["player_state_flags"].items()}
    return ", ".join(table.get((reg, b), f"bit {b}") for b in bits)


def _byte_bits(name: str, old: bytes, new: bytes, out: List[str], limit: int = 8):
    n = 0
    for i, (a, b) in enumerate(zip(old, new)):
        if a == b:
            continue
        for bit in range(8):
            if (a ^ b) >> bit & 1:
                n += 1
                if n <= limit:
                    out.append(f"{name}[{i}] bit {bit} {'set' if b >> bit & 1 else 'cleared'}")
    if n > limit:
        out.append(f"...and {n - limit} more {name} bits changed")


def describe(prev: GameSnapshot, cur: GameSnapshot, ramap: Optional[RamMap] = None) -> List[str]:
    m = ramap or default_map()
    out: List[str] = []
    ps, cs = prev.save, cur.save

    if prev.crashed != cur.crashed and cur.crashed:
        out.append(f"the emulator reports a crash: {cur.crashed}")
    if prev.in_play != cur.in_play:
        out.append("left gameplay (the running game state is no longer Play)" if prev.in_play
                   else "entered gameplay (Play game state is running)")

    # ---- save context
    if ps["entrance"] != cs["entrance"]:
        out.append(f"entrance changed from {_hex(ps['entrance'], 4)} to {_hex(cs['entrance'], 4)}")
    if ps["cutsceneIndex"] != cs["cutsceneIndex"]:
        out.append(f"cutscene index changed from {_hex(ps['cutsceneIndex'], 4)} to {_hex(cs['cutsceneIndex'], 4)}")
    if ps["day"] != cs["day"]:
        out.append(f"day changed from {ps['day']} to {cs['day']}")
    dt = (cs["time"] - ps["time"]) & 0xFFFF
    frames = max(1, cur.frame - prev.frame)
    if dt > TIME_PER_FRAME_MAX * frames and dt < 0x10000 - TIME_PER_FRAME_MAX * frames:
        out.append(f"clock jumped from {clock(ps['time'])} to {clock(cs['time'])}")
    elif dt >= 0x10000 - TIME_PER_FRAME_MAX * frames and dt != 0:
        out.append(f"clock ran backwards from {clock(ps['time'])} to {clock(cs['time'])}")
    if ps["playerForm"] != cs["playerForm"]:
        out.append(f"saved form changed from {m.name('player_form', ps['playerForm'])} "
                   f"to {m.name('player_form', cs['playerForm'])}")
    for key, label in (("health", "health"), ("healthCapacity", "heart capacity"), ("magic", "magic"),
                       ("rupees", "rupees"), ("magicLevel", "magic level"), ("doubleDefense", "double defense"),
                       ("defenseHearts", "defense hearts"), ("skullTokenCount", "skull token count"),
                       ("respawnFlag", "respawn flag"), ("gameMode", "game mode"), ("sceneLayer", "scene layer"),
                       ("timeSpeedOffset", "time speed offset"), ("nextCutsceneIndex", "next cutscene index"),
                       ("equippedMask", "equipped mask (save)"), ("isMagicAcquired", "magic acquired flag")):
        if ps[key] != cs[key]:
            out.append(f"{label} changed from {ps[key]} to {cs[key]}")
    for i, (a, b) in enumerate(zip(ps["items"], cs["items"])):
        if a != b:
            out.append(f"item slot {_slot_name(m, i)}: {_item_name(m, a)} -> {_item_name(m, b)}")
    for i, (a, b) in enumerate(zip(ps["masks"], cs["masks"])):
        if a != b:
            out.append(f"mask slot {_slot_name(m, i + N_ITEM_SLOTS)}: {_item_name(m, a)} -> {_item_name(m, b)}")
    for i, (a, b) in enumerate(zip(ps["ammo"], cs["ammo"])):
        if a != b:
            out.append(f"ammo for slot {_slot_name(m, i)} changed from {a} to {b}")
    if ps["questItems"] != cs["questItems"]:
        g, l = _bits(ps["questItems"], cs["questItems"])
        qn = lambda b: m.name("quest", b).replace("QUEST_", "").lower() if b < 28 else f"heart-piece counter bit {b - 28}"
        if g:
            out.append("quest items gained: " + ", ".join(qn(b) for b in g))
        if l:
            out.append("quest items lost: " + ", ".join(qn(b) for b in l))
    if ps["upgrades"] != cs["upgrades"]:
        out.append(f"upgrades word changed from {_hex(ps['upgrades'])} to {_hex(cs['upgrades'])}")
    if ps["equipment"] != cs["equipment"]:
        out.append(f"equipment (sword/shield) changed from {_hex(ps['equipment'], 4)} to {_hex(cs['equipment'], 4)}")
    _byte_bits("weekEventReg", ps["weekEventReg"], cs["weekEventReg"], out)
    _byte_bits("eventInf", ps["eventInf"], cs["eventInf"], out)
    for i, (a, b) in enumerate(zip(ps["respawn"], cs["respawn"])):
        if a != b:
            out.append(f"respawn data {i} changed (entrance {_hex(a['entrance'], 4)} -> {_hex(b['entrance'], 4)}, "
                       f"position {tuple(round(c) for c in a['pos'])} -> {tuple(round(c) for c in b['pos'])})")
    if ps["permanentSceneFlags"] != cs["permanentSceneFlags"]:
        out.append("permanent scene flags changed")
    if ps["cycleSceneFlags"] != cs["cycleSceneFlags"]:
        out.append("cycle scene flags changed")

    # ---- play state
    pp, cp = prev.play, cur.play
    if pp and cp:
        if pp["addr"] != cp["addr"]:
            out.append(f"the PlayState moved from {_hex(pp['addr'])} to {_hex(cp['addr'])}")
        if pp["sceneId"] != cp["sceneId"]:
            out.append(f"scene changed from {m.name('scene', pp['sceneId'])} to {m.name('scene', cp['sceneId'])}")
        if pp["roomCtx.curRoom.num"] != cp["roomCtx.curRoom.num"]:
            out.append(f"room changed from {pp['roomCtx.curRoom.num']} to {cp['roomCtx.curRoom.num']}")
        if pp["transitionTrigger"] != cp["transitionTrigger"]:
            names = {0: "off", 20: "start", -20: "end"}
            t = cp["transitionTrigger"]
            extra = f", next entrance {_hex(cp['nextEntrance'], 4)}" if t == 20 else ""
            out.append(f"transition trigger went {names.get(pp['transitionTrigger'], pp['transitionTrigger'])} -> "
                       f"{names.get(t, t)}{extra}")
        elif pp["nextEntrance"] != cp["nextEntrance"]:
            out.append(f"next entrance changed from {_hex(pp['nextEntrance'], 4)} to {_hex(cp['nextEntrance'], 4)}")
        for key, label in (("csCtx.state", "cutscene state"), ("msgCtx.msgMode", "message mode"),
                           ("pauseCtx.state", "pause state"), ("gameOverCtx.state", "game-over state"),
                           ("pauseCtx.debugEditor", "debug editor"), ("haltAllActors", "halt-all-actors flag"),
                           ("transitionMode", "transition mode")):
            if pp[key] != cp[key]:
                out.append(f"{label} changed from {pp[key]} to {cp[key]}")
        if pp["msgCtx.currentTextId"] != cp["msgCtx.currentTextId"] and cp["msgCtx.msgMode"]:
            out.append(f"text box {_hex(cp['msgCtx.currentTextId'], 4)} is showing")
        for key, label in (("actorCtx.sceneFlags.switches", "switch flag"),
                           ("actorCtx.sceneFlags.collectible", "collectible flag")):
            for w, (a, b) in enumerate(zip(pp[key], cp[key])):
                g, l = _bits(a, b)
                for bit in g:
                    out.append(f"{label} {w * 32 + bit} set")
                for bit in l:
                    out.append(f"{label} {w * 32 + bit} cleared")
        for key, label in (("actorCtx.sceneFlags.chest", "chest flag"),
                           ("actorCtx.sceneFlags.clearedRoom", "room-clear flag")):
            g, l = _bits(pp[key], cp[key])
            for bit in g:
                out.append(f"{label} {bit} set")
            for bit in l:
                out.append(f"{label} {bit} cleared")

    # ---- player
    a, b = prev.player, cur.player
    if a and b:
        pa, pb = a["actor.world.pos"], b["actor.world.pos"]
        dist = sum((x - y) ** 2 for x, y in zip(pa, pb)) ** 0.5
        if dist > TELEPORT_DISTANCE * frames:
            out.append(f"player jumped {dist:.0f} units in {frames} frame(s): "
                       f"{tuple(round(c, 1) for c in pa)} -> {tuple(round(c, 1) for c in pb)}")
        for reg in (1, 2, 3):
            k = f"stateFlags{reg}"
            if a[k] != b[k]:
                g, l = _bits(a[k], b[k])
                if g:
                    out.append(f"player state {reg} set: {_flag_names(m, reg, g)}")
                if l:
                    out.append(f"player state {reg} cleared: {_flag_names(m, reg, l)}")
        if a["actionFunc"] != b["actionFunc"]:
            out.append(f"player action changed from {a.get('actionFunc.name', _hex(a['actionFunc']))} "
                       f"to {b.get('actionFunc.name', _hex(b['actionFunc']))}")
        if a["transformation"] != b["transformation"]:
            out.append(f"player form changed from {m.name('player_form', a['transformation'])} "
                       f"to {m.name('player_form', b['transformation'])}")
        if a["currentMask"] != b["currentMask"]:
            out.append(f"worn mask changed from {m.name('player_mask', a['currentMask'])} "
                       f"to {m.name('player_mask', b['currentMask'])}")
        names = cur.actor_by_addr()
        for key, label in (("heldActor", "held actor"), ("talkActor", "talk actor"), ("rideActor", "ridden actor"),
                           ("focusActor", "focus actor"), ("interactRangeActor", "interact-range actor")):
            if a[key] != b[key]:
                def nm(p):
                    if not p:
                        return "none"
                    return f"{names[p].name} at {_hex(p)}" if p in names else f"{_hex(p)} (not a live actor)"
                out.append(f"{label} changed from {nm(a[key])} to {nm(b[key])}")
        if a["getItemId"] != b["getItemId"]:
            out.append(f"get-item id changed from {a['getItemId']} to {b['getItemId']}")
        if a["actor.floorPoly"] != b["actor.floorPoly"] and (not a["actor.floorPoly"] or not b["actor.floorPoly"]):
            out.append("player lost its floor polygon" if not b["actor.floorPoly"] else "player found a floor polygon")
        if (a["invincibilityTimer"] == 0) != (b["invincibilityTimer"] == 0):
            out.append(f"invincibility timer went from {a['invincibilityTimer']} to {b['invincibilityTimer']}")
    elif a and not b:
        out.append("the Player actor is gone")
    elif b and not a:
        out.append("the Player actor appeared")

    # ---- actors
    old, new = prev.actor_by_addr(), cur.actor_by_addr()
    born = [x for p, x in new.items() if p not in old or old[p].ident() != x.ident()]
    died = [x for p, x in old.items() if p not in new or new[p].ident() != x.ident()]
    for x in born[:10]:
        out.append(f"actor spawned: {x.name} (params {_hex(x.params, 4)}) at {_hex(x.addr)}")
    for x in died[:10]:
        out.append(f"actor removed: {x.name} (params {_hex(x.params, 4)}) at {_hex(x.addr)}")
    if len(born) > 10 or len(died) > 10:
        out.append(f"({len(born)} actors spawned and {len(died)} removed in total)")

    # ---- arenas
    for name, ai in cur.arenas.items():
        before = prev.arenas.get(name)
        if ai.errors and (before is None or not before.errors):
            out.append(f"{name} heap became inconsistent: {ai.errors[0]}")
    return out


def summarize(seq: List[GameSnapshot], ramap: Optional[RamMap] = None) -> List[str]:
    """Change log of a whole trajectory: 'frame N: ...' lines."""
    lines = []
    for a, b in zip(seq, seq[1:]):
        for d in describe(a, b, ramap):
            lines.append(f"frame {b.frame}: {d}")
    return lines
