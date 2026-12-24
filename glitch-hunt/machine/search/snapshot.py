"""Turn raw RAM into a structured GameSnapshot using ramap.json.

Scene data that only exists in the ROM (collision mesh, exit list) is read from RAM once
the scene is loaded: the collision header through play->colCtx.colHeader (its pointers are
converted to RAM addresses in place by CollisionHeader_SegmentedToVirtual) and the exit
list through play->setupExitList. Nothing here needs the ROM file.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field
from typing import Any, Dict, List, Optional, Tuple

from ramap import RamMap, default_map
from ramio import KSEG0, RAM_SIZE, emu_crashed, is_ram_ptr, u32

MAX_ACTORS_PER_LIST = 400
MAX_ARENA_NODES = 8192
MAX_EXITS = 32                # exit index is a 5-bit field in the surface type
N_ITEM_SLOTS = 24             # inventory.items[0..23] items, [24..47] masks


@dataclass
class ActorInfo:
    addr: int
    category: int
    id: int
    name: str
    params: int
    room: int
    flags: int
    pos: Tuple[float, float, float]
    velocity: Tuple[float, float, float]
    health: int
    update: int
    init: int
    draw: int
    parent: int
    child: int
    prev: int
    next: int
    floor_poly: int
    bg_check_flags: int

    def ident(self) -> Tuple[int, int, int]:
        """What makes two sightings 'the same actor instance' as far as RAM can tell."""
        return (self.id, self.params & 0xFFFF, self.init or self.update)


@dataclass
class ArenaNode:
    addr: int
    magic: int
    is_free: int
    size: int
    next: int
    prev: int

    @property
    def data(self) -> int:
        return self.addr + 0x10


@dataclass
class ArenaInfo:
    name: str
    addr: int
    head: int
    start: int
    is_init: int
    nodes: List[ArenaNode] = field(default_factory=list)
    errors: List[str] = field(default_factory=list)

    def node_containing(self, ptr: int) -> Optional[ArenaNode]:
        lo, hi = 0, len(self.nodes) - 1
        while lo <= hi:                       # nodes are in address order when uncorrupted
            mid = (lo + hi) // 2
            n = self.nodes[mid]
            if ptr < n.addr:
                hi = mid - 1
            elif ptr >= n.data + n.size:
                lo = mid + 1
            else:
                return n
        for n in self.nodes:                  # corrupted order: linear fallback
            if n.addr <= ptr < n.data + n.size:
                return n
        return None

    def span(self) -> Tuple[int, int]:
        if not self.nodes:
            return (0, 0)
        return (self.nodes[0].addr, max(n.data + n.size for n in self.nodes))


@dataclass
class SceneData:
    """Static scene facts read out of RAM (see module docstring)."""
    scene_id: int
    col_header: int
    min_bounds: Tuple[int, int, int]
    max_bounds: Tuple[int, int, int]
    vertices: List[Tuple[int, int, int]]
    polys: List[Tuple[int, int, int, int, int, int, int, int]]  # type, a, b, c, nx, ny, nz, dist
    floors: List[int]                                            # indices into polys
    exits: List[int]
    exit_list_addr: int
    exit_count_source: str
    surface_exit_indices: List[int]
    source: str = "RAM"

    def floor_heights_at(self, x: float, z: float) -> List[float]:
        """Y of every static floor polygon whose XZ footprint contains (x, z)."""
        out = []
        for i in self.floors:
            _, a, b, c, nx, ny, nz, dist = self.polys[i]
            try:
                va, vb, vc = self.vertices[a], self.vertices[b], self.vertices[c]
            except IndexError:
                continue
            if _point_in_tri_xz(x, z, va, vb, vc):
                fy = ny / 32767.0
                out.append(-(nx / 32767.0 * x + nz / 32767.0 * z + dist) / fy)
        return out


def _point_in_tri_xz(x, z, a, b, c, eps: float = 1.0) -> bool:
    def side(p, q):
        return (q[0] - p[0]) * (z - p[2]) - (q[2] - p[2]) * (x - p[0])
    d1, d2, d3 = side(a, b), side(b, c), side(c, a)
    neg = d1 < -eps or d2 < -eps or d3 < -eps
    pos = d1 > eps or d2 > eps or d3 > eps
    return not (neg and pos)


@dataclass
class GameSnapshot:
    frame: int
    crashed: Optional[str]
    fault: Dict[str, int]
    game_state: Dict[str, Any]
    save: Dict[str, Any]
    play: Optional[Dict[str, Any]]
    player: Optional[Dict[str, Any]]
    actors: List[ActorInfo]
    scene: Optional[SceneData]
    arenas: Dict[str, ArenaInfo]
    notes: List[str] = field(default_factory=list)

    @property
    def in_play(self) -> bool:
        return self.play is not None

    def actor_by_addr(self) -> Dict[int, ActorInfo]:
        return {a.addr: a for a in self.actors}

    def pos(self) -> Optional[Tuple[float, float, float]]:
        return self.player["actor.world.pos"] if self.player else None

    def to_jsonable(self) -> Dict[str, Any]:
        def conv(v):
            if isinstance(v, (bytes, bytearray)):
                return v.hex()
            if isinstance(v, dict):
                return {k: conv(x) for k, x in v.items()}
            if isinstance(v, (list, tuple)):
                return [conv(x) for x in v]
            return v
        return {
            "frame": self.frame, "crashed": self.crashed, "fault": self.fault,
            "game_state": conv(self.game_state), "save": conv(self.save), "play": conv(self.play),
            "player": conv(self.player),
            "actors": [{"addr": a.addr, "cat": a.category, "id": a.id, "name": a.name, "params": a.params,
                        "pos": list(a.pos), "update": a.update} for a in self.actors],
            "arenas": {k: {"nodes": len(v.nodes), "errors": v.errors} for k, v in self.arenas.items()},
            "notes": self.notes,
        }


class _SafeReader:
    """Reads that run off the end of RAM (a wild pointer near 0x80800000) return zero padding
    and are remembered, instead of raising in the middle of a snapshot."""

    def __init__(self, ram):
        self._ram = ram
        self.bad: List[Tuple[int, int]] = []

    def read(self, addr: int, n: int) -> bytes:
        end = KSEG0 + RAM_SIZE
        if KSEG0 <= addr and addr + n <= end:
            return self._ram.read(addr, n)
        self.bad.append((addr, n))
        if KSEG0 <= addr < end:
            head = self._ram.read(addr, end - addr)
            return head + bytes(n - len(head))
        return bytes(n)

    def __getattr__(self, name):
        return getattr(self._ram, name)


class Snapshotter:
    def __init__(self, ram, ramap: Optional[RamMap] = None):
        self.ram = _SafeReader(ram)
        self.m = ramap or default_map()
        self._scene_cache: Dict[Tuple[int, int, int, int], SceneData] = {}
        self._save_keys = self.m.keys("save")
        self._play_keys = self.m.keys("play")
        self._player_keys = self.m.keys("player")
        self._frame = 0

    # -- low level -----------------------------------------------------------------------
    def _read_fields(self, base_addr: int, keys: List[str], gap: int = 0x200) -> Dict[str, Any]:
        """Read many fields of one struct with few RAM reads (clusters of nearby fields)."""
        m = self.m
        ents = sorted(((m.fields[k]["offset"], m.fields[k]["size"], k) for k in keys))
        out: Dict[str, Any] = {}
        i = 0
        while i < len(ents):
            start = ents[i][0]
            end = start + ents[i][1]
            j = i + 1
            while j < len(ents) and ents[j][0] - end <= gap:
                end = max(end, ents[j][0] + ents[j][1])
                j += 1
            blob = self.ram.read(base_addr + start, end - start)
            for off, size, k in ents[i:j]:
                short = k.split(".", 1)[1]
                out[short] = m.decode(k, blob[off - start: off - start + size])
            i = j
        return out

    # -- pieces --------------------------------------------------------------------------
    def find_play(self) -> Optional[int]:
        """PlayState address, or None when the running game state is not Play."""
        m = self.m
        ptr = u32(self.ram, m.symbols["sEffectContext"])
        if is_ram_ptr(ptr) and ptr % 4 == 0:
            main = u32(self.ram, ptr + m.off("play.state.main"))
            if main == m.functions["Play_Main"]:
                return ptr
        return None

    def find_game_state(self, system_arena: Optional["ArenaInfo"] = None) -> Dict[str, Any]:
        """Identify the running game state when it is not Play.

        The game state is a block of the system arena (Graph_ThreadEntry mallocs it) and
        its `destroy` function pointer equals the `destroy` entry of its row in
        gGameStateOverlayTable. Walk the arena's allocated blocks and match on that.
        """
        m = self.m
        arena = system_arena or self.read_arena("system_arena")
        esz = m.size("GameStateOverlay")
        n = len(m.enums["gamestate"])
        table = self.ram.read(m.symbols["gGameStateOverlayTable"], esz * n)
        o_destroy, o_size = m.off("gamestate_overlay.destroy"), m.off("gamestate_overlay.instanceSize")
        rows = {}
        for i in range(n):
            d = struct.unpack_from(">I", table, i * esz + o_destroy)[0]
            if d:
                rows[d] = (i, struct.unpack_from(">I", table, i * esz + o_size)[0])
        for node in arena.nodes:
            if node.is_free or node.size < m.size("GameState"):
                continue
            destroy = u32(self.ram, node.data + m.off("play.state.destroy"))
            if destroy in rows and node.size >= rows[destroy][1]:
                gid = rows[destroy][0]
                return {"ptr": node.data, "kind": m.name("gamestate", gid), "id": gid,
                        "frames": u32(self.ram, node.data + m.off("play.state.frames")),
                        "running": self.ram.read(node.data + m.off("play.state.running"), 1)[0]}
        return {"ptr": 0, "kind": "unknown"}

    def read_save(self) -> Dict[str, Any]:
        m = self.m
        base = m.static_addr("save")
        blob = self.ram.read(base, m.size("SaveContext"))
        out: Dict[str, Any] = {}
        for k in self._save_keys:
            e = m.fields[k]
            out[e["path"].rsplit(".", 1)[-1]] = m.decode(k, blob[e["offset"]: e["offset"] + e["size"]])
        items = out["items"]
        out["masks"] = items[N_ITEM_SLOTS:]
        out["items"] = items[:N_ITEM_SLOTS]
        rsz = m.size("RespawnData")
        resp = []
        for i in range(m.fields["save.respawn"]["count"]):
            raw = out["respawn"][i * rsz:(i + 1) * rsz]
            d = {}
            for k in m.keys("respawn"):
                e = m.fields[k]
                d[e["path"]] = m.decode(k, raw[e["offset"]: e["offset"] + e["size"]])
            resp.append(d)
        out["respawn"] = resp
        for k in ("weekEventReg", "eventInf", "masksGivenOnMoon", "dungeonItems", "timerStates", "buttonStatus"):
            if isinstance(out.get(k), list):
                out[k] = bytes(v & 0xFF for v in out[k])
        return out

    def read_actor(self, addr: int, category: int = -1) -> ActorInfo:
        m = self.m
        raw = self.ram.read(addr, m.size("Actor"))

        def g(path):
            k = "actor." + path
            e = m.fields[k]
            return m.decode(k, raw[e["offset"]: e["offset"] + e["size"]])
        aid = g("id")
        return ActorInfo(addr=addr, category=g("category") if category < 0 else category, id=aid,
                         name=m.name("actor", aid), params=g("params"), room=g("room"), flags=g("flags"),
                         pos=g("world.pos"), velocity=g("velocity"), health=g("colChkInfo.health"),
                         update=g("update"), init=g("init"), draw=g("draw"), parent=g("parent"),
                         child=g("child"), prev=g("prev"), next=g("next"), floor_poly=g("floorPoly"),
                         bg_check_flags=g("bgCheckFlags"))

    def read_actor_lists(self, play: Dict[str, Any], notes: List[str]) -> Tuple[List[ActorInfo], List[Dict[str, int]]]:
        m = self.m
        raw = play["actorCtx.actorLists"]
        esz = m.size("ActorListEntry")
        lists = []
        actors: List[ActorInfo] = []
        seen = set()
        for cat in range(m.fields["play.actorCtx.actorLists"]["count"]):
            entry = raw[cat * esz:(cat + 1) * esz]
            length, first, changed = struct.unpack(">iIi", entry[:12])
            lists.append({"length": length, "first": first})
            ptr, n = first, 0
            while ptr:
                if not is_ram_ptr(ptr) or ptr % 4:
                    notes.append(f"actor list {cat}: link {n} is not a RAM pointer ({ptr:#010x})")
                    break
                if ptr in seen:
                    notes.append(f"actor list {cat}: cycle or shared node at {ptr:#010x}")
                    break
                if n >= MAX_ACTORS_PER_LIST:
                    notes.append(f"actor list {cat}: more than {MAX_ACTORS_PER_LIST} links")
                    break
                seen.add(ptr)
                a = self.read_actor(ptr, cat)
                actors.append(a)
                ptr = a.next
                n += 1
            if n != length:
                notes.append(f"actor list {cat}: length field says {length}, walked {n}")
        return actors, lists

    def read_arena(self, name: str) -> ArenaInfo:
        m = self.m
        base = m.static_addr(name)
        hdr = self._read_fields(base, m.keys(name))
        info = ArenaInfo(name=name, addr=base, head=hdr["head"], start=hdr["start"], is_init=hdr["isInit"])
        if not hdr["isInit"]:
            return info
        magic_ok = m.const["ARENA_NODE_MAGIC"]
        ptr, prev = info.head, 0
        seen = set()
        while ptr:
            if not is_ram_ptr(ptr) or ptr % 4:
                info.errors.append(f"node pointer {ptr:#010x} (after {prev:#010x}) is not a RAM address")
                break
            if ptr in seen:
                info.errors.append(f"node list loops back to {ptr:#010x}")
                break
            if len(info.nodes) >= MAX_ARENA_NODES:
                info.errors.append(f"more than {MAX_ARENA_NODES} nodes")
                break
            seen.add(ptr)
            magic, is_free, size, nxt, prv = struct.unpack(">hhIII", self.ram.read(ptr, 16))
            node = ArenaNode(ptr, magic & 0xFFFF, is_free, size, nxt, prv)
            info.nodes.append(node)
            if node.magic != magic_ok:
                info.errors.append(f"node {ptr:#010x}: magic {node.magic:#06x}, expected {magic_ok:#06x}")
                break          # links of a smashed header cannot be trusted
            if is_free not in (0, 1):
                info.errors.append(f"node {ptr:#010x}: isFree = {is_free}")
            if prv != prev:
                info.errors.append(f"node {ptr:#010x}: prev = {prv:#010x}, but reached from {prev:#010x}")
            if nxt and nxt != ptr + 0x10 + size:
                info.errors.append(f"node {ptr:#010x}: size {size:#x} ends at {ptr + 0x10 + size:#010x} "
                                   f"but next = {nxt:#010x}")
            prev, ptr = ptr, nxt
        return info

    def read_exit_list(self, play: Dict[str, Any], surface_exit_max: int) -> Tuple[List[int], str]:
        """The scene's exit list (u16 entrances). Its length is not stored anywhere, so it is
        bounded by the next data block the scene header points to, else by the highest exit
        index any collision surface uses. Both rules need checking against a real ROM."""
        addr = play["setupExitList"]
        if not is_ram_ptr(addr):
            return [], "no exit list"
        seg = play["sceneSegment"]
        bound = None
        if is_ram_ptr(seg):
            targets = set()
            headers = [seg]
            done = set()
            while headers and len(done) < 24:
                h = headers.pop()
                if h in done or not is_ram_ptr(h):
                    continue
                done.add(h)
                for i in range(64):
                    cmd = self.ram.read(h + 8 * i, 8)
                    code, data = cmd[0], struct.unpack(">I", cmd[4:])[0]
                    if code == 0x14 or code > 0x1E:
                        break
                    if data >> 24 == 2:
                        p = seg + (data & 0xFFFFFF)
                        targets.add(p)
                        if code == 0x18:        # alternate header list: 0-terminated-ish pointers
                            for j in range(16):
                                alt = u32(self.ram, p + 4 * j)
                                if alt >> 24 != 2:
                                    break
                                headers.append(seg + (alt & 0xFFFFFF))
                                targets.add(seg + (alt & 0xFFFFFF))
                targets.add(h)
            later = [t for t in targets if t > addr]
            if later:
                bound = (min(later) - addr) // 2
        if bound is not None and 0 < bound <= 4 * MAX_EXITS:
            n, src = min(bound, MAX_EXITS), "next scene data block"
        elif surface_exit_max > 0:
            n, src = surface_exit_max, "highest exit index used by a collision surface"
        else:
            n, src = 0, "unknown length"
        raw = self.ram.read(addr, 2 * n) if n else b""
        exits = list(struct.unpack(f">{n}H", raw)) if n else []
        if src == "next scene data block":
            while len(exits) > surface_exit_max and exits and exits[-1] == 0:
                exits.pop()                       # alignment padding
        return exits, src

    def read_scene(self, play: Dict[str, Any], notes: List[str]) -> Optional[SceneData]:
        m = self.m
        ch = play["colCtx.colHeader"]
        key = (play["sceneId"], ch, play["setupExitList"], play["sceneSegment"])
        if key in self._scene_cache:
            return self._scene_cache[key]
        if not is_ram_ptr(ch):
            return None
        hdr = self._read_fields(ch, m.keys("colheader"))
        nv, npoly = hdr["numVertices"], hdr["numPolygons"]
        verts: List[Tuple[int, int, int]] = []
        polys: List[Tuple[int, ...]] = []
        if is_ram_ptr(hdr["vtxList"]) and is_ram_ptr(hdr["polyList"]) and nv <= 0x2000:
            verts = list(struct.iter_unpack(">3h", self.ram.read(hdr["vtxList"], 6 * nv)))
            for t, a, b, c, nx, ny, nz, d in struct.iter_unpack(">4H4h", self.ram.read(hdr["polyList"], 16 * npoly)):
                polys.append((t, a & 0x1FFF, b & 0x1FFF, c & 0x1FFF, nx, ny, nz, d))
        else:
            notes.append("collision header has unusable vertex/polygon pointers")
        floors = [i for i, p in enumerate(polys) if p[5] > 0x3FFF]          # normal.y > 0.5, as the game does
        exit_idx: List[int] = []
        if polys and is_ram_ptr(hdr["surfaceTypeList"]):
            ntypes = max(p[0] for p in polys) + 1
            raw = self.ram.read(hdr["surfaceTypeList"], 8 * ntypes)
            exit_idx = sorted({(d0 >> 8) & 0x1F for d0, _ in struct.iter_unpack(">II", raw)} - {0})
        exits, src = self.read_exit_list(play, max(exit_idx) if exit_idx else 0)
        sd = SceneData(scene_id=play["sceneId"], col_header=ch, min_bounds=hdr["minBounds"],
                       max_bounds=hdr["maxBounds"], vertices=verts, polys=polys, floors=floors, exits=exits,
                       exit_list_addr=play["setupExitList"], exit_count_source=src,
                       surface_exit_indices=exit_idx)
        self._scene_cache[key] = sd
        return sd

    def read_fault(self) -> Dict[str, int]:
        m = self.m
        out = self._read_fields(m.static_addr("fault"), m.keys("fault"))
        out["instance"] = u32(self.ram, m.symbols["sFaultInstance"])
        return out

    # -- whole snapshot ------------------------------------------------------------------
    def take(self, frame: Optional[int] = None, arenas: bool = True) -> GameSnapshot:
        m = self.m
        if frame is None:
            frame = self._frame
        self._frame = frame + 1
        notes: List[str] = []
        self.ram.bad.clear()
        save = self.read_save()
        fault = self.read_fault()
        arena_info: Dict[str, ArenaInfo] = {}
        if arenas:
            arena_info["zelda_arena"] = self.read_arena("zelda_arena")
            arena_info["system_arena"] = self.read_arena("system_arena")
        play_ptr = self.find_play()
        play = player = scene = None
        actors: List[ActorInfo] = []
        gs: Dict[str, Any] = {"ptr": 0, "kind": "unknown"}
        if play_ptr is None:
            gs = self.find_game_state(arena_info.get("system_arena"))
        if play_ptr is not None:
            play = self._read_fields(play_ptr, self._play_keys)
            play["addr"] = play_ptr
            gs = {"ptr": play_ptr, "kind": "play", "frames": play["state.frames"],
                  "running": play["state.running"], "main": play["state.main"],
                  "tha": {k: play[f"state.tha.{k}"] for k in ("size", "start", "head", "tail")}}
            actors, lists = self.read_actor_lists(play, notes)
            play["lists"] = lists
            player_ptr = lists[2]["first"] if len(lists) > 2 else 0
            if is_ram_ptr(player_ptr):
                player = self._read_fields(player_ptr, self._player_keys)
                player["addr"] = player_ptr
                # Player code is a relocated overlay: undo the relocation to name its functions
                row = m.symbols["gKaleidoMgrOverlayTable"] + m.size("KaleidoMgrOverlay") * m.doc["player_overlay"]["kaleido_index"]
                ovl = self._read_fields(row, m.keys("kaleido_overlay"))
                player["overlay"] = ovl
                for k in ("actionFunc", "upperActionFunc"):
                    ptr = player[k]
                    if ptr and ovl["loadedRamAddr"]:
                        player[k + ".name"] = m.player_func((ptr - ovl["offset"]) & 0xFFFFFFFF)
                    else:
                        player[k + ".name"] = "none" if not ptr else f"{ptr:#010x} (player overlay not loaded)"
            scene = self.read_scene(play, notes)
        for addr, n in self.ram.bad[:4]:
            notes.append(f"read of {n:#x} bytes at {addr:#010x} runs outside RAM (wild pointer)")
        return GameSnapshot(frame=frame, crashed=emu_crashed(self.ram), fault=fault, game_state=gs,
                            save=save, play=play, player=player, actors=actors, scene=scene,
                            arenas=arena_info, notes=notes)


def take(ram, frame: int = 0, ramap: Optional[RamMap] = None) -> GameSnapshot:
    return Snapshotter(ram, ramap).take(frame)
