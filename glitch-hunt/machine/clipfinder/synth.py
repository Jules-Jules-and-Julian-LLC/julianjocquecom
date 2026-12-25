"""SYNTHETIC test scenes only (no game data): towns of ledges, walls, gates, ramps and slopes with known answers."""
import json, math, random

EXIT = lambda n: [(n & 0x1F) << 8, 0]

class Mesh:
    def __init__(self):
        self.v, self.p, self.vi, self.surf, self.si = [], [], {}, [[0, 0]], {(0, 0): 0}
        self.spawns, self.exits, self.water, self.rooms = [], [], [], [{"actors": []}]
    def vert(self, x, y, z):
        k = (int(round(x)), int(round(y)), int(round(z)))
        if k not in self.vi: self.vi[k] = len(self.v); self.v.append(list(k))
        return self.vi[k]
    def stype(self, w):
        w = tuple(w)
        if w not in self.si: self.si[w] = len(self.surf); self.surf.append(list(w))
        return self.si[w]
    def tri(self, a, b, c, st=0):
        ia, ib, ic = self.vert(*a), self.vert(*b), self.vert(*c)
        a, b, c = self.v[ia], self.v[ib], self.v[ic]
        u = [b[i] - a[i] for i in range(3)]; w = [c[i] - a[i] for i in range(3)]
        n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]
        l = math.sqrt(sum(x * x for x in n))
        if l < 1e-6: return
        n = [x / l for x in n]; d = -sum(n[i] * a[i] for i in range(3))
        self.p.append([st, ia, ib, ic] + [int(x * 32767) for x in n] + [int(round(d)), 0, 0])
    def quad(self, a, b, c, d, st=0): self.tri(a, b, c, st); self.tri(a, c, d, st)
    def floor(self, x0, z0, x1, z1, y, st=0, n=400):
        """flat floor facing up, cut in tiles of at most n units"""
        xs = cuts(x0, x1, n); zs = cuts(z0, z1, n)
        for xa, xb in zip(xs, xs[1:]):
            for za, zb in zip(zs, zs[1:]): self.quad((xa, y, za), (xa, y, zb), (xb, y, zb), (xb, y, za), st)
    def slope(self, x0, x1, ya, za, yb, zb, st=0, n=400):
        """ramp facing up, spans x0..x1, height ya at za to yb at zb (za < zb)"""
        xs = cuts(x0, x1, n)
        for xa, xb in zip(xs, xs[1:]): self.quad((xa, ya, za), (xa, yb, zb), (xb, yb, zb), (xb, ya, za), st)
    def wall(self, xa, za, xb, zb, y0, y1, st=0, n=400):
        """upright wall; its front is on the left hand when looking from a to b with +x right and +z down"""
        L = math.hypot(xb - xa, zb - za); k = max(1, int(math.ceil(L / n)))
        for i in range(k):
            p = (xa + (xb - xa) * i / k, za + (zb - za) * i / k); q = (xa + (xb - xa) * (i + 1) / k, za + (zb - za) * (i + 1) / k)
            self.quad((p[0], y0, p[1]), (p[0], y1, p[1]), (q[0], y1, q[1]), (q[0], y0, q[1]), st)
    def dump(self, path, name, truth=None):
        json.dump({"scene": name, "synthetic": True, "vertices": self.v, "polys": self.p, "surface_types": self.surf, "water_boxes": self.water,
                   "exits": self.exits, "spawns": self.spawns, "transition_actors": [], "rooms": self.rooms, "truth": truth or []}, open(path, "w"))

def cuts(a, b, n):
    k = max(1, int(math.ceil(abs(b - a) / n))); return [a + (b - a) * i / k for i in range(k + 1)]

def simple(drop=200, wall=433, behind=0, far=900, top=400):
    """the c014-0 mesh: platform, cliff, flat floor, upright wall. walls facing -z are drawn from x- to x+"""
    m = Mesh(); X = 1200
    m.floor(-X, -2600, X, 0, drop)
    m.wall(X, 0, -X, 0, 0, drop)
    m.floor(-X, 0, X, wall, 0)
    m.wall(-X, wall, X, wall, 0, top)
    if behind is not None: m.floor(-X, wall, X, wall + far, behind)
    m.spawns = [[0, drop, -1000]]
    return m

# ---- islands with one planted feature each. Expected answers come from leads/harness-c014-0/results/*.txt, not from this tool.
SPIKED = {160: 406, 184: 433, 200: 433, 260: 514, 300: 541, 500: 730}   # drop -> best wall distance, spiked roll
PLAIN = {118: 261, 130: 261, 160: 284, 200: 331, 300: 401, 600: 635}    # drop -> best wall distance, plain roll
RAMPS = [(30, 18), (27, 18), (25, 15), (30, 24), (36, 24)]              # steep ramp (height, depth) in front of a wall, level ground

class Frame:
    """local x (across), z (forward) of an island -> world"""
    def __init__(self, m, cx, cz, ang, y): self.m, self.cx, self.cz, self.c, self.s, self.y = m, cx, cz, math.cos(ang), math.sin(ang), y
    def P(self, x, z): return (self.cx + x * self.c + z * self.s, self.cz - x * self.s + z * self.c)
    def quad(self, pts, st=0):
        w = [(self.P(x, z)[0], y + self.y, self.P(x, z)[1]) for x, y, z in pts]; self.m.quad(*w, st)
    def floor(self, x0, z0, x1, z1, y, st=0):
        for xa, xb in zip(cuts(x0, x1, 400), cuts(x0, x1, 400)[1:]):
            for za, zb in zip(cuts(z0, z1, 400), cuts(z0, z1, 400)[1:]): self.quad([(xa, y, za), (xa, y, zb), (xb, y, zb), (xb, y, za)], st)
    def slope(self, x0, x1, ya, za, yb, zb, st=0):
        for xa, xb in zip(cuts(x0, x1, 400), cuts(x0, x1, 400)[1:]): self.quad([(xa, ya, za), (xa, yb, zb), (xb, yb, zb), (xb, ya, za)], st)
    def near(self, x0, x1, z, y0, y1, st=0):  # wall facing back towards the start
        n = len(self.m.p)
        for xa, xb in zip(cuts(x0, x1, 400), cuts(x0, x1, 400)[1:]): self.quad([(xa, y0, z), (xa, y1, z), (xb, y1, z), (xb, y0, z)], st)
        return list(range(n, len(self.m.p)))
    def far(self, x0, x1, z, y0, y1, st=0):   # wall facing forward
        for xa, xb in zip(cuts(x0, x1, 400), cuts(x0, x1, 400)[1:]): self.quad([(xa, y0, z), (xb, y0, z), (xb, y1, z), (xa, y1, z)], st)

def islands(seed, n=16):
    r = random.Random(seed); m = Mesh(); truth = []; m.exits = [0x1000 + i for i in range(20)]; m.rooms = [{"num": 0, "actors": []}, {"num": 1, "actors": []}]
    kinds = ["spiked", "plain", "ramp", "gate", "low", "far", "gentle", "close", "kerb"]
    side = int(math.ceil(math.sqrt(n)))
    for i in range(n):
        kind = kinds[i % len(kinds)] if i < len(kinds) else r.choice(kinds)
        f = Frame(m, (i % side) * 3300, (i // side) * 3300, r.uniform(0, 2 * math.pi) if i % 3 else r.choice([0, math.pi / 2, math.pi, math.pi / 4]), r.choice([0, 100, -150]))
        w = r.choice([160, 260, 400]); behind = r.choice(["floor", "exit", "out of bounds", "water"]); drop, ramp, top, want = 0, None, 300, []
        if kind == "spiked": drop = r.choice(list(SPIKED)); wall = SPIKED[drop]; want = ["spiked"]
        elif kind == "plain": drop = r.choice(list(PLAIN)); wall = PLAIN[drop]; want = ["plain"]
        elif kind == "gate": drop = 200; wall = 433; want = ["spiked"]; behind = "floor"
        elif kind == "ramp": ramp = r.choice(RAMPS); wall = 700; want = ["spiked"]
        elif kind == "low": drop = r.choice([40, 60, 80, 100, 110]); wall = r.randrange(120, 420)
        elif kind == "far": drop = 200; wall = r.randrange(480, 600)
        elif kind == "close": drop = 200; wall = r.randrange(90, 220)
        elif kind == "gentle": ramp = r.choice([(30, 60), (30, 80), (20, 60)]); wall = 700
        elif kind == "kerb": drop = 200; wall = 433; top = 20; behind = "floor"
        far = wall + r.choice([200, 500]); ex = r.randrange(1, 20)
        a = len(m.p); f.floor(-w, -900 if r.random() < .5 else -1700, w, 0, drop)
        if drop: f.far(-w, w, 0, 0, drop)
        z1 = wall - (ramp[1] if ramp else 0); f.floor(-w, 0, w, z1, 0)
        if ramp: f.slope(-w, w, 0, z1, ramp[0], wall)
        tw = f.near(-w, w, wall, ramp[0] if ramp else 0, top)
        if kind == "gate": f.far(-w, w, wall + 4, 0, top)
        by = 0 if kind != "kerb" else top
        if behind == "water": by = -60
        if behind != "out of bounds":
            f.floor(-w, wall, w, far, by, m.stype(EXIT(ex)) if behind == "exit" else 0)
        x, z = f.P(0, -400); m.spawns.append([round(x), f.y + drop, round(z)])
        m.rooms[0]["actors"].append({"id": 1, "name": "ACTOR_A", "pos": [round(x), f.y + drop, round(z)]})
        if behind == "water":
            q = [f.P(sx * w, zz) for sx in (-1, 1) for zz in (wall, far)]; x0 = min(p[0] for p in q); z0 = min(p[1] for p in q)
            m.water.append({"min": [int(x0), int(f.y - 5), int(z0)], "x_length": int(max(p[0] for p in q) - x0), "z_length": int(max(p[1] for p in q) - z0), "properties": 0})
        x, z = f.P(0, (wall + far) / 2); m.rooms[1]["actors"].append({"id": 2, "name": "ACTOR_B", "pos": [round(x), f.y + by + 5, round(z)]})
        truth.append({"island": i, "kind": kind, "drop": drop, "wall_dist": wall, "ramp": ramp, "rolls": want, "behind": behind, "exit": ex if behind == "exit" else 0, "wall_polys": tw, "polys": [a, len(m.p)]})
    return m, truth

def town(seed, size=1500, houses=9, steep=3, terrain=0):
    """random houses (walls and flat roofs), ramps and kerbs on a ground plane. No planned answers: compared with brute force."""
    r = random.Random(seed); m = Mesh(); m.exits = [1, 2, 3]
    def ground(x, z): return 0 if not terrain else 60 * math.sin(x / 700.0) * math.cos(z / 900.0) * terrain
    boxes = []
    for _ in range(houses * 30):
        if len(boxes) >= houses: break
        w, d = r.randrange(160, 420, 10), r.randrange(160, 420, 10); x, z = r.randrange(0, size - w, 10), r.randrange(0, size - d, 10)
        if all(x + w + 60 < b[0] or b[2] + 60 < x or z + d + 60 < b[1] or b[3] + 60 < z for b in boxes): boxes.append((x, z, x + w, z + d, r.choice([90, 124, 130, 162, 170, 200, 210, 260, 310])))
    xs = sorted(set([0, size] + [b[0] for b in boxes] + [b[2] for b in boxes] + cuts(0, size, 250))); zs = sorted(set([0, size] + [b[1] for b in boxes] + [b[3] for b in boxes] + cuts(0, size, 250)))
    for xa, xb in zip(xs, xs[1:]):
        for za, zb in zip(zs, zs[1:]):
            c = ((xa + xb) / 2, (za + zb) / 2)
            if any(b[0] < c[0] < b[2] and b[1] < c[1] < b[3] and b[4] % 4 for b in boxes): continue  # some houses are hollow, some have a floor
            m.quad((xa, ground(xa, za), za), (xa, ground(xa, zb), zb), (xb, ground(xb, zb), zb), (xb, ground(xb, za), za))
    for x0, z0, x1, z1, h in boxes:
        m.wall(x0, z0, x1, z0, -40, h); m.wall(x1, z0, x1, z1, -40, h); m.wall(x1, z1, x0, z1, -40, h); m.wall(x0, z1, x0, z0, -40, h)
        m.floor(x0, z0, x1, z1, h)
    for x0, z0, x1, z1, h in boxes[:steep]:  # a steep skirt along the north wall
        rh, rw = r.choice(RAMPS)
        if z0 - rw > 5: m.slope(x0, x1, 0, z0 - rw, rh, z0)
    m.wall(0, size, size, size, -40, 500); m.wall(size, 0, 0, 0, -40, 500); m.wall(0, 0, 0, size, -40, 500); m.wall(size, size, size, 0, -40, 500)
    m.spawns = [[5, 5, 5]]
    return m
