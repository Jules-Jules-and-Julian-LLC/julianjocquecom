"""Detectors for "something that should not happen".

Each oracle is a function  (sequence of GameSnapshot, OracleContext) -> list of Hit.
A Hit carries the frame, a one-line summary in plain words and the evidence (raw values)
needed to judge it. Oracles never raise on odd data: odd data is what they are for.

Scene facts that only the ROM has (collision mesh, bounds, exit list) come from
snapshot.SceneData, which is read out of RAM after the scene loads. The entrance table and
the list of destinations written directly in game code come from ramap.json (extracted
from the decompilation's C source, not from a ROM).

Thresholds live in OracleContext.tune. None of them has been checked against the running
game yet (no ROM was available when this was written); see README.md.
"""
from __future__ import annotations

from dataclasses import dataclass, field
from typing import Any, Callable, Dict, Iterable, List, Optional, Sequence, Tuple

from ramap import RamMap, default_map
from snapshot import GameSnapshot, N_ITEM_SLOTS

BGCHECK_SCENE = 50      # floorBgId value meaning "the scene's static collision" (BG_ACTOR_MAX)

DEFAULT_TUNE: Dict[str, Any] = {
    "gain_window": 40,            # frames before a gain in which a get-item/text/cutscene state explains it
    "oob_frames": 20,             # consecutive frames out of bounds before reporting
    "oob_margin": 50.0,           # units outside the collision bounding box
    "below_floor_margin": 50.0,   # units below the lowest floor under the player
    "stale_frames": 6,            # consecutive snapshots a player pointer must stay bad (6 = 2 game frames)
    "arena_frames": 2,            # consecutive snapshots a heap/list inconsistency must persist (a snapshot
                                  # can land in the middle of a malloc or a list edit)
    "hang_frames": 120,           # emulator frames with no game-state frame counter progress
    "state_frames": 60,           # consecutive frames an incompatible state pair must persist
    "form_frames": 180,           # frames player form may differ from the saved form (transform cutscene)
    "night_frames": 120,          # frames isNight may disagree with the clock
    "scene_mismatch_frames": 30,
    "legal_days": (0, 1, 2, 3),
    "legal_time_speed_offsets": (-2, 0),
    "report_actor_links": False,  # dangling parent/child links between non-player actors (common, noisy)
}


@dataclass
class Hit:
    oracle: str
    frame: int
    severity: str          # "high" | "medium" | "low"
    summary: str
    evidence: Dict[str, Any] = field(default_factory=dict)

    def to_jsonable(self) -> Dict[str, Any]:
        return {"oracle": self.oracle, "frame": self.frame, "severity": self.severity,
                "summary": self.summary, "evidence": self.evidence}

    def key(self) -> Tuple[str, str]:
        return (self.oracle, self.summary.split(":")[0])


@dataclass
class OracleContext:
    ramap: RamMap = field(default_factory=default_map)
    tune: Dict[str, Any] = field(default_factory=lambda: dict(DEFAULT_TUNE))
    _entr: Optional[List[Dict[str, Any]]] = None
    _hard: Optional[set] = None

    def flag(self, name: str) -> int:
        return self.ramap.flag(name)

    @property
    def entrance_table(self) -> List[Dict[str, Any]]:
        if self._entr is None:
            self._entr = self.ramap.doc["entrance_table"]
        return self._entr

    @property
    def hardcoded(self) -> set:
        if self._hard is None:
            self._hard = {int(k, 16) for k in self.ramap.doc["hardcoded_entrances"]}
        return self._hard

    def entrance_lookup(self, entrance: int) -> Tuple[Optional[List[int]], str]:
        """([sceneId, spawn, flags] or None, reason it is invalid)."""
        scene, spawn, layer = (entrance >> 9) & 0x7F, (entrance >> 4) & 0x1F, entrance & 0xF
        tbl = self.entrance_table
        if scene >= len(tbl):
            return None, f"entrance scene index {scene:#x} is past the end of the entrance table ({len(tbl):#x} entries)"
        spawns = tbl[scene]["spawns"]
        if not spawns:
            return None, f"entrance scene index {scene:#x} is an empty entry of the entrance table"
        if spawn >= len(spawns):
            return None, f"spawn {spawn} does not exist for {tbl[scene]['name']} ({len(spawns)} spawns)"
        if layer >= len(spawns[spawn]):
            return None, (f"layer {layer} reads past the {len(spawns[spawn])}-entry row for "
                          f"{tbl[scene]['name']} spawn {spawn}")
        return spawns[spawn][layer], ""


def _hx(v: int, w: int = 4) -> str:
    return f"0x{v & (16 ** w - 1):0{w}X}"


def _runs(seq: Sequence[GameSnapshot], pred: Callable[[GameSnapshot], Any], min_len: int) -> List[Tuple[int, int, Any]]:
    """(index where a run reached min_len, run start index, pred value) once per run."""
    out, start, val = [], None, None
    for i, s in enumerate(seq):
        v = pred(s)
        if v:
            if start is None:
                start, val = i, v
            if i - start + 1 == min_len:
                out.append((i, start, val))
        else:
            start = None
    return out


def _transitioning(s: GameSnapshot) -> bool:
    return bool(s.play and (s.play["transitionTrigger"] != 0 or s.play["transitionMode"] != 0))


# ---------------------------------------------------------------------------------------
# 1. transitions
# ---------------------------------------------------------------------------------------

def oracle_transition(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """Entrance/scene changes to places the current scene has no business sending you."""
    hits: List[Hit] = []
    T = ctx.tune
    for i in range(1, len(seq)):
        a, b = seq[i - 1], seq[i]
        if not (a.play and b.play):
            continue
        started = b.play["transitionTrigger"] == 20 and a.play["transitionTrigger"] != 20
        if started:
            dest = b.play["nextEntrance"]
            row, why = ctx.entrance_lookup(dest)
            scene = b.scene
            exits = scene.exits if scene else []
            respawns = {r["entrance"] for r in b.save["respawn"]}
            ev = {"next_entrance": _hx(dest), "from_scene": ctx.ramap.name("scene", b.play["sceneId"]),
                  "scene_exit_list": [_hx(e) for e in exits],
                  "exit_list_source": f"RAM at {scene.exit_list_addr:#010x}, length from {scene.exit_count_source}" if scene else "none",
                  "next_cutscene_index": _hx(b.save["nextCutsceneIndex"]),
                  "player_pos": list(b.pos() or ())}
            base = dest & 0xFFF0
            if row is None:
                hits.append(Hit("transition", b.frame, "high",
                                f"transition to an entrance that is not in the entrance table: {_hx(dest)} ({why})", ev))
            elif not (dest in exits or base in {e & 0xFFF0 for e in exits} or dest in respawns
                      or base in ctx.hardcoded or dest == b.save["entrance"]):
                ev["destination_scene"] = ctx.ramap.name("scene", abs(row[0]))
                hits.append(Hit("transition", b.frame, "high",
                                f"transition to {_hx(dest)}, which is not in this scene's exit list, not a respawn "
                                f"point and not a destination written anywhere in the game's code", ev))
            nci = b.save["nextCutsceneIndex"]
            quiet = a.play["csCtx.state"] == 0 and a.play["msgCtx.msgMode"] == 0
            if nci not in (0, 0xFFEF) and nci < 0xFFF0:
                hits.append(Hit("transition", b.frame, "high",
                                f"transition with an illegal next cutscene index: {_hx(nci)}", ev))
            elif nci >= 0xFFF0 and quiet and (a.player is None or a.player["csAction"] == 0):
                hits.append(Hit("transition", b.frame, "medium",
                                f"transition asks for cutscene layer {_hx(nci)} although no cutscene or text was running", ev))
        if a.save["entrance"] != b.save["entrance"] and not _transitioning(a) and not _transitioning(b) \
                and a.play["addr"] == b.play["addr"]:
            hits.append(Hit("transition", b.frame, "high",
                            f"saved entrance changed from {_hx(a.save['entrance'])} to {_hx(b.save['entrance'])} "
                            f"with no transition in progress",
                            {"before": _hx(a.save["entrance"]), "after": _hx(b.save["entrance"])}))
        ci = b.save["cutsceneIndex"] & 0xFFFFFFFF
        if ci != (a.save["cutsceneIndex"] & 0xFFFFFFFF) and not (ci == 0 or 0xFFF0 <= ci <= 0xFFFF):
            hits.append(Hit("transition", b.frame, "high", f"cutscene index took an illegal value: {_hx(ci, 8)}",
                            {"before": _hx(a.save["cutsceneIndex"], 8)}))

    def mismatch(s: GameSnapshot):
        if not s.play or _transitioning(s) or s.save["gameMode"] != 0:    # title screen / file select use -1
            return None
        row, _ = ctx.entrance_lookup(s.save["entrance"] & 0xFFFF)
        if row is None:
            return ("invalid", s.save["entrance"])
        if abs(row[0]) != s.play["sceneId"]:
            return ("scene", s.save["entrance"], abs(row[0]), s.play["sceneId"])
        return None
    for i, start, val in _runs(seq, mismatch, T["scene_mismatch_frames"]):
        if val[0] == "invalid":
            hits.append(Hit("transition", seq[start].frame, "high",
                            f"playing with a saved entrance that is not in the entrance table: {_hx(val[1])}",
                            {"entrance": _hx(val[1]), "scene": ctx.ramap.name("scene", seq[i].play["sceneId"])}))
        else:
            hits.append(Hit("transition", seq[start].frame, "high",
                            f"loaded scene does not match the saved entrance: entrance {_hx(val[1])} belongs to "
                            f"{ctx.ramap.name('scene', val[2])} but the scene is {ctx.ramap.name('scene', val[3])}",
                            {"entrance": _hx(val[1]), "expected_scene": val[2], "actual_scene": val[3]}))
    return hits


# ---------------------------------------------------------------------------------------
# 2. gains with no get-item event
# ---------------------------------------------------------------------------------------

def _gains(a: Dict[str, Any], b: Dict[str, Any], m: RamMap) -> List[Tuple[str, Any, Any]]:
    out = []
    for i, (x, y) in enumerate(zip(a["items"], b["items"])):
        if x == 0xFF and y != 0xFF:
            out.append((f"item {m.name('item', y)} in slot {m.name('slot', i)}", x, y))
    for i, (x, y) in enumerate(zip(a["masks"], b["masks"])):
        if x == 0xFF and y != 0xFF:
            out.append((f"mask {m.name('item', y)} in slot {m.name('slot', i + N_ITEM_SLOTS)}", x, y))
    qa, qb = a["questItems"], b["questItems"]
    for bit in range(28):
        if (qb >> bit) & 1 and not (qa >> bit) & 1:
            out.append((f"quest item {m.name('quest', bit)}", 0, 1))
    if (qb >> 28) & 0xF > (qa >> 28) & 0xF:
        out.append(("heart piece", (qa >> 28) & 0xF, (qb >> 28) & 0xF))
    if b["healthCapacity"] > a["healthCapacity"]:
        out.append(("heart container (health capacity)", a["healthCapacity"], b["healthCapacity"]))
    for key, label in (("doubleDefense", "double defense"), ("isMagicAcquired", "magic"),
                       ("isDoubleMagicAcquired", "double magic")):
        if b[key] and not a[key]:
            out.append((label, a[key], b[key]))
    if b["upgrades"] != a["upgrades"]:
        for shift in range(0, 30, 3):
            if (b["upgrades"] >> shift) & 7 > (a["upgrades"] >> shift) & 7:
                out.append((f"upgrade field at bit {shift}", (a["upgrades"] >> shift) & 7, (b["upgrades"] >> shift) & 7))
    ea, eb = a["equipment"], b["equipment"]
    for shift, label in ((0, "sword"), (4, "shield")):
        if (eb >> shift) & 0xF > (ea >> shift) & 0xF:
            out.append((f"{label} level", (ea >> shift) & 0xF, (eb >> shift) & 0xF))
    return out


def _acquiring(s: GameSnapshot, ctx: OracleContext) -> Optional[str]:
    """Why a gain at this frame would be legitimate, or None."""
    if not s.play or not s.player:
        return "not in gameplay (file load or game-state change)"
    if s.player["getItemId"] != 0:
        return f"get-item id {s.player['getItemId']} pending"
    if s.player["stateFlags1"] & ctx.flag("PLAYER_STATE1_400"):
        return "player is in the get-item state"
    if s.play["msgCtx.msgMode"] != 0:
        return f"text box {_hx(s.play['msgCtx.currentTextId'])} open"
    if s.play["csCtx.state"] != 0:
        return "cutscene running"
    if s.play["pauseCtx.debugEditor"] != 0:
        return "debug inventory editor open"
    return None


def oracle_unexplained_gain(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """An item, mask, song, heart or quest flag appeared with no get-item event around it."""
    hits: List[Hit] = []
    W = ctx.tune["gain_window"]
    for i in range(1, len(seq)):
        a, b = seq[i - 1], seq[i]
        if not (a.play and b.play) or a.save["fileNum"] != b.save["fileNum"]:
            continue
        gains = _gains(a.save, b.save, ctx.ramap)
        if not gains:
            continue
        reason = None
        for j in range(max(0, i - W), min(len(seq), i + 2)):
            reason = _acquiring(seq[j], ctx)
            if reason:
                break
        if reason:
            continue
        for what, old, new in gains:
            hits.append(Hit("unexplained_gain", b.frame, "high",
                            f"gained {what} with no get-item state, text box or cutscene in the previous {W} frames",
                            {"old": old, "new": new, "player_pos": list(b.pos() or ()),
                             "scene": ctx.ramap.name("scene", b.play["sceneId"]),
                             "action_func": f"{b.player['actionFunc']:#010x}",
                             "state_flags": [f"{b.player[f'stateFlags{n}']:#010x}" for n in (1, 2, 3)]}))
    return hits


# ---------------------------------------------------------------------------------------
# 3. out of bounds
# ---------------------------------------------------------------------------------------

def oracle_out_of_bounds(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """Player outside the scene's collision bounds, or under every floor, while not voiding out."""
    T = ctx.tune
    void_flag = ctx.flag("PLAYER_STATE2_80000000")       # documented as "Void-out"
    dead_flag = ctx.flag("PLAYER_STATE1_DEAD")

    def busy(s: GameSnapshot) -> bool:
        return (not s.play or not s.player or _transitioning(s) or s.save["respawnFlag"] != 0
                or bool(s.player["stateFlags2"] & void_flag) or bool(s.player["stateFlags1"] & dead_flag)
                or s.play["gameOverCtx.state"] != 0 or s.play["csCtx.state"] != 0)

    def outside(s: GameSnapshot):
        if busy(s):
            return None
        x, y, z = s.player["actor.world.pos"]
        lo, hi = s.play["colCtx.minBounds"], s.play["colCtx.maxBounds"]
        if lo == hi:
            return None
        mg = T["oob_margin"]
        if not (lo[0] - mg <= x <= hi[0] + mg and lo[1] - mg <= y and lo[2] - mg <= z <= hi[2] + mg):
            return {"pos": [x, y, z], "min_bounds": list(lo), "max_bounds": list(hi)}
        return None

    def below(s: GameSnapshot):
        if busy(s) or s.scene is None:
            return None
        x, y, z = s.player["actor.world.pos"]
        if s.player["actor.floorBgId"] != BGCHECK_SCENE and s.player["actor.floorPoly"]:
            return None                                   # standing over a moving platform's floor
        floors = s.scene.floor_heights_at(x, z)
        game_floor = s.player["actor.floorHeight"]
        no_floor = game_floor <= ctx.ramap.const["BGCHECK_Y_MIN"] + 1.0 and not s.player["actor.floorPoly"]
        if floors and y < min(floors) - T["below_floor_margin"]:
            return {"pos": [x, y, z], "static_floor_heights_here": sorted(floors)[:6], "game_floor_height": game_floor,
                    "game_found_no_floor": no_floor}
        if not floors and no_floor and s.scene.floors:
            return {"pos": [x, y, z], "static_floor_heights_here": [], "game_floor_height": game_floor,
                    "game_found_no_floor": True}
        return None

    hits: List[Hit] = []
    n = T["oob_frames"]
    for i, start, val in _runs(seq, outside, n):
        hits.append(Hit("out_of_bounds", seq[start].frame, "high",
                        f"player outside the scene's collision bounding box for {n}+ frames without voiding out",
                        dict(val, scene=ctx.ramap.name("scene", seq[start].play["sceneId"]),
                             collision_source="play->colCtx bounds read from RAM")))
    for i, start, val in _runs(seq, below, n):
        what = "below every floor" if val["static_floor_heights_here"] else "over no floor at all"
        hits.append(Hit("out_of_bounds", seq[start].frame, "high",
                        f"player {what} for {n}+ frames without voiding out",
                        dict(val, scene=ctx.ramap.name("scene", seq[start].play["sceneId"]),
                             collision_source=f"scene collision header read from RAM at {seq[start].scene.col_header:#010x}")))
    return hits


# ---------------------------------------------------------------------------------------
# 4. stale actor pointers
# ---------------------------------------------------------------------------------------

PLAYER_ACTOR_FIELDS = ("heldActor", "talkActor", "rideActor", "focusActor", "interactRangeActor", "csActor",
                       "autoLockOnActor", "zoraBoomerangActor", "tatlActor", "actor.parent", "actor.child")


def _classify_ptr(s: GameSnapshot, ptr: int) -> Optional[str]:
    """None if ptr is a live actor; otherwise what it points at."""
    live = s.actor_by_addr()
    if ptr in live:
        return None
    arena = s.arenas.get("zelda_arena")
    if arena is None or not arena.nodes:
        return None                 # no heap information in this snapshot: cannot judge
    node = arena.node_containing(ptr)
    if node is None:
        lo, hi = arena.span()
        return f"an address outside the actor heap ({lo:#010x}..{hi:#010x})"
    if node.is_free:
        return f"freed heap memory (free block at {node.addr:#010x}, size {node.size:#x})"
    if node.data != ptr:
        return f"the middle of a heap block (block data starts at {node.data:#010x})"
    return f"a heap block that is not a live actor (reused memory, block size {node.size:#x})"


def oracle_stale_actor_pointer(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """Actor pointer fields that point at freed or reused heap memory."""
    hits: List[Hit] = []
    need = ctx.tune["stale_frames"]
    bad_run: Dict[Tuple[int, str], int] = {}
    reported: set = set()
    last: Dict[Tuple[int, str], Tuple[int, Tuple[int, int, int]]] = {}
    for s in seq:
        if not s.play:
            bad_run.clear()
            last.clear()
            continue
        live = s.actor_by_addr()
        holders: List[Tuple[int, str, str, int, str]] = []    # holder addr, holder name, field, ptr, severity
        if s.player:
            for f in PLAYER_ACTOR_FIELDS:
                holders.append((s.player["addr"], "Player", f, s.player[f], "high"))
        if ctx.tune["report_actor_links"]:
            for a in s.actors:
                if a.category != 2:
                    holders.append((a.addr, a.name, "parent", a.parent, "low"))
                    holders.append((a.addr, a.name, "child", a.child, "low"))
        current = set()
        for haddr, hname, fname, ptr, sev in holders:
            key = (haddr, fname)
            if not ptr:
                last.pop(key, None)
                continue
            # reuse: same field, same pointer value, but a different actor lives there now
            if ptr in live:
                ident = live[ptr].ident()
                prev = last.get(key)
                if prev and prev[0] == ptr and prev[1] != ident and (key, ptr, "reuse") not in reported:
                    reported.add((key, ptr, "reuse"))
                    hits.append(Hit("stale_actor_pointer", s.frame, sev,
                                    f"{hname}.{fname} still holds {ptr:#010x}, but a different actor now lives there "
                                    f"(was actor id {prev[1][0]:#x}, now {live[ptr].name})",
                                    {"holder": f"{haddr:#010x}", "pointer": f"{ptr:#010x}",
                                     "was": {"id": prev[1][0], "params": prev[1][1], "init": f"{prev[1][2]:#010x}"},
                                     "now": {"id": live[ptr].id, "params": live[ptr].params, "init": f"{live[ptr].init:#010x}"}}))
                last[key] = (ptr, ident)
                continue
            heap = s.arenas.get("zelda_arena")
            if heap is None or not heap.nodes:          # no heap walk in this snapshot: keep the run, judge later
                if (key, ptr) in bad_run:
                    current.add((key, ptr))
                continue
            what = _classify_ptr(s, ptr)
            if what is None:
                continue
            current.add((key, ptr))
            bad_run[(key, ptr)] = bad_run.get((key, ptr), 0) + 1
            if bad_run[(key, ptr)] == need and (key, ptr, "bad") not in reported:
                reported.add((key, ptr, "bad"))
                prev = last.get(key)
                hits.append(Hit("stale_actor_pointer", s.frame, sev,
                                f"{hname}.{fname} points at {what}",
                                {"holder": f"{haddr:#010x}", "pointer": f"{ptr:#010x}",
                                 "last_seen_as": {"id": prev[1][0], "params": prev[1][1]} if prev and prev[0] == ptr else None,
                                 "frames_bad": need}))
        for k in [k for k in bad_run if k not in current]:
            del bad_run[k]
    return hits


# ---------------------------------------------------------------------------------------
# 5. heap / list corruption
# ---------------------------------------------------------------------------------------

def oracle_arena_corruption(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """Arena node headers, the game-state arena and the actor lists must stay well-formed."""
    hits: List[Hit] = []
    need = ctx.tune["arena_frames"]
    run: Dict[Tuple[str, str], int] = {}
    reported: set = set()
    for s in seq:
        now: Dict[Tuple[str, str], Tuple[str, Dict[str, Any]]] = {}
        for name, ai in s.arenas.items():
            for err in ai.errors:
                now[(name, err)] = (f"{name} heap header corrupt: {err}",
                                    {"arena": name, "arena_addr": f"{ai.addr:#010x}", "nodes_walked": len(ai.nodes),
                                     "all_errors": ai.errors[:8]})
        tha = s.game_state.get("tha")
        if tha and tha["size"]:
            lo, hi = tha["start"], tha["start"] + tha["size"]
            if not (lo <= tha["head"] <= hi and lo <= tha["tail"] <= hi and tha["head"] <= tha["tail"]):
                err = (f"game-state arena pointers out of order: start {lo:#010x}, head {tha['head']:#010x}, "
                       f"tail {tha['tail']:#010x}, end {hi:#010x}")
                now[("tha", err)] = (err, dict(tha))
        for note in s.notes:
            if note.startswith("actor list"):
                now[("list", note)] = (f"actor list corrupt: {note}", {})
        if not s.arenas:                    # heap not walked in this snapshot: carry heap runs over unchanged
            for k in run:
                if k[0] not in ("tha", "list") and k not in now:
                    now[k] = ("", {})
        for k, (summary, ev) in now.items():
            run[k] = run.get(k, 0) + (1 if summary else 0)
            if summary and run[k] >= need and k not in reported:
                reported.add(k)
                hits.append(Hit("arena_corruption", s.frame, "high", summary, ev))
        for k in [k for k in run if k not in now]:
            del run[k]
    return hits


# ---------------------------------------------------------------------------------------
# 6. crash / hang
# ---------------------------------------------------------------------------------------

def oracle_crash(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """Emulator-reported crash, the game's own fault handler waking up, or a frozen game loop."""
    hits: List[Hit] = []
    done: set = set()
    for i, s in enumerate(seq):
        if s.crashed and "emu" not in done:
            done.add("emu")
            hits.append(Hit("crash", s.frame, "high", f"emulator reports a crash: {s.crashed}", {"report": s.crashed}))
        f = s.fault
        if (f.get("msgId") or f.get("faultedThread")) and "fault" not in done:
            done.add("fault")
            kinds = {1: "CPU break", 2: "fault", 3: "unknown"}
            hits.append(Hit("crash", s.frame, "high",
                            f"the game's fault handler caught a crash ({kinds.get(f.get('msgId'), 'no message id')})",
                            {"msgId": f.get("msgId"), "faultedThread": f"{f.get('faultedThread', 0):#010x}"}))
    n = ctx.tune["hang_frames"]

    start = None
    for i in range(1, len(seq)):
        a, b = seq[i - 1], seq[i]
        same = (a.play and b.play and a.play["addr"] == b.play["addr"]
                and a.play["state.frames"] == b.play["state.frames"] and b.frame > a.frame)
        if same:
            if start is None:
                start = i - 1
            if seq[i].frame - seq[start].frame >= n and "hang" not in done:
                done.add("hang")
                hits.append(Hit("crash", seq[start].frame, "high",
                                f"game loop frozen: the game-state frame counter has not moved for {n} emulator frames",
                                {"state_frames": b.play["state.frames"], "since_frame": seq[start].frame}))
        else:
            start = None
    return hits


# ---------------------------------------------------------------------------------------
# 7. time / day
# ---------------------------------------------------------------------------------------

def oracle_time_day(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """Day counter, time speed and the night flag outside what the game can legally produce."""
    hits: List[Hit] = []
    T = ctx.tune
    done: set = set()
    for s in seq:
        if not s.play:
            continue
        day, tso = s.save["day"], s.save["timeSpeedOffset"]
        if day not in T["legal_days"] and ("day", day) not in done:
            done.add(("day", day))
            hits.append(Hit("time_day", s.frame, "high", f"day counter is {day}, outside the legal range 0-3",
                            {"day": day, "time": s.save["time"], "eventDayCount": s.save["eventDayCount"]}))
        if tso not in T["legal_time_speed_offsets"] and ("tso", tso) not in done:
            done.add(("tso", tso))
            hits.append(Hit("time_day", s.frame, "medium",
                            f"time speed offset is {tso}; the game only ever writes 0 (normal) or -2 (inverted song)",
                            {"timeSpeedOffset": tso}))
        if s.save["isNight"] not in (0, 1) and "nightval" not in done:
            done.add("nightval")
            hits.append(Hit("time_day", s.frame, "high", f"night flag holds {s.save['isNight']}, not 0 or 1", {}))

    def night_wrong(s: GameSnapshot):
        if not s.play or _transitioning(s) or s.save["isNight"] not in (0, 1):
            return None
        t = s.save["time"]
        expect = int(t >= 0xC000 or t < 0x4000)        # night is 18:00..06:00
        return (t, s.save["isNight"]) if expect != s.save["isNight"] else None
    for i, start, val in _runs(seq, night_wrong, T["night_frames"]):
        hits.append(Hit("time_day", seq[start].frame, "low",
                        f"night flag ({val[1]}) disagrees with the clock for {T['night_frames']}+ frames",
                        {"time": val[0], "isNight": val[1]}))
    return hits


# ---------------------------------------------------------------------------------------
# 8. incompatible player states
# ---------------------------------------------------------------------------------------

def oracle_incompatible_states(seq: Sequence[GameSnapshot], ctx: OracleContext) -> List[Hit]:
    """The player in two states at once that the game's own logic keeps apart."""
    F = ctx.flag
    m = ctx.ramap
    T = ctx.tune
    RIDING, SWIMMING = F("PLAYER_STATE1_800000"), F("PLAYER_STATE1_8000000")
    CARRY, TALK, DEAD = F("PLAYER_STATE1_CARRYING_ACTOR"), F("PLAYER_STATE1_TALKING"), F("PLAYER_STATE1_DEAD")
    LEDGE = F("PLAYER_STATE1_4") | F("PLAYER_STATE1_2000") | F("PLAYER_STATE1_4000") | F("PLAYER_STATE1_200000")
    mask = m.enums["player_mask"]
    form = m.enums["player_form"]
    form_of_mask = {mask["PLAYER_MASK_GORON"]: form["PLAYER_FORM_GORON"], mask["PLAYER_MASK_ZORA"]: form["PLAYER_FORM_ZORA"],
                    mask["PLAYER_MASK_DEKU"]: form["PLAYER_FORM_DEKU"],
                    mask["PLAYER_MASK_FIERCE_DEITY"]: form["PLAYER_FORM_FIERCE_DEITY"]}

    def ok(s):
        return s.play and s.player

    rules: List[Tuple[str, str, int, Callable[[GameSnapshot], Any]]] = [
        ("riding and swimming at once", "high", T["state_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & RIDING) and (s.player["stateFlags1"] & SWIMMING)),
        ("on a ledge or climbing while swimming", "medium", T["state_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & LEDGE) and (s.player["stateFlags1"] & SWIMMING)),
        ("riding and on a ledge or climbing at once", "high", T["state_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & RIDING) and (s.player["stateFlags1"] & LEDGE)),
        ("carrying flag set but no held actor", "medium", T["state_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & CARRY) and not s.player["heldActor"]),
        ("holding an actor without the carrying flag", "medium", T["state_frames"],
         lambda s: ok(s) and s.player["heldActor"] and not (s.player["stateFlags1"] & CARRY)),
        ("riding flag set but no ridden actor", "high", T["state_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & RIDING) and not s.player["rideActor"]),
        ("dead flag set while the game-over sequence is not running and health is above zero", "medium", T["form_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & DEAD) and s.save["health"] > 0
         and s.play["gameOverCtx.state"] == 0 and not _transitioning(s)),
        ("talking and dead at once", "high", T["state_frames"],
         lambda s: ok(s) and (s.player["stateFlags1"] & TALK) and (s.player["stateFlags1"] & DEAD)),
        ("pause menu open during a scene transition", "medium", 2,
         lambda s: ok(s) and s.play["pauseCtx.state"] != 0 and s.play["transitionTrigger"] == 20),
        ("pause menu open during the game-over sequence", "high", 2,
         lambda s: ok(s) and s.play["pauseCtx.state"] != 0 and s.play["gameOverCtx.state"] != 0),
        ("player form differs from the form in the save context", "medium", T["form_frames"],
         lambda s: ok(s) and s.player["transformation"] != s.save["playerForm"] and not _transitioning(s)
         and s.play["csCtx.state"] == 0 and s.player["csAction"] == 0),
        ("wearing a transformation mask that does not match the current form", "medium", T["form_frames"],
         lambda s: ok(s) and s.player["currentMask"] in form_of_mask
         and form_of_mask[s.player["currentMask"]] != s.player["transformation"] and not _transitioning(s)),
        ("player form value out of range", "high", 1,
         lambda s: ok(s) and s.player["transformation"] >= form["PLAYER_FORM_MAX"]),
    ]
    hits: List[Hit] = []
    for text, sev, frames, pred in rules:
        for i, start, _ in _runs(seq, pred, frames):
            s = seq[start]
            hits.append(Hit("incompatible_states", s.frame, sev,
                            f"{text} (held for {frames}+ frames)" if frames > 1 else text,
                            {"stateFlags1": f"{s.player['stateFlags1']:#010x}", "stateFlags2": f"{s.player['stateFlags2']:#010x}",
                             "stateFlags3": f"{s.player['stateFlags3']:#010x}", "transformation": s.player["transformation"],
                             "saved_form": s.save["playerForm"], "currentMask": s.player["currentMask"],
                             "heldActor": f"{s.player['heldActor']:#010x}", "rideActor": f"{s.player['rideActor']:#010x}",
                             "actionFunc": f"{s.player['actionFunc']:#010x}", "pos": list(s.pos())}))
    return hits


# ---------------------------------------------------------------------------------------

Oracle = Callable[[Sequence[GameSnapshot], OracleContext], List[Hit]]

ALL_ORACLES: Dict[str, Oracle] = {
    "transition": oracle_transition,
    "unexplained_gain": oracle_unexplained_gain,
    "out_of_bounds": oracle_out_of_bounds,
    "stale_actor_pointer": oracle_stale_actor_pointer,
    "arena_corruption": oracle_arena_corruption,
    "crash": oracle_crash,
    "time_day": oracle_time_day,
    "incompatible_states": oracle_incompatible_states,
}


def run_all(seq: Sequence[GameSnapshot], ctx: Optional[OracleContext] = None,
            oracles: Optional[Dict[str, Oracle]] = None) -> List[Hit]:
    ctx = ctx or OracleContext()
    hits: List[Hit] = []
    for name, fn in (oracles or ALL_ORACLES).items():
        try:
            hits.extend(fn(seq, ctx))
        except Exception as e:   # an oracle choking on wild data is itself worth a look
            frame = seq[-1].frame if seq else 0
            hits.append(Hit(name, frame, "low", f"oracle {name} could not read this trajectory: {type(e).__name__}: {e}", {}))
    hits.sort(key=lambda h: (h.frame, h.oracle))
    return hits
