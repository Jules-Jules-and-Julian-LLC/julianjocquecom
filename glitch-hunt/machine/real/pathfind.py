"""Walking routes on a scene's real floor (from machine/romdata/extract.py's private JSON). Not a proof that Link can walk there: play it."""
import glob, heapq, json, math, os
OUT = os.environ.get("MM_MAPS", "/tmp/claude-0/s/758334020455/scratchpad/romdata-out")


class Floor:
    def __init__(self, scene_file, cell=20, step=26, wall_gap=18):
        d = json.load(open(glob.glob(f"{OUT}/scenes/{scene_file}")[0])); v = d["vertices"]; self.cell, self.step = cell, step
        self.h = {}; self.wall = set()
        for p in d["polys"]:
            a, b, c = (v[i & 0x1FFF] for i in p[1:4]); ny = p[5] / 32767
            xs, zs = [q[0] for q in (a, b, c)], [q[2] for q in (a, b, c)]
            if ny > 0.7:
                D = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
                if not D: continue
                for i in range(math.floor(min(xs) / cell), math.ceil(max(xs) / cell) + 1):
                    for j in range(math.floor(min(zs) / cell), math.ceil(max(zs) / cell) + 1):
                        x, z = i * cell, j * cell
                        s = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / D
                        t = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / D
                        if min(s, t, 1 - s - t) >= -1e-6: self.h.setdefault((i, j), []).append(s * a[1] + t * b[1] + (1 - s - t) * c[1])
            elif abs(ny) < 0.5:                                        # wall: block cells near its base line
                pts = [a, b, c]
                for q, r in ((a, b), (b, c), (c, a)):
                    n = max(1, int(math.dist(q, r) / 10))
                    for k in range(n + 1):
                        w = [q[m] + (r[m] - q[m]) * k / n for m in range(3)]
                        for di in range(-1, 2):
                            for dj in range(-1, 2):
                                i, j = round(w[0] / cell) + di, round(w[2] / cell) + dj
                                if math.hypot(i * cell - w[0], j * cell - w[2]) < wall_gap: self.wall.add((i, j, round(w[1] / 30)))
    def blocked(self, i, j, y):
        k = round(y / 30); return any((i, j, k + m) in self.wall for m in (1, 2))
    def route(self, start, goal):
        """[(x, y, z), ...] or None; drops down are allowed, climbs up to one step are."""
        c = self.cell; near = lambda p: min(((abs(h - p[1]), (i, j, h)) for i in range(round(p[0] / c) - 1, round(p[0] / c) + 2)
                                             for j in range(round(p[2] / c) - 1, round(p[2] / c) + 2) for h in self.h.get((i, j), [])), default=(0, None))[1]
        s, g = near(start), near(goal)
        if not s or not g: return None
        q, seen, back = [(0, s)], {s: 0}, {}
        while q:
            d, n = heapq.heappop(q)
            if n[:2] == g[:2] and abs(n[2] - g[2]) < 30:
                out = [n]
                while n in back: n = back[n]; out.append(n)
                return [(i * c, h, j * c) for i, j, h in reversed(out)]
            if d > seen[n]: continue
            for di in (-1, 0, 1):
                for dj in (-1, 0, 1):
                    if not (di or dj): continue
                    for h in self.h.get((n[0] + di, n[1] + dj), []):
                        if h - n[2] > self.step or n[2] - h > 60: continue
                        m = (n[0] + di, n[1] + dj, h); e = d + math.hypot(di, dj) + (6 if self.blocked(*m) else 0)
                        if e < seen.get(m, 1e9): seen[m] = e; back[m] = n; heapq.heappush(q, (e, m))
        return None


def follow(L, route, every=3, near=25):
    """Walk a route with the stick; returns True if Link got to its end."""
    pts = route[::every] + [route[-1]]
    return all(L.walk_to(p[0], p[2], near=near, limit=80) for p in pts)
