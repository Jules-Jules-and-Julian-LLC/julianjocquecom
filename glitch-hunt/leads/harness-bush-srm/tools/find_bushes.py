#!/usr/bin/env python3
"""Every pack of bushes (actor Obj_Grass_Unit) that has a bush close enough to a loading plane for leads/bush-srm.md.

    python3 leads/harness-bush-srm/tools/find_bushes.py YOUR_FILE.z64 [--all] [--unverified]
    python3 leads/harness-bush-srm/tools/find_bushes.py --selftest

Uses machine/romdata/extract.py and writes nothing. Works out each bush's place from the pack's pattern (z_obj_grass_unit.c:27-38, 149-153).
Floors, walls and height are not looked at. Tested on a made-up scene only; no game file has been read with it yet."""
import json
import math
import sys
from pathlib import Path

ROMDATA = Path(__file__).resolve().parents[3] / "machine" / "romdata"
sys.path.insert(0, str(ROMDATA))
import extract
import halls

CIRCLE = [(0, 0)] + [(80, i * 0x2000) for i in range(8)]
MIXED = [(40, 0x0666), (40, 0x2CCC), (40, 0x5999), (40, 0x8667), (20, 0xC000), (80, 0x1333), (80, 0x4000), (80, 0x6CCC),
         (80, 0x9334), (80, 0xACCD), (80, 0xC667), (60, 0xE000)]
# how far past the plane a bush must be, from the native run; how far to the side Link still counts as being in the plane
REACH = {"clear": (1, 120, 200), "black": (151, 199, 150)}


def bushes(pack):
    for far, angle in (MIXED if pack["params"] & 1 else CIRCLE):
        a = (pack["rot"][1] + angle) * math.pi / 0x8000
        yield pack["pos"][0] + math.cos(a) * far, pack["pos"][2] + math.sin(a) * far


def look(s, unit, holl):
    out = []
    for layer, header in enumerate(s["by_layer"]):
        for n, t in enumerate(header["transition_actors"]):
            kind = {0: "black", 2: "clear", 1: "hole", 3: "hole"}.get(t["params"] >> 7 & 7)
            if t["id"] != holl or kind is None:
                continue
            turn = t["rot"][1] * math.pi / 0x8000
            for r in s["rooms"][layer]:
                for side in (0, 1):
                    if t["sides"][side]["room"] != r["room"] or t["sides"][1 - side]["room"] == r["room"]:
                        continue
                    for a in r["actors"]:
                        if a["id"] != unit:
                            continue
                        for x, z in bushes(a):
                            dx, dz = x - t["pos"][0], z - t["pos"][2]
                            across, along = dx * math.cos(turn) - dz * math.sin(turn), dx * math.sin(turn) + dz * math.cos(turn)
                            past = along if side == 0 else -along       # sides[0] is the side with local z < 0
                            if kind == "hole":
                                ok = math.hypot(dx, dz) < 170
                            else:
                                low, high, half = REACH[kind]
                                ok = low <= past <= high and abs(across) < half + 40
                            if ok or (abs(past) < 300 and abs(across) < 300):
                                out.append({"works": ok and kind != "hole", "layer": layer, "plane": n, "kind": kind, "room": r["room"], "bush": (round(x), round(z)),
                                            "past": round(past), "across": round(across), "height": a["pos"][1] - t["pos"][1]})
    return out


def show(s, rows, everything):
    for h in rows:
        if h["works"] or h["kind"] == "hole" or everything:
            print(f"{s['scene']['title']}: layer {h['layer']}, room {h['room']}, bush at x {h['bush'][0]} z {h['bush'][1]}: {h['past']} past plane {h['plane']} ({h['kind']}), "
                  f"{h['across']} to the side, {h['height']:+d} high" + ("   <- close enough" if h["works"] else "   (check by hand)" if h["kind"] == "hole" else ""))


def main():
    args = sys.argv[1:]
    tables = json.loads((ROMDATA / "tables.json").read_text())
    names = [n if isinstance(n, str) else (n[0] if n else "") for n in (tables["actors"] if isinstance(tables["actors"], list) else list(tables["actors"]))]
    found = {(n or "").lower().removeprefix("actor_"): i for i, n in enumerate(names)}
    unit, holl = found["obj_grass_unit"], found["en_holl"]
    if "--selftest" in args:      # the scene of the native run: pack centre 60 in front of the plane, in room 0 (local z > 0)
        def scene(centre, kind):
            return {"by_layer": [{"transition_actors": [{"id": holl, "params": kind << 7 | 7, "pos": [0, 0, 0], "rot": [0, 0, 0], "sides": [{"room": 1}, {"room": 0}]}]}],
                    "rooms": [[{"room": 0, "actors": [{"id": unit, "params": 0, "pos": [0, 0, centre], "rot": [0, 0, 0]}]}, {"room": 1, "actors": []}]]}
        assert [(h["bush"], h["past"]) for h in look(scene(60, 2), unit, holl) if h["works"]] == [((0, -20), 20)]
        assert not [h for h in look(scene(85, 2), unit, holl) if h["works"]] and not [h for h in look(scene(60, 0), unit, holl) if h["works"]]
        assert unit == 0x10D and holl == 0x18
        return print("selftest: 3 made-up scenes judged as expected")
    files = [a for a in args if not a.startswith("-")]
    if not files:
        return print(__doc__)
    data = Path(files[0]).read_bytes()
    try:
        rom, details = extract.identify(data, tables)
        print(details["sentence"])
    except extract.Stop as e:
        print(e)
        rom, order = extract.to_z64(data)
        if "--unverified" not in args or order is None:
            return 1
    n = 0
    for _, s in extract.Reader(extract.Rom(rom, tables)).scenes([i for i, s in enumerate(tables["scenes"]) if s[1]]):
        if len(s["rooms"][0]) > 1:
            rows = look(s, unit, holl)
            n += sum(h["works"] for h in rows)
            show(s, rows, "--all" in args)
    print(f"bushes close enough: {n}")


if __name__ == "__main__":
    sys.exit(main())
