#!/usr/bin/env python3
"""Every hall (actor En_Holl, the unseen plane that changes rooms) in the game, and which of them Link can step around.

    python3 machine/romdata/halls.py YOUR_FILE.z64 [--scene "Deku Palace"] [--all] [--unverified]
    python3 machine/romdata/halls.py --selftest

For leads/room-loads-twice.md: it looks for the places where a room can be loaded twice. It uses extract.py from this
folder and writes nothing. "Can step around" is judged on the scene's own collision: floor under every step, no wall in
between. Moving objects (gates, doors, platforms), water and flying are not looked at.
Tested on made-up scenes only (--selftest); no game file has been read with it yet."""
import argparse
import json
import math
import sys
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import extract

KIND = {0: "visible", 1: "hole", 2: "transparent", 3: "hole with fade", 4: "scene exit"}      # z_en_holl.h
LOOSE = {0x02: "red rupee", 0x06: "heart piece", 0x07: "heart container", 0x11: "small key", 0x13: "huge rupee",
         0x14: "purple rupee"}                                                               # z_en_item00.h


def ids(tables):
    names = tables["actors"] if isinstance(tables["actors"], list) else list(tables["actors"])
    names = [n if isinstance(n, str) else (n[0] if n else None) for n in names]
    found = {(n or "").lower().removeprefix("actor_"): i for i, n in enumerate(names)}
    return {k: found[k] for k in ("en_holl", "door_ana", "en_item00", "en_elforg", "en_sw", "en_si")}


# -- a little geometry on the scene's collision

def triangles(s, x, z, reach):
    out = []
    for p in s["polys"]:
        t = [s["vertices"][i] for i in p[1:4]]
        if (min(v[0] for v in t) <= x + reach and max(v[0] for v in t) >= x - reach
                and min(v[2] for v in t) <= z + reach and max(v[2] for v in t) >= z - reach):
            out.append((*t, p[5] / 32767))
    return out


def floor(tris, x, z, low, high):
    best = None
    for a, b, c, up in tris:
        d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
        if up <= 0.5 or not d:
            continue
        u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d
        v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d
        if min(u, v, 1 - u - v) >= -1e-6:
            y = u * a[1] + v * b[1] + (1 - u - v) * c[1]
            if low <= y <= high and (best is None or y > best):
                best = y
    return best


def cross(a, b):
    return a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def sub(a, b):
    return a[0] - b[0], a[1] - b[1], a[2] - b[2]


def wall(tris, p, q):
    way = sub(q, p)
    for a, b, c, up in tris:
        if up > 0.5:
            continue
        e, f, from_a = sub(b, a), sub(c, a), sub(p, a)
        h = cross(way, f)
        det = dot(e, h)
        if abs(det) < 1e-9:
            continue
        g = cross(from_a, e)
        u, v, t = dot(from_a, h) / det, dot(way, g) / det, dot(f, g) / det
        if u >= 0 and v >= 0 and u + v <= 1 and 0 <= t <= 1:
            return True
    return False


def can_walk(tris, points, low, high):
    """Floor under every point, no step of more than 30 up, no wall at knee or waist height between two points."""
    last = None
    for x, z in points:
        y = floor(tris, x, z, low, high)
        if y is None:
            return False
        if last and (y - last[1] > 30 or any(wall(tris, (last[0], last[1] + up, last[2]), (x, y + up, z)) for up in (25, 45))):
            return False
        last = x, y, z
    return True


# -- one hall

def look(s, t, ikana):
    """Where Link can leave the box of a visible hall sideways, and whether the opening is wider than the box."""
    half, low = (280, -90) if ikana else (150, -50)                 # z_en_holl.c:174-180
    x0, y0, z0 = t["pos"]
    turn = t["rot"][1] * math.pi / 0x8000
    cos, sin = math.cos(turn), math.sin(turn)
    tris = triangles(s, x0, z0, half + 500)

    def at(x, z):
        return x0 + x * cos + z * sin, z0 - x * sin + z * cos

    side_exit = {}
    for side, sign in ((0, -1), (1, 1)):                            # sides[0] is the side with local z < 0
        side_exit[side] = [name for name, way in (("x-", -1), ("x+", 1)) if any(
            can_walk(tris, [at(way * x, sign * depth) for x in range(0, half + 51, 25)], y0 + low, y0 + 200)
            for depth in (120, 140, 90, 60, 30))]
    beside = [name for name, way in (("x-", -1), ("x+", 1)) if any(
        can_walk(tris, [at(way * x, z) for z in range(-175, 176, 25)], y0 + low, y0 + 200)
        for x in range(half + 15, half + 450, 30))]
    return side_exit, beside


def halls(s, tables, sizes=None):
    """One dict per hall and layer, with the ways to load a room twice that start there."""
    known = ids(tables)
    out, seen = [], set()
    for layer, header in enumerate(s["by_layer"]):
        rooms = {r["room"]: r["actors"] for r in s["rooms"][layer]}
        entries = [(n, t) for n, t in enumerate(header["transition_actors"]) if t["id"] == known["en_holl"]]
        prize, grotto = {}, set()
        for r, actors in rooms.items():
            c = Counter(LOOSE[a["params"] & 0xFF] for a in actors if a["id"] == known["en_item00"] and a["params"] & 0xFF in LOOSE)
            c.update("stray fairy" for a in actors if a["id"] == known["en_elforg"] and a["params"] & 0xF == 0)
            c.update("skulltula" for a in actors if a["id"] in (known["en_sw"], known["en_si"]))
            prize[r] = dict(c)
            if any(a["id"] == known["door_ana"] for a in actors):
                grotto.add(r)
        buffer = 0
        if sizes:                                                   # Room_SetupFirstRoom, z_room.c:501-532
            pairs = [{x["room"] for x in t["sides"]} for t in header["transition_actors"]]
            buffer = max([sizes[r] for r in rooms] + [sum(sizes.get(r, 0) for r in p) for p in pairs if min(p) >= 0])
        found = []
        for n, t in entries:
            kind = t["params"] >> 7 & 7
            h = {"layer": layer, "hall": n, "kind": KIND.get(kind, kind), "rooms": [x["room"] for x in t["sides"]], "pos": t["pos"],
                 "days": t["params"] & 7 if kind == 0 else None, "side_exit": {0: [], 1: []}, "beside": [], "ways": []}
            if kind == 0:
                h["side_exit"], h["beside"] = look(s, t, s["scene"]["name"] == "SCENE_IKANA")
            found.append(h)

        def way(h, how, room):
            twice = bool(sizes) and 2 * sizes.get(room, 0) > buffer
            h["ways"].append({"how": how, "doubles": room, "loose": prize.get(room, {}), "copies_overlap": twice})

        for h in found:
            for side in (0, 1):
                here, there = h["rooms"][side], h["rooms"][1 - side]
                if here < 0 or there < 0 or here == there:
                    continue
                if h["beside"]:
                    way(h, f"walk from room {there} to room {here} beside the hall, then go back through it", there)
                if not h["side_exit"][side]:
                    continue
                if here in grotto:
                    way(h, f"from room {here}: into the hall, out sideways, grotto, back through the hall", there)
                for o in found:
                    if o is h or here not in o["rooms"] or o["rooms"][0] == o["rooms"][1]:
                        continue
                    if o["kind"] in ("transparent", "hole", "hole with fade"):
                        way(h, f"from room {here}: into the hall, out sideways, to hall {o['hall']} ({o['kind']})", here)
                    elif o["kind"] == "visible" and o["side_exit"][o["rooms"].index(here)] and {*o["rooms"]} != {*h["rooms"]}:
                        way(h, f"from room {here}: into the hall, out sideways, into hall {o['hall']} from its side, through it, back", here)
        key = json.dumps([{**h, "layer": 0} for h in found], sort_keys=True)
        if key not in seen:                                         # the same halls in another layer are listed once
            seen.add(key)
            out += found
    return out


def show(s, rows, everything):
    worth = [h for h in rows if any(w["loose"] for w in h["ways"])]
    if not rows or not (everything or any(h["ways"] for h in rows)):
        return
    print(f"\n{s['scene']['title']} ({s['scene']['name']}): {len(rows)} hall(s)" + ("   <- something loose can be doubled" if worth else ""))
    for h in rows:
        if not (everything or h["ways"]):
            continue
        a, b = h["rooms"]
        sides = "; ".join(f"from room {h['rooms'][i]} sideways {' and '.join(h['side_exit'][i]) or 'no'}" for i in (0, 1)) if h["kind"] == "visible" else "not judged"
        print(f"  layer {h['layer']} hall {h['hall']}: {h['kind']}, rooms {a} | {b}, at {tuple(h['pos'])}"
              + (f", day mask {h['days']}" if h["days"] is not None else "") + f". {sides}." + (f" Open beside it: {' and '.join(h['beside'])}." if h["beside"] else ""))
        for w in h["ways"]:
            loose = ", ".join(f"{n} {what}" for what, n in w["loose"].items()) or "nothing loose of value"
            print(f"      doubles room {w['doubles']} ({loose}): {w['how']}" + (". Danger: two copies do not fit in the room buffer" if w["copies_overlap"] else ""))


# -- made-up scenes

def demo(tables, wall_from=60, wall_to=2000, side_walls=None, second=None):
    """Two flat rooms with a wall at z = 0; a doorway of +-wall_from; hall at the origin; prizes behind, grotto in front."""
    known, v, p = ids(tables), [], []

    def quad(*c):
        n = cross(sub(c[1], c[0]), sub(c[2], c[0]))
        size = math.sqrt(dot(n, n))
        at = len(v)
        v.extend(list(x) for x in c)
        p.extend([0, at, at + i, at + i + 1, *(int(k / size * 32767) for k in n), 0, 0, 0] for i in (1, 2))

    def standing(x1, z1, x2, z2):
        quad((x1, 0, z1), (x2, 0, z2), (x2, 400, z2), (x1, 400, z1))

    quad((-2000, 0, -2000), (-2000, 0, 2000), (2000, 0, 2000), (2000, 0, -2000))
    for a, b in ((-wall_to, -wall_from), (wall_from, wall_to)):
        standing(a, 10, b, 10)
        standing(a, -10, b, -10)
    for x in side_walls or ():
        standing(x, -600, x, 600)

    def actor(i, params, x, z):
        return {"id": known[i], "params": params, "pos": [x, 0, z]}

    def hall(kind, a, b, x, z):
        return {"id": known["en_holl"], "params": kind << 7 | 7, "pos": [x, 0, z], "rot": [0, 0, 0], "sides": [{"room": a}, {"room": b}]}

    t = [hall(0, 1, 0, 0, 0)] + ([hall(2, 0, 2, 600, 1200)] if second else [])
    rooms = [{"room": 0, "actors": [actor("door_ana", 0, 600, 500)]},
             {"room": 1, "actors": [actor("en_item00", 0x506, -400, -700), actor("en_item00", 0x611, 0, -700), actor("en_elforg", 0xE00, 400, -700)]},
             {"room": 2, "actors": []}]
    return {"scene": {"id": 0, "name": "SCENE_MADE_UP", "file": "none", "title": "Made-up scene"}, "vertices": v, "polys": p,
            "by_layer": [{"transition_actors": t}], "rooms": [rooms]}


def selftest(tables):
    prize = {"heart piece": 1, "small key": 1, "stray fairy": 1}

    def ways(sizes=None, **k):
        rows = halls(demo(tables, **k), tables, sizes)
        return rows, {(w["doubles"], w["how"].split(":")[0], w["copies_overlap"]): w["loose"] for w in rows[0]["ways"]}

    rows, w = ways()                                                # the scene of the native run
    assert rows[0]["side_exit"] == {0: ["x-", "x+"], 1: ["x-", "x+"]} and rows[0]["beside"] == [] and w == {(1, "from room 0", False): prize}, (rows, w)
    rows, w = ways(side_walls=(-100, 100))                          # a corridor: no way out of the box
    assert rows[0]["side_exit"] == {0: [], 1: []} and w == {}, (rows, w)
    rows, w = ways(wall_to=300)                                     # the wall ends 300 from the middle: free passage beside the box
    assert rows[0]["beside"] == ["x-", "x+"] and (1, "walk from room 1 to room 0 beside the hall, then go back through it", False) in w, (rows, w)
    rows, w = ways(second=True)                                     # a transparent hall in room 0 as well
    assert (0, "from room 0", False) in w and rows[1]["kind"] == "transparent", (rows, w)
    rows, w = ways(sizes={0: 0x8000, 1: 0x20000, 2: 0x1000})        # 2 * 0x20000 > 0x28000
    assert w == {(1, "from room 0", True): prize}, (rows, w)
    print("selftest: 5 made-up scenes judged as expected")


def main():
    ap = argparse.ArgumentParser(description="List the halls of your own Majora's Mask (N64, US) file.")
    ap.add_argument("file", nargs="?")
    ap.add_argument("--scene")
    ap.add_argument("--all", action="store_true", help="also halls from which no room can be doubled")
    ap.add_argument("--unverified", action="store_true", help="go on although the checksum is wrong (test images, hacks)")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    tables = json.loads((HERE / "tables.json").read_text())
    if a.selftest:
        return selftest(tables)
    if not a.file:
        ap.error("your game file, please")
    data = Path(a.file).read_bytes()
    try:
        rom, details = extract.identify(data, tables)
        print(details["sentence"])
    except extract.Stop as e:
        print(e)
        rom, order = extract.to_z64(data)
        if not a.unverified or order is None:
            return 1
    wanted = extract.find_scene(tables, a.scene) if a.scene else [i for i, s in enumerate(tables["scenes"]) if s[1]]
    reader = extract.Reader(extract.Rom(rom, tables))
    total = Counter()
    for _, s in reader.scenes(wanted):
        if len(s["rooms"][0]) < 2:
            continue
        size = {f.name: f.size for f, _ in reader.room_files.values()}
        rows = halls(s, tables, {r["room"]: size[r["file"]] for r in s["rooms"][0]})
        total.update(h["kind"] for h in rows)
        show(s, rows, a.all)
    print("\nHalls in all:", ", ".join(f"{n} {k}" for k, n in total.most_common()) or "none")


if __name__ == "__main__":
    sys.exit(main())
