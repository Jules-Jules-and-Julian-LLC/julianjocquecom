"""Scene JSON (from machine/romdata/ or synth.py) -> the flat file the engine reads, plus lookups used by the report."""
import json, os, struct

def s16(v):
    v = int(v) & 0xFFFF
    return v - 0x10000 if v & 0x8000 else v

def flag_bits(idx, flags):
    """COLPOLY flags may arrive inside the vertex number, as the raw u16, or as the 3-bit value."""
    f = int(idx) & 0xE000
    if flags is not None:
        flags = int(flags)
        f |= (flags << 13) & 0xE000 if 0 <= flags <= 7 else flags & 0xE000
    return f

def vec(o):
    """position out of [x,y,z], {"pos": ...} or {"x":..,"y":..,"z":..}"""
    if isinstance(o, dict):
        for k in ("pos", "position", "min", "minPos", "min_pos"):
            if k in o: return vec(o[k])
        if "x" in o: return [o["x"], o["y"], o["z"]]
        return None
    if isinstance(o, (list, tuple)) and len(o) >= 3 and all(isinstance(v, (int, float)) for v in o[:3]): return list(o[:3])
    return None

def water(o):
    if isinstance(o, dict):
        p = vec(o); p = p or [0, 0, 0]
        g = lambda *k: next((o[x] for x in k if x in o), 0)
        return p + [g("xLength", "x_length", "xlen", "width"), g("zLength", "z_length", "zlen", "depth"), g("properties", "props")]
    return (list(o) + [0] * 6)[:6]

class Scene:
    def __init__(self, path):
        self.path = path
        d = self.d = json.load(open(path))
        self.name = str(d.get("scene") if d.get("scene") is not None else os.path.splitext(os.path.basename(path))[0])
        self.title, sid0 = None, None
        if isinstance(d.get("scene"), dict):
            self.name, self.title, sid0 = str(d["scene"].get("name") or d["scene"].get("id")), d["scene"].get("title"), d["scene"].get("id")
        self.verts = [[s16(c) for c in v[:3]] for v in d["vertices"]]
        self.polys = []
        for p in d["polys"]:
            fa = p[8] if len(p) > 8 else None; fb = p[9] if len(p) > 9 else None
            self.polys.append((int(p[0]), int(p[1]) & 0x1FFF, int(p[2]) & 0x1FFF, int(p[3]) & 0x1FFF, s16(p[4]), s16(p[5]), s16(p[6]), s16(p[7]),
                               flag_bits(p[1], fa), flag_bits(p[2], fb)))
        self.surf = [[int(w) & 0xFFFFFFFF for w in s[:2]] for s in d.get("surface_types", [])] or [[0, 0]]
        n = max([p[0] for p in self.polys] + [0]) + 1
        self.surf += [[0, 0]] * (n - len(self.surf))
        self.water = [water(w) for w in d.get("water_boxes") or []]
        self.exits = d.get("exits") or []
        self.spawns = [v for v in (vec(s) for s in d.get("spawns") or []) if v]
        self.exit_targets = d.get("exit_targets") or []
        self.rooms = d.get("rooms") or []
        if self.rooms and isinstance(self.rooms[0], list): self.rooms = self.rooms[0]  # romdata: one list per layer
        self.trans = d.get("transition_actors") or []
        b = d.get("bounds") or d.get("min_bounds") and [d["min_bounds"], d["max_bounds"]]
        if isinstance(b, dict): b = [b.get("min"), b.get("max")]
        if b and len(b) == 6: b = [b[:3], b[3:]]
        if not b or not b[0] or not b[1]:
            b = [[min(v[i] for v in self.verts) for i in range(3)], [max(v[i] for v in self.verts) for i in range(3)]]
        self.bounds = [int(x) for x in b[0]] + [int(x) for x in b[1]]
        sid = sid0 if sid0 is not None else d.get("scene_id", d.get("id", d.get("scene_index")))
        if sid is None and isinstance(d.get("scene"), int): sid = d["scene"]
        self.id = int(sid) if isinstance(sid, int) else SCENE_IDS.get(self.name.upper().replace("SCENE_", ""), 0x0A)

    def write(self, out):
        i32 = [0x434C4950, self.id, len(self.verts), len(self.polys), len(self.surf), len(self.water), len(self.spawns)] + self.bounds
        for v in self.verts: i32 += v
        for t, a, b, c, nx, ny, nz, dist, fa, fb in self.polys: i32 += [t, a | fa, b | fb, c, nx, ny, nz, dist]
        for w in self.surf: i32 += [w[0] - (1 << 32) if w[0] >> 31 else w[0], w[1] - (1 << 32) if w[1] >> 31 else w[1]]
        for w in self.water:
            w = [int(x) for x in w]; i32 += w[:5] + [w[5] - (1 << 32) if w[5] >> 31 else w[5]]
        for s in self.spawns: i32 += [int(round(x)) for x in s]
        open(out, "wb").write(struct.pack("<%di" % len(i32), *i32))

    def tri(self, i): return [self.verts[k] for k in self.polys[i][1:4]]
    def is_floor(self, i): return self.polys[i][5] > 16383
    def is_wall(self, i): return -26213 <= self.polys[i][5] <= 16383
    def exit_of(self, i): return (self.surf[self.polys[i][0]][0] >> 8) & 0x1F

def scene_ids(mm="/home/user/zeldaret/mm"):
    """names -> scene numbers from the decomp's scene table (three scenes use their own collision grid size)"""
    import re
    ids = {}
    try:
        for l in open(mm + "/include/tables/scene_table.h"):
            m = re.match(r"/\* 0x([0-9A-F]+) \*/ DEFINE_SCENE\((\w+), (\w+)", l)
            if m: ids[m.group(2).upper()] = ids[m.group(3).upper().replace("SCENE_", "")] = int(m.group(1), 16)
    except OSError: pass
    return ids
SCENE_IDS = scene_ids()
