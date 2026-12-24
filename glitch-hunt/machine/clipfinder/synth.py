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
