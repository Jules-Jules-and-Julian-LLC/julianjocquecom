"""Top view and side view of one spot, as one SVG."""
import math
from xml.sax.saxutils import escape

INK, SOFT, RED, BLUE, GREEN = "#1f2430", "#8a90a0", "#d0342c", "#2459c4", "#2f8f5b"

def clip_poly(pts, x0, z0, x1, z1):
    for ax, lim, keep in ((0, x0, 1), (0, x1, -1), (1, z0, 1), (1, z1, -1)):
        out = []
        for i, p in enumerate(pts):
            q = pts[i - 1]; pin = (p[ax] - lim) * keep >= 0; qin = (q[ax] - lim) * keep >= 0
            if pin != qin:
                t = (lim - q[ax]) / (p[ax] - q[ax]); out.append((q[0] + (p[0] - q[0]) * t, q[1] + (p[1] - q[1]) * t))
            if pin: out.append(p)
        pts = out
        if not pts: return []
    return pts

def picture(sc, s, W=1100):
    path = s["path"]; cross = s["cross_index"]; wall_grp = s["wall"]
    xs = [p[0] for p in path] + [s["edge"][0]]; zs = [p[2] for p in path] + [s["edge"][2]]
    m = 140; span = max(max(xs) - min(xs), max(zs) - min(zs), 300) + 2 * m; cx, cz = (max(xs) + min(xs)) / 2, (max(zs) + min(zs)) / 2
    PW = W // 2 - 30; PH = PW; k = PW / span; x0, z0, x1, z1 = cx - span / 2, cz - span / 2, cx + span / 2, cz + span / 2
    TX = lambda x: 20 + (x - x0) * k; TZ = lambda z: 90 + (z - z0) * k
    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" font-family="system-ui, sans-serif" font-size="13" fill="%s">' % (W, PH + 215, INK), '<rect width="100%" height="100%" fill="#fbfbf9"/>',
         '<text x="20" y="28" font-size="19" font-weight="600">%d. %s: %s roll, wall at (%.0f, %.0f)</text>' % (s.get("rank", 0), escape(s["scene"]), s["roll"], s["wall_at"][0], s["wall_at"][2]),
         '<text x="20" y="50" fill="%s">%.0f%% of start offsets on the best line, %.0f%% with careless aim. Behind the wall: %s%s</text>' % (SOFT, 100 * s["best_rate"], 100 * s["aim_rate"], escape(s["behind"]), "" if s["behind"] == "out of bounds" else ", reachable on foot" if s["walk"] else ", reachable by climbing or jumping" if s["reach_start"] else ", not reachable from the start"),
         '<text x="20" y="80" font-weight="600">From above (north is up)</text>', '<text x="%d" y="80" font-weight="600">From the side, along the roll</text>' % (W // 2 + 10)]
    # ---- top view
    tris = [(i, sc.tri(i)) for i in range(len(sc.polys))]
    fl = [(max(p[1] for p in t), i, t) for i, t in tris if sc.is_floor(i) and max(p[0] for p in t) > x0 and min(p[0] for p in t) < x1 and max(p[2] for p in t) > z0 and min(p[2] for p in t) < z1]
    ys = [sum(p[1] for p in t) / 3 for _, _, t in fl] or [0]; lo, hi = min(ys), max(ys)
    for y, i, t in sorted(fl):
        pts = clip_poly([(p[0], p[2]) for p in t], x0, z0, x1, z1)
        if len(pts) < 3: continue
        g = 236 - int(70 * ((sum(p[1] for p in t) / 3 - lo) / (hi - lo) if hi > lo else 0)); ex = sc.exit_of(i)
        o.append('<polygon points="%s" fill="%s" stroke="#cfd2da" stroke-width="0.5"/>' % (" ".join("%.1f,%.1f" % (TX(a), TZ(b)) for a, b in pts), "#f2c14e" if ex else "rgb(%d,%d,%d)" % (g, g + 2, min(255, g + 9))))
    def seg(a, b, col, w):
        q = clip_poly([a, b, a], x0, z0, x1, z1)
        if len(q) >= 2: o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="%s"/>' % (TX(q[0][0]), TZ(q[0][1]), TX(q[1][0]), TZ(q[1][1]), col, w))
    grp = [i for i in range(len(sc.polys)) if sc.is_wall(i) and same_plane(sc, i, wall_grp)]; gs = set(grp)
    for i, t in tris:
        if not sc.is_wall(i) or i in gs or max(p[0] for p in t) < x0 or min(p[0] for p in t) > x1 or max(p[2] for p in t) < z0 or min(p[2] for p in t) > z1: continue
        a, b = widest(t); seg(a, b, "#4a5164", 1.4)
    for i in grp: seg(*widest(sc.tri(i)), RED, 3)
    dots(o, [(TX(p[0]), TZ(p[2])) for p in path], cross)
    L = nice(span / 5); o.append('<line x1="24" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="2"/><text x="24" y="%.1f">%d units</text>' % (PH + 84, 24 + L * k, PH + 84, INK, PH + 78, L))
    o.append('<rect x="20" y="90" width="%d" height="%d" fill="none" stroke="#c5c9d3"/>' % (PW, PH))
    # ---- side view: cut the mesh with the upright plane through the path
    ox, _, oz = s["edge"]; a = math.radians(s["dir_deg"]); dx, dz = math.sin(a), math.cos(a)
    al = [(p[0] - ox) * dx + (p[2] - oz) * dz for p in path]; hs = [p[1] for p in path[:cross + 6]]
    u0, u1 = min(al) - 60, max(al[min(cross + 5, len(al) - 1)], al[cross]) + 90; v0, v1 = min(hs) - 70, max(hs) + 110
    X0 = W // 2 + 10; k2 = min(PW / (u1 - u0), PH / (v1 - v0)); U = lambda u: X0 + (u - u0) * k2; V = lambda v: 90 + PH - 20 - (v - v0) * k2
    o.append('<clipPath id="c"><rect x="%d" y="90" width="%d" height="%d"/></clipPath><g clip-path="url(#c)">' % (X0, PW, PH))
    for i, t in tris:
        d = [(p[0] - ox) * dz - (p[2] - oz) * dx for p in t]
        if min(d) > 0 or max(d) < 0: continue
        q = []
        for j in range(3):
            d0, d1 = d[j - 1], d[j]
            if (d0 <= 0 < d1) or (d1 <= 0 < d0):
                f = d0 / (d0 - d1); p = [t[j - 1][n] + (t[j][n] - t[j - 1][n]) * f for n in range(3)]; q.append(((p[0] - ox) * dx + (p[2] - oz) * dz, p[1]))
        if len(q) < 2 or max(q[0][0], q[1][0]) < u0 - 50 or min(q[0][0], q[1][0]) > u1 + 50: continue
        col, w = (RED, 4) if i in gs else (GREEN, 2.5) if sc.is_floor(i) else ("#4a5164", 1.8)
        o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="%s"/>' % (U(q[0][0]), V(q[0][1]), U(q[1][0]), V(q[1][1]), col, w))
    dots(o, [(U(u), V(p[1])) for u, p in zip(al, path)], cross, 19.5 * k2)
    o.append('</g><rect x="%d" y="90" width="%d" height="%d" fill="none" stroke="#c5c9d3"/>' % (X0, PW, PH))
    y = PH + 112
    for c, t in ((RED, "the wall you go through"), (BLUE, "each dot is one game frame"), (GREEN, "floor (side view)"), ("#f2c14e", "loading zone")):
        o.append('<rect x="%d" y="%d" width="11" height="11" fill="%s"/><text x="%d" y="%d">%s</text>' % (20 + 230 * ((RED, BLUE, GREEN, "#f2c14e").index(c)), y, c, 36 + 230 * ((RED, BLUE, GREEN, "#f2c14e").index(c)), y + 10, t))
    for j, l in enumerate(wrap(" ".join(s.get("words", ["", "", ""])), 165)[:4]): o.append('<text x="20" y="%d" font-size="12.5" fill="#4a5164">%s</text>' % (y + 34 + 17 * j, escape(l)))
    return "\n".join(o) + "\n</svg>\n"

def wrap(t, n):
    out, l = [], ""
    for w in t.split():
        if len(l) + len(w) > n: out.append(l); l = ""
        l += (" " if l else "") + w
    return out + [l]
def nice(v):
    e = 10 ** math.floor(math.log10(v)); return int(max(x * e for x in (1, 2, 5) if x * e <= v))
def widest(t):
    p = [(a[0], a[2]) for a in t]; return max(((p[i], p[j]) for i in range(3) for j in range(i)), key=lambda q: (q[0][0] - q[1][0]) ** 2 + (q[0][1] - q[1][1]) ** 2)
def same_plane(sc, i, j):
    a, b = sc.polys[i], sc.polys[j]
    if (a[4] * b[4] + a[5] * b[5] + a[6] * b[6]) / 32767 ** 2 < 0.9995 or abs(a[7] - b[7]) > 3: return False
    return i == j or max(abs(sc.verts[p][0] - sc.verts[q][0]) + abs(sc.verts[p][2] - sc.verts[q][2]) for p in a[1:4] for q in b[1:4]) < 2500
def dots(o, pts, cross, ball=0):
    o.append('<polyline points="%s" fill="none" stroke="%s" stroke-width="1.5"/>' % (" ".join("%.1f,%.1f" % p for p in pts), BLUE))
    for i, p in enumerate(pts): o.append('<circle cx="%.1f" cy="%.1f" r="3" fill="%s"/>' % (p[0], p[1], RED if i == cross else BLUE))
    if ball:
        for i in (cross - 1, cross): o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="none" stroke="%s" stroke-dasharray="4 3"/>' % (pts[i][0], pts[i][1] - ball, ball, BLUE))
    o.append('<circle cx="%.1f" cy="%.1f" r="6" fill="none" stroke="%s" stroke-width="2"/>' % (*pts[0], BLUE))
