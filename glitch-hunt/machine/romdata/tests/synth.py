"""Builds a stand-in game image with random contents in the real container format. It holds NO game data.

make(tables, seed) -> Image: .z64 bytes (compressed and decompressed form) and .expected, what the reader must return.
Everything here is written from the format, separately from extract.py: values are chosen first, then encoded.
"""
import ctypes
import random
import struct
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
_lib = None


def yaz0(data, seed):
    global _lib
    if _lib is None:
        so = Path(tempfile.mkdtemp(prefix="romdata-")) / "yaz0enc.so"
        subprocess.run(["gcc", "-O2", "-shared", "-fPIC", "-o", so, HERE / "yaz0enc.c"], check=True)
        _lib = ctypes.CDLL(str(so))
    out = ctypes.create_string_buffer(48 + len(data) + len(data) // 8)
    size = _lib.yaz0_encode(bytes(data), len(data), out, seed)
    return out.raw[:size]


class Block:
    """A piece of a file. `make` returns its bytes once every block has its address in .at."""

    def __init__(self, size, make, counted=True, align=4):
        self.size, self.make, self.counted, self.align, self.at = size, make, counted, align, None


class Layout:
    """Puts blocks into one file in random order. seg: what pointers are relative to."""

    def __init__(self, rng, base):
        self.rng, self.base, self.blocks = rng, base, []

    def add(self, size, make, counted=True, align=4):
        b = Block(size, make if callable(make) else lambda: make, counted, align)
        self.blocks.append(b)
        return b

    def data(self, raw, counted=True, align=4):
        return self.add(len(raw), raw, counted, align)

    def ptr(self, block, plus=0):
        return self.base + block.at + plus

    def build(self, first, fixed=(), size_to=16):
        """first: block that must be at 0 (a header). fixed: [(block, offset)] that cannot move."""
        rng, rest = self.rng, [b for b in self.blocks if b is not first and b not in [f[0] for f in fixed]]
        rng.shuffle(rest)
        taken = sorted((at, at + b.size) for b, at in fixed)
        for b, at in fixed:
            b.at = at
        pos, open_end = 0, False
        for b in ([first] if first else []) + rest:
            # The real files have no stray data after a list without a stored length; elsewhere there can be some.
            gap = 0 if open_end or b is first or rng.random() < .7 else rng.randrange(1, 9) * 4
            at = -(-(pos + gap) // b.align) * b.align
            for lo, hi in taken:
                if at < hi and lo < at + b.size:
                    at = -(-hi // b.align) * b.align
                    if open_end:                                    # keep the filler after an open list empty
                        gap = 0
            b.at, b.gap = at, (pos, at if gap else pos)
            pos, open_end = at + b.size, not b.counted
        end = max([pos] + [hi for _, hi in taken])
        out = bytearray(-(-end // size_to) * size_to)
        for b in rest:
            lo, hi = b.gap
            if not any(lo < h and l < hi for l, h in taken):
                out[lo:hi] = rng.randbytes(hi - lo)
        for b in self.blocks:
            raw = b.make()
            assert len(raw) == b.size
            out[b.at:b.at + b.size] = raw
        return bytes(out)


def s16(rng):
    return rng.choice((rng.randint(-32768, 32767), rng.randint(-3000, 3000), 0, -32768, 32767, -1))


def u16(v):
    return v & 0xFFFF


def binang(deg):
    f = ctypes.c_float
    return ctypes.c_int16(int(f(f(deg).value * f(0x8000 / 180.0).value).value)).value


def actor(rng, names):
    """(expected JSON, 16 bytes)"""
    i = rng.randrange(len(names)) if rng.random() < .95 else rng.randrange(0x2000)
    pos, cs, half_days, params = [s16(rng) for _ in range(3)], rng.randrange(128), rng.randrange(1024), rng.randrange(65536)
    turn, small = [rng.randrange(512) for _ in range(3)], [rng.random() < .3 for _ in range(3)]     # x, y, z
    rot = [(t - 360 if t > 180 else t) if s else binang(t) for t, s in zip(turn, small)]
    low = [half_days >> 7 | rng.randrange(16) << 3, cs, half_days & 0x7F]
    words = [i | small[1] << 15 | small[0] << 14 | small[2] << 13, *map(u16, pos),
             *(t << 7 | l for t, l in zip(turn, low)), params]
    return ({"id": i, "name": names[i] if i < len(names) else None, "pos": pos, "rot": rot, "params": params, "cs": cs,
             "half_days": half_days, "raw": words}, struct.pack(">8H", *words))


def transition(rng, names):
    i, pos, turn, cs = rng.randrange(len(names)), [s16(rng) for _ in range(3)], rng.randrange(512), rng.randrange(128)
    sides, params = [rng.randint(-128, 127) for _ in range(4)], rng.randrange(65536)
    raw = struct.pack(">4bH3hHH", *sides, i, *pos, turn << 7 | cs, params)
    return ({"id": i, "name": names[i], "sides": [{"room": sides[0], "bg_cam": sides[1]},
                                                  {"room": sides[2], "bg_cam": sides[3]}],
             "pos": pos, "rot": [0, binang(turn), 0], "params": params, "cs": cs,
             "raw": list(struct.unpack(">8H", raw))}, raw)


def mesh(rng, lay, exits, chained=False):
    """Adds a random collision header with all its lists. Returns (expected JSON, header block).

    chained: the camera list is followed by the surface types, the order the real files use."""
    nv, np, nw = rng.randint(3, 60), rng.randint(1, 80), rng.choice((0, 0, 1, 2, 5))
    if rng.random() < .05:
        nv = np = 0
    vertices = [[s16(rng) for _ in range(3)] for _ in range(nv)]
    nt = rng.randint(1, min(np, 20)) if np else 0
    types = [[rng.getrandbits(32) & ~0x1F00 | rng.randint(0, min(exits, 31)) << 8, rng.getrandbits(32)] for _ in range(nt)]
    polys = [[rng.randrange(nt), *(rng.randrange(nv) for _ in range(3)), *(s16(rng) for _ in range(4)),
              rng.randrange(8), rng.randrange(8)] for _ in range(np)]
    if np:
        rng.choice(polys)[0] = nt - 1                               # the last surface type is in use
    waters = []
    for _ in range(nw):
        w = {"min": [s16(rng) for _ in range(3)], "x_length": s16(rng), "z_length": s16(rng), "bg_cam": rng.randrange(256),
             "light": rng.randrange(32), "room": rng.randrange(64), "disabled": rng.randrange(2)}
        w["properties"] = w["bg_cam"] | w["light"] << 8 | w["room"] << 13 | w["disabled"] << 19 | rng.randrange(4096) << 20
        waters.append(w)
    cams = [{"setting": rng.randrange(0x5B), "count": (n := rng.choice((0, 1, 3, 3, 3, 6))),
             "data": [[s16(rng) for _ in range(3)] for _ in range(n)]} for _ in range(rng.choice((0, 1, 2, 6)))]
    if chained and not nt:
        cams = []                                                   # nothing known would follow the list
    if cams and not cams[-1]["count"]:
        cams[-1]["setting"] = 1 + rng.randrange(0x5A)
    bounds = [[s16(rng) for _ in range(3)] for _ in range(2)]

    v = lay.data(b"".join(struct.pack(">3h", *r) for r in vertices)) if nv else None
    p = lay.data(b"".join(struct.pack(">4H4h", t, a | fa << 13, b | fb << 13, c, x, y, z, d)
                          for t, a, b, c, x, y, z, d, fa, fb in polys)) if np else None
    type_bytes = b"".join(struct.pack(">II", *r) for r in types)
    chained = chained and nt and cams
    t = lay.data(type_bytes) if nt and not chained else None
    w = lay.data(b"".join(struct.pack(">5hHI", *r["min"], r["x_length"], r["z_length"], rng.getrandbits(16),
                                      r["properties"]) for r in waters)) if nw else None
    c = None
    if cams:
        points = [x for cam in cams for r in cam["data"] for x in r]
        d = lay.data(struct.pack(f">{len(points)}h", *points)) if points else None

        def cam_list():
            out, k = b"", 0
            for cam in cams:
                out += struct.pack(">HhI", cam["setting"], cam["count"], lay.ptr(d, k) if cam["count"] else 0)
                k += 6 * cam["count"]
            return out + (type_bytes if chained else b"")
        c = lay.add(8 * len(cams) + (8 * nt if chained else 0), cam_list, counted=bool(chained))
    h = lay.add(0x2C, lambda: struct.pack(
        ">6hHHIHHIIIHHI", *bounds[0], *bounds[1], nv, rng.getrandbits(16), lay.ptr(v) if v else 0, np, rng.getrandbits(16),
        lay.ptr(p) if p else 0, lay.ptr(c, 8 * len(cams)) if chained else lay.ptr(t) if t else 0,
        lay.ptr(c) if c else 0, nw, rng.getrandbits(16),
        lay.ptr(w) if w else 0))
    return ({"bounds": bounds, "vertices": vertices, "polys": polys, "surface_types": types, "water_boxes": waters,
             "bg_cams": cams}, h)


def header(rng, lay, commands, alternates=None):
    """A block of header commands: [(code, data1, block or 32-bit number)], in random order, then the end marker.

    Returns (block, the commands as the game runs them for layer 0, those it runs before an alternate header)."""
    commands = commands[:]
    rng.shuffle(commands)
    before = 0
    if alternates:
        before = rng.choice((0, 0, 0, rng.randrange(len(commands) + 1)))
        commands.insert(before, (0x18, 0, alternates))
    block = lay.add(8 * len(commands) + 8, lambda: b"".join(
        struct.pack(">BBHI", code, d1, 0, lay.ptr(x) if isinstance(x, Block) else x) for code, d1, x in commands)
        + struct.pack(">BBHI", 0x14, 0, 0, 0))
    return block, commands, commands[:before]


def noise_commands(rng, lay, codes):
    """Commands the reader does not decode, with believable operands."""
    out = []
    for code in codes:
        if rng.random() < .5:
            continue
        if code in (5, 7, 8, 9, 0x10, 0x11, 0x12, 0x15, 0x16, 0x19, 0x1D):
            out.append((code, 0 if code in (7, 0x11) else rng.randrange(256),
                        rng.randrange(1, 4) if code == 7 else rng.getrandbits(32) & (0x03FFFFFF if code == 0x11 else ~0)))
        elif code == 0x1C:
            out.append((code, 0, (lambda rooms: lay.add(8, lambda: struct.pack(">Ihh", lay.ptr(rooms), 100, 0)))(
                lay.data(rng.randbytes(20)))))
        elif code == 0x1A:
            out.append((code, 0, (lambda p: lay.add(8, lambda: struct.pack(">bBhI", -1, 0, 0, lay.ptr(p))))(
                lay.data(rng.randbytes(4)))))
        elif code == 0x17:
            n = rng.randint(1, 3)
            data = [lay.data(rng.randbytes(rng.randrange(8, 60) // 4 * 4)) for _ in range(n)]
            out.append((code, n, (lambda data, tail: lay.add(8 * n, lambda: b"".join(
                struct.pack(">I", lay.ptr(d)) + t for d, t in zip(data, tail))))(data, [rng.randbytes(4) for _ in data])))
        else:                                                        # light list, light settings, cutscene lists, chests
            n = rng.randint(1, 4)
            size = {0xC: 14, 0xF: 22, 0x1B: 16, 0x1E: 10}[code]
            out.append((code, n, lay.data(rng.randbytes(n * size))))
    return out


def alternate_list(rng, lay, n):
    """n alternate headers to fill in later: [block or None], and the list block. The last one is always there."""
    if not n:
        return [], None
    heads = [rng.random() < .8 or k == n - 1 for k in range(n)]
    cell = {}
    block = lay.add(4 * n, lambda: struct.pack(f">{n}I", *(lay.ptr(cell[k]) if heads[k] else 0 for k in range(n))),
                    counted=False)
    return [(k, cell) if heads[k] else None for k in range(n)], block


class Image:
    def __init__(self, tables, seed):
        self.t, self.rng = tables, random.Random(seed)
        rng = self.rng
        self.actors = [a[0] for a in tables["actors"]]
        self.objects = [o[0] for o in tables["objects"]]
        self.files, self.expected, self.dyna = {}, {}, {}
        self.vrom = {}
        self.exit_text = {}
        for e, scene in enumerate(tables["entrances"]):
            for s, rows in enumerate(scene["spawns"]):
                for n, (to, spawn, _) in enumerate(rows):
                    self.exit_text[e << 9 | s << 4 | n] = f"{tables['scenes'][abs(to)][0]} spawn {spawn}"
        self.need = {}
        for scene in tables["entrances"]:
            for rows in scene["spawns"]:
                for n, (to, spawn, _) in enumerate(rows):
                    self.need[abs(to), n] = max(self.need.get((abs(to), n), 0), spawn + 1)
        self.build_dyna()
        # Scene files hold the addresses of their rooms, so sizes come first: rooms, then scenes, then addresses.
        self.pending = []
        for sid, (enum, name, title) in enumerate(tables["scenes"]):
            if name:
                self.pending.append((sid, enum, name, title, rng.choice((0, 0, 1, 2, 4, 9))))
        for sid, enum, name, title, extra in self.pending:
            self.build_rooms(name, extra)
        self.lay_out()

    # -- contents

    def build_dyna(self):
        by_file = {}
        for symbol, name, at, base, users in self.t["dyna"]:
            by_file.setdefault(name, []).append((symbol, at, base, users))
        for name, rows in by_file.items():
            lay, fixed = Layout(self.rng, rows[0][2]), []
            for symbol, at, base, users in rows:
                expected, head = mesh(self.rng, lay, 31, chained=True)
                fixed.append((head, at))
                self.dyna[symbol] = {"file": name, "offset": at, "used_by": users, **expected}
            self.files[name] = lay.build(None, fixed)

    def build_rooms(self, scene, extra):
        rng, rooms = self.rng, [f for f in self.t["files"] if f.startswith(scene + "_room_")]
        out = []
        for i, name in enumerate(rooms):
            lay = Layout(rng, 3 << 24)
            slots, alt = alternate_list(rng, lay, extra)
            heads, layers = [], []

            def contents():
                a = [actor(rng, self.actors) for _ in range(rng.choice((0, 1, 5, 12)))]
                o = [rng.randrange(1, len(self.objects)) for _ in range(rng.choice((0, 1, 4, 9)))]
                commands = noise_commands(rng, lay, (5, 8, 0x10, 0x12, 0x16, 9, 0x1A))
                if a:
                    commands.append((1, len(a), lay.data(b"".join(raw for _, raw in a))))
                if o:
                    commands.append((0xB, len(o), lay.data(struct.pack(f">{len(o)}h", *o))))
                return {1: [j for j, _ in a], 0xB: [{"id": x, "name": self.objects[x]} for x in o]}, commands
            main, commands = contents()
            first, order, before = header(rng, lay, commands, alt)
            before = {k: main[k] for k, _, _ in before if k in main}
            layers.append(main)
            for slot in slots:
                if slot is None:
                    layers.append(main)
                    continue
                k, cell = slot
                own, commands = contents()
                cell[k], own_order, _ = header(rng, lay, commands)
                given = {c for c, _, _ in own_order}
                layers.append({**{1: [], 0xB: []}, **before, **{c: v for c, v in own.items() if c in given}})
            self.files[name] = lay.build(first)
            out.append([{"room": i, "file": name, "actors": l[1], "objects": l[0xB]} for l in layers])
        self.files[scene] = None
        self.expected[scene] = [[room[n] for room in out] for n in range(extra + 1)]

    def build_scene(self, sid, enum, name, title, extra):
        rng, lay = self.rng, Layout(self.rng, 2 << 24)
        rooms = [f for f in self.t["files"] if f.startswith(name + "_room_")]
        slots, alt = alternate_list(rng, lay, extra)
        n_exits = rng.choice((0, 1, 2, 7, 14))
        meshes = [mesh(rng, lay, n_exits)]
        room_list = lay.data(b"".join(struct.pack(">II", *self.vrom[f]) for f in rooms))
        default = {0x13: [], 0: [], 6: [], 0xE: [], 0xD: [], 3: None, 4: False}

        def contents(layer, need):
            got, commands = {4: True}, noise_commands(rng, lay, (5, 7, 8, 9, 0xC, 0xF, 0x10, 0x11, 0x12, 0x15, 0x16,
                                                                 0x17, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E))
            commands.append((4, len(rooms), room_list))
            k = 0 if layer == 0 or rng.random() < .8 else len(meshes)
            if k == len(meshes):
                meshes.append(mesh(rng, lay, n_exits))
            got[3] = k
            commands.append((3, 0, meshes[k][1]))
            if n_exits:
                exits = [rng.choice((rng.choice(list(self.exit_text)), rng.randrange(65536)))
                         for _ in range(n_exits + rng.choice((0, 0, 1, 3)))]
                exits[-1] = exits[-1] or 0x10
                got[0x13] = exits
                commands.append((0x13, 0, lay.data(struct.pack(f">{len(exits)}H", *exits), counted=False)))
            spawns = [actor(rng, self.actors) for _ in range(rng.randint(1, 6))]
            got[0] = [j for j, _ in spawns]
            commands.append((0, len(spawns), lay.data(b"".join(raw for _, raw in spawns))))
            least = max(len(spawns), need)
            entrances = [[rng.randrange(len(spawns)), rng.randrange(len(rooms))] for _ in range(least + rng.randrange(3))]
            while len(entrances) > least and entrances[-1] == [0, 0]:       # would look like filler
                entrances.pop()
            got[6] = entrances
            commands.append((6, 0, lay.data(bytes(x for r in entrances for x in r), counted=False)))
            if rng.random() < .7:
                doors = [transition(rng, self.actors) for _ in range(rng.randint(1, 9))]
                got[0xE] = [j for j, _ in doors]
                commands.append((0xE, len(doors), lay.data(b"".join(raw for _, raw in doors))))
            if rng.random() < .7:
                paths = [{"next": rng.randrange(256), "value": s16(rng),
                          "points": [[s16(rng) for _ in range(3)] for _ in range(rng.randint(1, 9))]}
                         for _ in range(rng.randint(1, 5))]
                blocks = [lay.data(b"".join(struct.pack(">3h", *r) for r in p["points"])) for p in paths]
                got[0xD] = paths
                commands.append((0xD, 0, lay.add(8 * len(paths), lambda: b"".join(
                    struct.pack(">BBhI", len(p["points"]), p["next"], p["value"], lay.ptr(b))
                    for p, b in zip(paths, blocks)), counted=False)))
            return got, commands

        need = [self.need.get((sid, n), 0) for n in range(extra + 1)]
        main, commands = contents(0, max(m for m, slot in zip(need, [None, *slots]) if slot is None))
        first, order, before = header(rng, lay, commands, alt)
        before = {k: main[k] for k, _, _ in before if k in main}
        layers = [main]
        for slot in slots:
            if slot is None:
                layers.append(main)
                continue
            k, cell = slot
            own, commands = contents(k + 1, need[k + 1])
            cell[k], _, _ = header(rng, lay, commands)
            layers.append({**before, **own})
        raw = lay.build(first)
        order = list(dict.fromkeys({**default, **l}[3] for l in layers))        # meshes in order of first use
        by_layer = []
        for l in layers:
            l = {**default, **l}
            by_layer.append({
                "collision": order.index(l[3]), "exits": l[0x13], "exit_targets": [self.exit_text.get(e) for e in l[0x13]],
                "spawns": l[0], "entrances": [{"spawn": s, "room": r} for s, r in l[6]], "transition_actors": l[0xE],
                "paths": l[0xD]})
        self.expected[name] = {
            "scene": {"id": sid, "name": enum, "file": name, "title": title}, "layers": len(layers), **meshes[order[0]][0],
            **{k: v for k, v in by_layer[0].items() if k != "collision"}, "rooms": self.expected[name],
            "by_layer": by_layer, "other_collisions": [meshes[k][0] for k in order[1:]]}
        return raw

    # -- container

    def lay_out(self):
        rng, t = self.rng, self.t
        names = t["files"]
        table_size = -(-16 * (len(names) + 1) // 16) * 16
        sizes, scene_info = {}, {p[2]: p for p in self.pending}
        sizes.update(makerom=0x1060, boot=t["dmadata_start"] - 0x1060, dmadata=table_size, code=0x13E4E0)
        self.files["code"] = None
        at, state = 0, rng.getstate()
        # First pass finds the addresses (a scene's size does not depend on them), second pass writes the scenes.
        for final in (False, True):
            at = 0
            rng.setstate(state)
            for name in names:
                if name in scene_info:
                    if not final:
                        keep = self.expected[name]
                        for f in names:
                            if f.startswith(name + "_room_"):
                                self.vrom.setdefault(f, (0, 0))
                        raw = self.build_scene(*scene_info[name])
                        self.expected[name] = keep
                    else:
                        raw = self.build_scene(*scene_info[name])
                    self.files[name], size = raw, len(raw)
                elif self.files.get(name) is not None:
                    size = len(self.files[name])
                elif name in sizes:
                    size = sizes[name]
                else:
                    size = 16 * rng.randrange(1, 16)
                if rng.random() < .01 and name not in ("makerom", "boot", "dmadata"):
                    at = -(-at // 0x1000) * 0x1000
                self.vrom[name] = (at, at + size)
                at += size
        code = bytearray(sizes["code"])
        for i in range(0, 0x100000, 0x100):
            code[i:i + 8] = rng.randbytes(8)
        for i, (_, name, _) in enumerate(t["scenes"]):
            struct.pack_into(">IIHBBBB", code, t["gSceneTable"] - t["code_vram"] + 16 * i,
                             *(self.vrom[name] if name else (0, 0)), rng.randrange(0x200) if name else 0, 0, 1, 0, 0)
        for i, (_, name) in enumerate(t["objects"]):
            struct.pack_into(">II", code, t["gObjectTable"] - t["code_vram"] + 8 * i, *(self.vrom[name] if name else (0, 0)))
        self.files["code"] = bytes(code)
        self.files["makerom"] = self.header() + rng.randbytes(0x1060 - 0x40)
        for name in names:
            if self.files.get(name) is None:
                lo, hi = self.vrom[name]
                self.files[name] = rng.randbytes(hi - lo) if hi - lo < 0x400 else bytes(hi - lo)

    def header(self, code=b"NZSE"):
        return struct.pack(">IIII8s8s20s7s4sB", 0x80371240, 0xF, 0x80080060, 0x144B, self.rng.randbytes(8), bytes(8),
                           b"ZELDA MAJORA'S MASK ", bytes(7), code, 0)

    def pack(self, compressed):
        """The .z64 image: files, file table, and the filler the real builds use at the end."""
        rng, out, table = random.Random(self.rng.random()), bytearray(), []
        plain = {"makerom", "boot", "dmadata", "Audiobank", "Audioseq", "Audiotable"}
        for name in self.t["files"]:
            raw, (vs, ve) = self.files[name], self.vrom[name]
            if name.endswith("_syms"):
                table.append((vs, ve, 0xFFFFFFFF, 0xFFFFFFFF))
                if not compressed:
                    out += bytes(ve - len(out))
                continue
            if not compressed:
                out += bytes(vs - len(out)) + raw
                table.append((vs, ve, vs, 0))
            elif name in plain or rng.random() < .1:
                table.append((vs, ve, len(out), 0))
                out += raw + bytes(-len(raw) % 16)
            else:
                packed = yaz0(raw, rng.getrandbits(31) if rng.random() < .5 else 0)
                table.append((vs, ve, len(out), len(out) + len(packed)))
                out += packed
        start = self.t["dmadata_start"]
        out[start:start + 16 * len(table)] = b"".join(struct.pack(">4I", *e) for e in table)
        out[start + 16 * len(table):start + 16 * len(table) + 16] = bytes(16)
        if compressed:
            size = -(-len(out) // 0x800000) * 0x800000
            out += (bytes(range(256)) * (size // 256))[len(out):]
        else:
            out += bytes(-len(out) % 0x1000)
            out += b"\xFF" * (-len(out) % 0x20000)
        return bytes(out)


def swap(z64, order):
    """The same image in another byte order, done with whole numbers instead of byte slices."""
    import array
    a = array.array("I" if order == "n64" else "H", z64)
    a.byteswap()
    return a.tobytes()
