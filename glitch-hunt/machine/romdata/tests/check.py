#!/usr/bin/env python3
"""Round trip: random stand-in images in, the same data out. Usage: python3 tests/check.py [IMAGES] [FIRST_SEED]"""
import copy
import hashlib
import json
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE)]
import extract
import synth

TABLES = json.loads((HERE.parent / "tables.json").read_text())


def difference(a, b, path=""):
    """The first place where two JSON values differ, as text, or None."""
    if type(a) is not type(b):
        return f"{path}: {a!r} != {b!r}"
    if isinstance(a, dict):
        if a.keys() != b.keys():
            return f"{path}: keys {sorted(a.keys() ^ b.keys())}"
        return next((d for k in a if (d := difference(a[k], b[k], f"{path}.{k}"))), None)
    if isinstance(a, list):
        if len(a) != len(b):
            return f"{path}: length {len(a)} != {len(b)}\n  {str(a)[:300]}\n  {str(b)[:300]}"
        return next((d for i, (x, y) in enumerate(zip(a, b)) if (d := difference(x, y, f"{path}[{i}]"))), None)
    return None if a == b else f"{path}: {a!r} != {b!r}"


def tables_for(image):
    """tables.json with the checksums of this stand-in image instead of the retail ones."""
    t = copy.deepcopy(TABLES)
    t["md5"]["n64-us"].update((k, hashlib.md5(v).hexdigest()) for k, v in image.items())
    return t


def read_all(data, tables):
    rom_bytes, details = extract.identify(data, tables)
    rom = extract.Rom(rom_bytes, tables)
    reader = extract.Reader(rom)
    scenes = {s["scene"]["file"]: s for _, s in reader.scenes([i for i, s in enumerate(tables["scenes"]) if s[1]])}
    return scenes, reader.dyna(), rom.warnings, details


def compare(scenes, dyna, image):
    for s in scenes.values():
        for layer in s["by_layer"]:
            layer.pop("exit_slots", None)
    return difference(scenes, image.expected, "scenes") or difference(dyna, image.dyna, "dyna")


def main(images=20, first=1):
    totals = {"images": 0, "files read": 0, "scenes": 0, "layers": 0, "rooms x layers": 0, "polygons": 0, "actors": 0,
              "dyna meshes": 0}
    began = time.time()
    for seed in range(first, first + images):
        image = synth.Image(TABLES, seed)
        forms = {"compressed": image.pack(True), "decompressed": image.pack(False)}
        tables = tables_for(forms)
        for kind, z64 in forms.items():
            for order in ("z64", "n64", "v64"):
                data = z64 if order == "z64" else synth.swap(z64, order)
                scenes, dyna, warnings, details = read_all(data, tables)
                wrong = compare(scenes, dyna, image) or (warnings and warnings[0])
                if wrong or details["byte_order"] != order or kind not in details["sentence"]:
                    print(f"FAILED seed {seed}, {kind}, {order}: {wrong or details}")
                    return 1
                totals["files read"] += 1
                totals["scenes"] += len(scenes)
                totals["dyna meshes"] += len(dyna)
                for s in scenes.values():
                    totals["layers"] += s["layers"]
                    totals["rooms x layers"] += sum(map(len, s["rooms"]))
                    totals["polygons"] += len(s["polys"])
                    totals["actors"] += sum(len(r["actors"]) for layer in s["rooms"] for r in layer)
        totals["images"] += 1
    print("all equal:", ", ".join(f"{v:,} {k}" for k, v in totals.items()), f"in {time.time() - began:.0f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main(*map(int, sys.argv[1:])))
