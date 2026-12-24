"""A made-up RAM image laid out like Majora's Mask, for unit tests ONLY.

This is not game data and emulates nothing. It writes just enough bytes, at the addresses
and offsets from ramap.json, for the snapshot code, the oracles and the explorer to have
something structurally valid to read: a SaveContext, a PlayState found through
sEffectContext, two arenas with well-formed node lists, a Player and a few actors in the
actor lists, and a one-quad "scene" (collision header, exit list, scene header commands).

`FakeGame.world` is a toy per-frame rule set (stick moves the player, time ticks) so the
explorer has dynamics. It also contains one deliberately planted "glitch" used by the
explorer test: pressing B while standing in the far corner (x > 300, z > 300) puts an item
in an inventory slot with no get-item state.
"""
from __future__ import annotations

import struct
from typing import Dict, List, Optional, Tuple

from ramap import RamMap, default_map
from ramio import BTN_A, BTN_B, BTN_CLEFT, FakeRam, Pad, u32, w32

HEAP = 0x803824C0           # gSystemHeap
SCENE = 0x80500000          # where the pretend scene segment sits
ZHEAP = 0x80600000          # where the pretend ZeldaArena starts
ZHEAP_SIZE = 0x40000
FLOOR = (-400, 400)         # floor quad spans x,z in [-400, 400] at y = 0
EXITS = [0x1C00, 0x1C10, 0xD800]


class FakeGame:
    def __init__(self, ramap: Optional[RamMap] = None):
        self.m = ramap or default_map()
        self.ram = FakeRam(on_step=self.world)
        self.play = 0
        self.player = 0
        self.actors: Dict[int, int] = {}       # addr -> category
        self.frozen = False
        self._build()

    # -- field helpers -------------------------------------------------------------------
    def set(self, key: str, value, base_addr: Optional[int] = None):
        base = self.m.fields[key]["base"]
        if base_addr is None and self.m.bases[base]["kind"] != "static":
            base_addr = {"play": self.play, "player": self.player}[base]
        self.m.write(self.ram, key, value, base_addr)

    def get(self, key: str, base_addr: Optional[int] = None):
        base = self.m.fields[key]["base"]
        if base_addr is None and self.m.bases[base]["kind"] != "static":
            base_addr = {"play": self.play, "player": self.player}[base]
        return self.m.read(self.ram, key, base_addr)

    # -- arenas --------------------------------------------------------------------------
    def _write_node(self, addr, is_free, size, nxt, prev):
        self.ram.write(addr, struct.pack(">hhIII", 0x7373, is_free, size, nxt, prev))

    def _nodes(self, arena: str) -> List[Tuple[int, int, int, int, int]]:
        out = []
        ptr = self.get(f"{arena}.head")
        while ptr:
            magic, free, size, nxt, prev = struct.unpack(">hhIII", self.ram.read(ptr, 16))
            out.append((ptr, free, size, nxt, prev))
            ptr = nxt
        return out

    def zalloc(self, size: int) -> int:
        """First-fit allocate from the pretend ZeldaArena; returns the payload address."""
        size = (size + 0xF) & ~0xF
        for ptr, free, nsize, nxt, prev in self._nodes("zelda_arena"):
            if free and nsize >= size + 0x10:
                new = ptr + 0x10 + size
                self._write_node(new, 1, nsize - size - 0x10, nxt, ptr)
                if nxt:
                    self.ram.write(nxt + 12, struct.pack(">I", new))
                self._write_node(ptr, 0, size, new, prev)
                self.ram.write(ptr + 0x10, bytes(size))
                return ptr + 0x10
        raise MemoryError("fake ZeldaArena full")

    def zfree(self, data_addr: int):
        """Mark a block free and merge with free neighbours, as __osFree does."""
        ptr = data_addr - 0x10
        magic, free, size, nxt, prev = struct.unpack(">hhIII", self.ram.read(ptr, 16))
        free = 1
        if nxt:
            _, nfree, nsize, nnxt, _ = struct.unpack(">hhIII", self.ram.read(nxt, 16))
            if nfree:
                size += nsize + 0x10
                nxt = nnxt
                if nxt:
                    self.ram.write(nxt + 12, struct.pack(">I", ptr))
        self._write_node(ptr, 1, size, nxt, prev)
        if prev:
            _, pfree, psize, _, pprev = struct.unpack(">hhIII", self.ram.read(prev, 16))
            if pfree:
                self._write_node(prev, 1, psize + size + 0x10, nxt, pprev)
                if nxt:
                    self.ram.write(nxt + 12, struct.pack(">I", prev))

    # -- actors --------------------------------------------------------------------------
    def spawn(self, actor_id: int, category: int, pos=(0.0, 0.0, 0.0), params: int = 0,
              size: Optional[int] = None, update: int = 0x80760000) -> int:
        m = self.m
        addr = self.zalloc(size or m.size("Actor"))
        a = lambda k, v: m.write(self.ram, "actor." + k, v, addr)
        a("id", actor_id); a("category", category); a("params", params); a("room", 0)
        a("world.pos", pos); a("home.pos", pos); a("prevPos", pos)
        a("init", update - 0x100); a("update", update); a("draw", update + 0x100)
        a("colChkInfo.health", 4); a("floorHeight", 0.0)
        # push on the front of the category list
        lists_off = m.off("play.actorCtx.actorLists")
        entry = self.play + lists_off + category * m.size("ActorListEntry")
        length, first, _ = struct.unpack(">iIi", self.ram.read(entry, 12))
        a("next", first)
        if first:
            m.write(self.ram, "actor.prev", addr, first)
        self.ram.write(entry, struct.pack(">iI", length + 1, addr))
        self.actors[addr] = category
        return addr

    def kill(self, addr: int, free: bool = True):
        m = self.m
        category = self.actors.pop(addr)
        prev = m.read(self.ram, "actor.prev", addr)
        nxt = m.read(self.ram, "actor.next", addr)
        entry = self.play + m.off("play.actorCtx.actorLists") + category * m.size("ActorListEntry")
        length, first, _ = struct.unpack(">iIi", self.ram.read(entry, 12))
        if prev:
            m.write(self.ram, "actor.next", nxt, prev)
        else:
            first = nxt
        if nxt:
            m.write(self.ram, "actor.prev", prev, nxt)
        self.ram.write(entry, struct.pack(">iI", length - 1, first))
        if free:
            self.zfree(addr)

    # -- construction --------------------------------------------------------------------
    def _build(self):
        m, ram = self.m, self.ram
        S = m.symbols
        # fault manager: present, idle
        w32(ram, S["sFaultInstance"], S["gFaultStruct"])
        # system arena: [small block][PlayState][free]
        psize = (m.size("PlayState") + 0xF) & ~0xF
        n0, n1 = HEAP, HEAP + 0x10 + 0x100
        n2 = n1 + 0x10 + psize
        self._write_node(n0, 0, 0x100, n1, 0)
        self._write_node(n1, 0, psize, n2, n0)
        self._write_node(n2, 1, 0x10000, 0, n1)
        self.set("system_arena.head", n0); self.set("system_arena.start", n0); self.set("system_arena.isInit", 1)
        self.play = n1 + 0x10
        w32(ram, S["sEffectContext"], self.play)
        # zelda arena: one big free node
        self._write_node(ZHEAP, 1, ZHEAP_SIZE - 0x10, 0, 0)
        self.set("zelda_arena.head", ZHEAP); self.set("zelda_arena.start", ZHEAP); self.set("zelda_arena.isInit", 1)
        # play state
        self.set("play.state.main", m.functions["Play_Main"])
        self.set("play.state.running", 1)
        self.set("play.state.tha.start", SCENE); self.set("play.state.tha.size", 0x80000)
        self.set("play.state.tha.head", SCENE + 0x1000); self.set("play.state.tha.tail", SCENE + 0x80000)
        # scene id that the (real, decomp-derived) entrance table gives for entrance 0xD800
        self.set("play.sceneId", abs(m.doc["entrance_table"][0xD800 >> 9]["spawns"][0][0][0]))
        self.set("play.sceneSegment", SCENE)
        self.set("play.roomCtx.curRoom.num", 0)
        self.set("play.roomCtx.prevRoom.num", -1)
        self._build_scene()
        # function prologues where selfcheck.py expects functions, and the entrance table in RAM
        for fn in ("Play_Main", "Play_Init", "Play_Update", "Actor_Spawn"):
            w32(ram, m.functions[fn], 0x27BDFFE8)
        base, esz, cursor = S["sSceneEntranceTable"], m.size("SceneEntranceTableEntry"), 0x80700000
        for i, e in enumerate(m.doc["entrance_table"]):
            if not e["spawns"]:
                continue
            ptrs = []
            for layers in e["spawns"]:
                ptrs.append(cursor)
                ram.write(cursor, b"".join(struct.pack(">bbH", *r) for r in layers))
                cursor += 4 * len(layers)
            w32(ram, base + i * esz + m.off("scene_entrance.table"), cursor)
            ram.write(cursor, struct.pack(f">{len(ptrs)}I", *ptrs))
            cursor += 4 * len(ptrs)
        self.set("save.save.saveInfo.playerData.newf", list(b"ZELDA3"))
        # save context: a sane first-cycle file
        self.set("save.save.entrance", 0xD800)
        self.set("save.save.day", 1); self.set("save.save.time", 0x4000); self.set("save.save.isNight", 0)
        self.set("save.save.playerForm", 4)
        self.set("save.save.saveInfo.playerData.healthCapacity", 0x30)
        self.set("save.save.saveInfo.playerData.health", 0x30)
        self.set("save.save.saveInfo.playerData.rupees", 10)
        items = [0xFF] * 48
        items[0] = 0x00                                   # ocarina in slot 0
        self.set("save.save.saveInfo.inventory.items", items)
        self.set("save.nextCutsceneIndex", 0xFFEF)
        resp = bytearray(m.fields["save.respawn"]["size"])
        rsz = m.size("RespawnData")
        for i in range(8):
            struct.pack_into(">H", resp, i * rsz + m.off("respawn.entrance"), 0xD800)
        self.set("save.respawn", bytes(resp))
        # actors
        self.player = self.spawn(m.enums["actor"]["ACTOR_PLAYER"], 2, (0.0, 0.0, 0.0), size=m.size("Player"),
                                 update=m.functions["PlayerCall_Update"])
        self.set("player.transformation", 4)
        # pretend the player overlay was loaded (relocated) to 0x80780000
        po = m.doc["player_overlay"]
        row = m.symbols["gKaleidoMgrOverlayTable"] + m.size("KaleidoMgrOverlay") * po["kaleido_index"]
        self.player_reloc = (0x80780000 - po["vram_start"]) & 0xFFFFFFFF
        m.write(self.ram, "kaleido_overlay.loadedRamAddr", 0x80780000, row)
        m.write(self.ram, "kaleido_overlay.vramStart", po["vram_start"], row)
        m.write(self.ram, "kaleido_overlay.vramEnd", po["vram_end"], row)
        m.write(self.ram, "kaleido_overlay.offset", self.player_reloc, row)
        self.set("player.actionFunc", (po["functions"][40][0] + self.player_reloc) & 0xFFFFFFFF)
        self.set("player.actor.floorPoly", self.poly_addr)
        self.npc = self.spawn(m.enums["actor"]["ACTOR_EN_DOOR"], 4, (100.0, 0.0, 50.0), params=3)
        self.enemy = self.spawn(m.enums["actor"]["ACTOR_EN_OKUTA"], 5, (-200.0, 0.0, 120.0), params=1)

    def _build_scene(self):
        m, ram = self.m, self.ram
        col, vtx, poly, surf, exits = SCENE + 0x100, SCENE + 0x200, SCENE + 0x300, SCENE + 0x400, SCENE + 0x440
        lo, hi = FLOOR
        verts = [(lo, 0, lo), (hi, 0, lo), (hi, 0, hi), (lo, 0, hi)]
        ram.write(vtx, b"".join(struct.pack(">3h", *v) for v in verts))
        # two floor triangles, normal straight up, plane y = 0; surface type 0 (no exit) and 1 (exit index 2)
        ram.write(poly, struct.pack(">4H4h", 0, 0, 2, 1, 0, 0x7FFF, 0, 0) + struct.pack(">4H4h", 1, 0, 3, 2, 0, 0x7FFF, 0, 0))
        ram.write(surf, struct.pack(">II", 0, 0) + struct.pack(">II", 2 << 8, 0))
        ram.write(exits, struct.pack(f">{len(EXITS)}H", *EXITS))
        self.poly_addr = poly
        w = lambda k, v: m.write(ram, "colheader." + k, v, col)
        w("minBounds", (lo, -100, lo)); w("maxBounds", (hi, 500, hi))
        w("numVertices", 4); w("vtxList", vtx); w("numPolygons", 2); w("polyList", poly); w("surfaceTypeList", surf)
        # scene header commands: collision header, exit list, a later block, end
        cmds = [(0x03, 0x02000100), (0x13, 0x02000440), (0x0F, 0x02000448), (0x14, 0)]
        ram.write(SCENE, b"".join(struct.pack(">B3xI", c, d) for c, d in cmds))
        self.set("play.colCtx.colHeader", col)
        self.set("play.colCtx.minBounds", (float(lo), -100.0, float(lo)))
        self.set("play.colCtx.maxBounds", (float(hi), 500.0, float(hi)))
        self.set("play.setupExitList", exits)

    # -- toy dynamics --------------------------------------------------------------------
    def world(self, ram: FakeRam, pad: Pad, frame: int):
        if self.frozen:
            return
        m = self.m
        self.set("play.state.frames", self.get("play.state.frames") + 1)
        self.set("play.gameplayFrames", self.get("play.gameplayFrames") + 1)
        self.set("play.state.input[0].cur.button", pad.buttons)
        t = (self.get("save.save.time") + 3) & 0xFFFF
        self.set("save.save.time", t)
        self.set("save.save.isNight", int(t < 0x4000 or t > 0xC000))
        x, y, z = self.get("player.actor.world.pos")
        self.set("player.actor.prevPos", (x, y, z))
        x = max(FLOOR[0] + 1.0, min(FLOOR[1] - 1.0, x + pad.stick_x * 0.1))
        z = max(FLOOR[0] + 1.0, min(FLOOR[1] - 1.0, z - pad.stick_y * 0.1))
        self.set("player.actor.world.pos", (x, y, z))
        self.set("player.speedXZ", (pad.stick_x ** 2 + pad.stick_y ** 2) ** 0.5 * 0.1)
        f1 = self.get("player.stateFlags1")
        f1 = (f1 | m.flag("PLAYER_STATE1_40000")) if pad.buttons & BTN_A else (f1 & ~m.flag("PLAYER_STATE1_40000"))
        if pad.buttons & BTN_CLEFT:
            f1 ^= m.flag("PLAYER_STATE1_400000")
        self.set("player.stateFlags1", f1 & 0xFFFFFFFF)
        # the planted test "glitch": B in the far corner writes an item with no get-item state
        if pad.buttons & BTN_B and x > 300 and z > 300:
            items = self.get("save.save.saveInfo.inventory.items")
            items[5] = 0x05
            self.set("save.save.saveInfo.inventory.items", items)
