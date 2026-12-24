#!/usr/bin/env python3
"""Finds every place where a rolling Goron can land and go through a wall, in every scene JSON given.

  python3 clipfinder.py SCENES [SCENES ...] [-o OUT] [-j 2] [--svg 40] [--max-spots 120]

SCENES: the folder machine/romdata/extract.py wrote (or single scene .json files).
OUT (default: clipfinder-out next to SCENES): RESULTS.md (ranked, in words), results.json (everything), svg/ (pictures).
"""
import argparse, glob, json, math, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import scene as S, draw

ENGINE = os.path.join(HERE, "build", "clipfinder")
WAY = ["south", "south-east", "east", "north-east", "north", "north-west", "west", "south-west"]

def way(deg):
    """yaw in degrees to words: 0 = +z = south on the game's maps, 90 = +x = east"""
    i = int(((deg + 22.5) % 360) // 45); off = (deg - i * 45 + 180) % 360 - 180
    if abs(off) < 1.5: return "due " + WAY[i]
    return "%s (%.0f degrees %s of it)" % (WAY[i], abs(off), WAY[(i + (1 if off > 0 else -1) * 2) % 8] if i % 2 == 0 else ("clockwise" if off < 0 else "anticlockwise"))

def engine(binf, mode, *args, timeout=3600):
    r = subprocess.run([ENGINE, binf, mode] + [str(a) for a in args], capture_output=True, timeout=timeout)
    if r.returncode: raise RuntimeError("engine stopped with code %d: %s" % (r.returncode, (r.stdout[-300:] + r.stderr[-300:]).decode(errors="replace")))
    return json.loads(r.stdout.decode(errors="replace"))

# ---------------------------------------------------------------- rooms: the mesh does not say, so it is worked out from the actors
def rooms_of(sc):
    if len(sc.rooms) < 2: return {}
    floors = [(i, sc.tri(i)) for i in range(len(sc.polys)) if sc.is_floor(i)]
    lab = {}
    def under(p):
        best = None
        for i, (a, b, c) in floors:
            d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
            if not d: continue
            u = ((b[2] - c[2]) * (p[0] - c[0]) + (c[0] - b[0]) * (p[2] - c[2])) / d; v = ((c[2] - a[2]) * (p[0] - c[0]) + (a[0] - c[0]) * (p[2] - c[2])) / d
            if u < 0 or v < 0 or u + v > 1: continue
            y = u * a[1] + v * b[1] + (1 - u - v) * c[1]
            if y <= p[1] + 30 and (best is None or y > best[0]): best = (y, i)
        return best and best[1]
    for n, r in enumerate(sc.rooms):
        num = r.get("num", r.get("room", r.get("index", n))) if isinstance(r, dict) else n
        for a in (r.get("actors") or []) if isinstance(r, dict) else []:
            p = S.vec(a)
            i = p and under(p)
            if i is not None and p: lab.setdefault(i, {}).setdefault(num, 0); lab[i][num] += 1
    near, by = {}, {}
    for i, _ in floors:
        for k in sc.polys[i][1:4]: by.setdefault(tuple(sc.verts[k]), []).append(i)
    q = [(i, max(v, key=v.get)) for i, v in lab.items() if v]
    for i, n in q: near[i] = n
    while q:
        nq = []
        for i, n in q:
            for k in sc.polys[i][1:4]:
                for j in by[tuple(sc.verts[k])]:
                    if j not in near: near[j] = n; nq.append((j, n))
        q = nq
    return near

# ---------------------------------------------------------------- one scene
def value(s):
    """0..100: what the clip gets you, then how easy it is"""
    if s["new_exits"]: v = 100
    elif s["exit"] and not s["reach_start"]: v = 85
    elif s["behind"] in ("floor", "water", "exit") and not s["reach_start"] and not s["reach_spawn"]: v = 60 + min(15, 3 * math.log10(1 + s["new_area"] / 1000))
    elif s["new_exits_from_start"]: v = 55
    elif s["behind"] in ("floor", "water", "exit") and not s["reach_start"]: v = 45
    elif s["behind"] in ("floor", "water", "exit") and not s["walk"]: v = 25
    elif s["behind"] == "out of bounds": v = 20
    else: v = 10
    if not s["start_from_spawn"]: v *= 0.6
    return v

def words(sc, s):
    x, y, z = s["start"]; ex, ey, ez = s["edge"]; wx, wy, wz = s["wall_at"]
    spk = s["roll"] == "spiked"
    if s["standing_rate"] > 0:
        a = "Stand at (%.0f, %.0f, %.0f) facing %s." % (*s["standing_start"], way(s["dir_deg"]))
        a += " Hold the stick forward, hold A and keep both held%s." % (": the spikes come out on the way" if spk else "")
    elif spk:
        a = "The straight floor behind the start is only about %.0f units and the spikes need about %.0f, so charge the roll elsewhere on this level first. Then roll %s through (%.0f, %.0f, %.0f)." % (s["straight"], s["need"], way(s["dir_deg"]), x, y, z)
    else: a = "Roll at full speed (no spikes needed) %s through (%.0f, %.0f, %.0f)." % (way(s["dir_deg"]), x, y, z)
    if s["kind"] == "landing":
        a += " Go over the edge at (%.0f, %.0f, %.0f), fall about %.0f units and land right in front of the wall at (%.0f, %.0f)." % (ex, ey, ez, ey - s["to"][1] if s["behind"] != "out of bounds" else ey - (wy - 25.8), wx, wz)
    else: a += " No drop: roll into the steep slope in front of the wall at (%.0f, %.0f)." % (wx, wz)
    b = "The start offset along the line has to be right to within %.1f units: %.0f%% of offsets work on the best line, %.0f%% when the aim is also up to 4 degrees and 20 units off." % (s["window"], 100 * s["best_rate"], 100 * s["aim_rate"])
    bx, by_, bz = s["behind_pos"]
    ex_n = lambda e: "exit %d%s" % (e, " (%s)" % sc.exit_targets[e - 1] if 0 < e <= len(sc.exit_targets) and sc.exit_targets[e - 1] else " (entrance 0x%04X)" % (sc.exits[e - 1] & 0xFFFF) if 0 < e <= len(sc.exits) and isinstance(sc.exits[e - 1], int) else "")
    if s["behind"] == "out of bounds": c = "Behind the wall there is nothing: Goron Link falls out of bounds."
    else:
        c = {"floor": "Behind the wall: walkable floor at (%.0f, %.0f, %.0f)", "water": "Behind the wall: water at (%.0f, %.0f, %.0f)", "exit": "Behind the wall: a loading zone at (%.0f, %.0f, %.0f)",
             "void floor": "Behind the wall: a floor that sends you back (void) at (%.0f, %.0f, %.0f)"}.get(s["behind"], "Behind the wall: (%.0f, %.0f, %.0f)") % (bx, by_, bz)
        if s["exit"]: c += ", " + ex_n(s["exit"])
        if s.get("room_behind") is not None: c += ", probably in room %s%s" % (s["room_behind"], "" if s.get("room_start") == s["room_behind"] else " (the start is in room %s)" % s["room_start"])
        c += ". " + ("You can walk there anyway." if s["walk"] else "It can be reached without the clip by climbing or jumping." if s["reach_start"] else
                     "It cannot be reached from the start, but it can from another entrance of this scene." if s["reach_spawn"] else "No walk, climb or jump in this scene reaches it.")
        if s["new_exits"]: c += " Loading zones that open up: " + ", ".join(ex_n(e) for e in s["new_exits"]) + "."
        elif s["new_exits_from_start"]: c += " Loading zones reached without leaving the scene: " + ", ".join(ex_n(e) for e in s["new_exits_from_start"]) + "."
    if not s["start_from_spawn"]: c += " Note: the start itself was not reached on foot from any entrance in this check."
    if s.get("actors_near"): c += " Objects near the path (not simulated): " + ", ".join(s["actors_near"]) + "."
    return a, b, c

def near_actors(sc, s):
    out = []
    P = s["path"][:s["cross_index"] + 2]
    for r in sc.rooms:
        for a in (r.get("actors") or []) if isinstance(r, dict) else []:
            p = S.vec(a)
            if p and min((p[0] - q[0]) ** 2 + (p[2] - q[2]) ** 2 + (0 if abs(p[1] - q[1]) < 80 else 1e9) for q in P) < 60 ** 2:
                n = str(a.get("name") or a.get("id")) if isinstance(a, dict) else "actor"
                if n not in out: out.append(n)
    return out[:6]

def run_scene(path, tmp, maxspots):
    t0 = time.time(); sc = S.Scene(path)
    if not sc.polys: return sc, {"scene": sc.name, "file": path, "polys": 0, "spots": [], "seconds": 0, "stats": {}, "spots_total": 0}
    binf = os.path.join(tmp, "%s.%d.bin" % (os.path.basename(path), os.getpid())); sc.write(binf)
    try: d = engine(binf, "find", 0, 1, maxspots)
    finally: os.remove(binf)
    if d["nodes"] >= d["nodes_max"]: d["warning"] = "the game's collision grid overflowed for this mesh"
    near = rooms_of(sc) if d["spots"] else {}
    good = []
    for s in d["spots"]:
        if not s["through"] and s["best_rate"] <= 0: continue
        s["scene"], s["title"] = sc.name, sc.title
        s["room_start"], s["room_behind"] = near.get(s["launch_poly"]), near.get(s["behind_poly"])
        s["value"] = round(value(s), 1); s["score"] = round(value(s) * (0.4 + 0.6 * min(1, s["aim_rate"] / 0.2)) * (1 if s["standing_rate"] > 0 or s["roll"] == "plain" else 0.85), 1)
        s["actors_near"] = near_actors(sc, s)
        s["words"] = words(sc, s); good.append(s)
    raw = d.pop("raw_hits"); d["raw_hits"] = len(raw); d["spots"] = good
    d.update(scene=sc.name, title=sc.title, file=path, seconds=round(time.time() - t0, 1))
    return sc, d

def is_scene(p):
    try:
        with open(p) as f: head = f.read(4096)
        return '"polys"' in head or '"vertices"' in head or '"scene"' in head and os.path.basename(p) not in ("index.json", "dyna.json")
    except (OSError, UnicodeDecodeError): return False

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("scenes", nargs="+"); ap.add_argument("-o", "--out"); ap.add_argument("-j", type=int, default=2)
    ap.add_argument("--svg", type=int, default=40); ap.add_argument("--max-spots", type=int, default=120, help="spots measured per scene, most valuable first")
    a = ap.parse_args()
    if not os.path.exists(ENGINE): subprocess.run([os.path.join(HERE, "build.sh")], check=True)
    files = []
    for p in a.scenes: files += sorted(f for f in glob.glob(os.path.join(p, "*.json")) if is_scene(f)) if os.path.isdir(p) else [p]
    if not files: sys.exit("no scene JSON found in " + " ".join(a.scenes))
    out = a.out or os.path.join(os.path.dirname(os.path.abspath(a.scenes[0].rstrip("/"))), "clipfinder-out")
    os.makedirs(os.path.join(out, "svg"), exist_ok=True)
    files.sort(key=os.path.getsize, reverse=True); t0 = time.time(); res, scs, bad = [], {}, []
    def job(p):
        try: return p, run_scene(p, out, a.max_spots), None
        except Exception as e: return p, None, e
    with ThreadPoolExecutor(a.j) as ex:
        for p, r, e in ex.map(job, files):
            if e: bad.append((p, str(e))); print("FAILED %s: %s" % (p, e), flush=True); continue
            sc, d = r; res.append(d); scs[p] = sc
            print("%-28s %5d polygons  %4d spots  %6.1f s" % (d["scene"], d["polys"], d["spots_total"], d["seconds"]), flush=True)
    spots = sorted((s for d in res for s in d["spots"]), key=lambda s: -s["score"])
    byfile = {d["scene"]: d["file"] for d in res}
    for n, s in enumerate(spots):
        s["rank"] = n + 1
        if n < a.svg:
            s["svg"] = "svg/%03d-%s.svg" % (n + 1, "".join(c if c.isalnum() else "_" for c in s["scene"]))
            open(os.path.join(out, s["svg"]), "w").write(draw.picture(scs[byfile[s["scene"]]], s))
    write(out, res, spots, bad, time.time() - t0)
    print("%d spots in %d scenes, %.0f s. Read %s" % (len(spots), len(res), time.time() - t0, os.path.join(out, "RESULTS.md")))
    return 1 if bad else 0

def write(out, res, spots, bad, secs):
    json.dump({"seconds": secs, "failed": bad, "scenes": [{k: v for k, v in d.items() if k != "spots"} for d in res], "spots": spots}, open(os.path.join(out, "results.json"), "w"))
    with open(os.path.join(out, "RESULTS.md"), "w") as f:
        w = lambda *l: f.write("\n".join(l) + "\n")
        w("# Goron roll clip: places found", "", "%d spots in %d scenes, best first. Coordinates are the game's (x, height, z); south is +z, east is +x." % (len(spots), len(res)),
          "Everything here comes from the game's own player and collision code run natively. Nothing has been tried on a console or emulator.", "")
        if bad: w("Scenes that failed: " + "; ".join("%s (%s)" % (os.path.basename(p), e) for p, e in bad), "")
        cut = [d for d in res if d["spots_total"] > len(d["spots"])]
        for s in spots:
            w("## %d. %s: %s, %s" % (s["rank"], s["scene"] + (" (%s)" % s["title"] if s.get("title") else ""), {"landing": "%s roll off a ledge" % s["roll"], "level": "%s roll on level ground" % s["roll"]}[s["kind"]], s["behind"] + " behind the wall"), "",
              s["words"][0], "", s["words"][1], "", s["words"][2], "", "Score %.0f. Wall polygon %d. %s" % (s["score"], s["wall"], "Picture: [%s](%s)" % (s["svg"], s["svg"]) if s.get("svg") else ""), "")
        w("## Scenes", "", "| scene | polygons | spots found | spots measured | seconds |", "|---|---|---|---|---|")
        for d in sorted(res, key=lambda d: d["scene"]): w("| %s | %d | %d | %d | %.1f |" % (d["scene"], d["polys"], d["spots_total"], len(d["spots"]), d["seconds"]))
        if cut: w("", "Spots found but not measured (limit --max-spots, least valuable first to go): " + ", ".join("%s %d" % (d["scene"], d["spots_total"] - len(d["spots"])) for d in cut))

if __name__ == "__main__": sys.exit(main())
