#!/usr/bin/env python3
"""The game's own code against extract.py on the same bytes. Usage: python3 tests/realcode.py [IMAGES] [MM_DIR]

Needs mips-linux-gnu-gcc and qemu-mips. Everything built or cut out goes to a temporary folder outside the repository.
"""
import random
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

import check
import extract
import synth

CC = ("mips-linux-gnu-gcc -mabi=32 -EB -march=mips32r2 -mfp32 -mno-abicalls -fno-pic -G0 -std=gnu99 -O1 -w -fno-builtin "
      "-funsigned-char -fno-inline -D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE "
      "-D_MIPS_SZLONG=32 -DMM_VERSION=N64_US").split()
REAL = ["src/code/z_scene.c", "src/code/z_bgcheck.c", "src/code/z_scene_table.c", "src/boot/yaz0.c"]


def build(mm, out):
    """Compiles the unmodified sources and the harness. Returns the program."""
    cc = [*CC, "-include", f"{mm}/include/versions.h", f"-I{out}/stand-in", f"-I{out}", f"-I{mm}/include",
          f"-I{mm}/include/libc", f"-I{mm}/src", f"-I{mm}"]
    source = (mm / "src/code/z_actor.c").read_text()
    (out / "actor_functions.inc").write_text("\n".join(
        re.search(r"^(?:void|Actor\*) " + f + r"\([^;{]*\) \{.*?^\}$", source, re.M | re.S).group(0)
        for f in ("Actor_SpawnTransitionActors", "Actor_SpawnSetupActors", "Actor_SpawnEntry")))
    objects = []
    for f in [*(mm / r for r in REAL), check.HERE / "realcode.c"]:
        o = out / (f.stem + ".o")
        while True:                 # headers that only exist after a ROM is extracted: empty stand-ins, no structs in them
            r = subprocess.run([*cc, "-c", str(f), "-o", str(o)], capture_output=True, text=True)
            missing = re.search(r"fatal error: ([^:]+): No such file", r.stderr)
            if not missing:
                break
            h = out / "stand-in" / missing.group(1)
            h.parent.mkdir(parents=True, exist_ok=True)
            h.write_text("")
        if r.returncode:
            sys.exit(r.stderr[:3000])
        objects.append(str(o))
    program = out / "realcode"
    r = subprocess.run(["mips-linux-gnu-gcc", "-mabi=32", "-EB", "-static", "-no-pie", "-Wl,--wrap=BgCheck_Allocate",
                        "-Wl,--unresolved-symbols=ignore-all", "-Wl,-z,muldefs", "-o", str(program), *objects, "-lm"],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr[:3000])
    return program


# What extract.py returned, written the way realcode.c prints it

def spawn_line(a):
    return ("actor {} at {} {} {} rot {} {} {} params {} cs {} days {}".format(
        a["id"], *a["pos"], *a["rot"], a["params"], a["cs"], a["half_days"]))


def door_lines(layer):
    for d in layer["transition_actors"]:
        yield "door {} {} {} {} {} {} {} {} params {}".format(
            d["id"], *(s[k] for s in d["sides"] for k in ("room", "bg_cam")), *d["pos"], d["params"])
    for room in range(-1, 128):
        yield f"in room {room}"
        for i, d in enumerate(layer["transition_actors"]):
            if any(s["room"] >= 0 and s["room"] == room for s in d["sides"]):
                yield spawn_line({**d, "params": (i << 10) + (d["params"] & 0x3FF), "half_days": 0x3FF})


def mesh_lines(m):
    yield "bounds {} {} {} {} {} {}".format(*m["bounds"][0], *m["bounds"][1])
    yield f"counts {len(m['vertices'])} {len(m['polys'])} {len(m['water_boxes'])}"
    for v in m["vertices"]:
        yield "v {} {} {}".format(*v)
    for p in m["polys"]:
        line = "p " + " ".join(map(str, p + sum((m["vertices"][i] for i in p[1:4]), [])))
        w0, w1 = m["surface_types"][p[0]]
        def bits(w, low, n): return w >> low & (1 << n) - 1
        yield line + (" type {} {} cam {} exit {} floor {} wall {} prop {} soft {} horse {} mat {} effect {} light {} echo {} "
                      "hook {} speed {} dir {} hurt {}").format(
            w0, w1, bits(w0, 0, 8), bits(w0, 8, 5), bits(w0, 13, 5), bits(w0, 21, 5), bits(w0, 26, 4), bits(w0, 30, 1),
            bits(w0, 31, 1), bits(w1, 0, 4), bits(w1, 4, 2), bits(w1, 6, 5), bits(w1, 11, 6), bits(w1, 17, 1),
            bits(w1, 18, 3), bits(w1, 21, 6), bits(w1, 27, 1))
    for w in m["water_boxes"]:
        yield "w {} {} {} {} {} props {} cam {} light {} room {} off {}".format(
            *w["min"], w["x_length"], w["z_length"], w["properties"], w["bg_cam"], w["light"], w["room"], w["disabled"])
    for c in m["bg_cams"]:
        yield " ".join(map(str, ["c", c["setting"], c["count"], *sum(c["data"], [])]))


def jobs(image, scenes, dyna, rom, rng):
    """(input record for the harness, the lines extract.py's result predicts)"""
    def record(kind, a, b, c, d, data):
        return struct.pack(">6I", kind, a, b, c, d, len(data)) + data + bytes(-len(data) % 4)

    for name, s in scenes.items():
        raw = bytes(rom.file(name).bytes(0, rom.file(name).size))
        meshes = [s, *s["other_collisions"]]
        for n, layer in enumerate(s["by_layer"]):
            mesh = meshes[layer["collision"]]
            lines = ["job 1"]
            for e in layer["entrances"]:
                lines.append(f"start {e['spawn']} {e['room']} " + spawn_line(layer["spawns"][e["spawn"]]))
            lines += ["room {} {}".format(*rom.entries[rom.index[r["file"]]][:2]) for r in s["rooms"][n]]
            lines += door_lines(layer)
            lines += [f"exit {e}" for e in layer["exits"]]
            lines += [" ".join(map(str, ["path", len(p["points"]), p["next"], p["value"], *sum(p["points"], [])]))
                      for p in layer["paths"]]
            lines += mesh_lines(mesh)
            yield record(1, n, len(layer["entrances"]), len(layer["exits"]),
                         len(layer["paths"]) << 16 | len(mesh["bg_cams"]), raw), lines
            for r in s["rooms"][n]:
                f, day = rom.file(r["file"]), 1 << rng.randrange(10)
                lines = ["job 2", f"actors {len(r['actors'])}", *map(spawn_line, r["actors"]), f"objects {len(r['objects'])}",
                         *(f"object {o['id']}" for o in r["objects"]), f"on half-day {day}",
                         *(spawn_line(a) for a in r["actors"] if (a["half_days"] or 0x3FF) & day)]
                yield record(2, n, day, 0, 0, bytes(f.bytes(0, f.size))), lines
    bases = {d[0]: d[3] for d in rom.t["dyna"]}
    for symbol, m in dyna.items():
        f = rom.file(m["file"])
        yield (record(3, bases[symbol] + m["offset"], bases[symbol], 0, len(m["bg_cams"]), bytes(f.bytes(0, f.size))),
               ["job 3", *mesh_lines(m)])
    for i in rng.sample(range(len(rom.entries)), 60) + [rom.index["code"]]:
        vs, ve, ps, pe = rom.entries[i]
        if pe not in (0, 0xFFFFFFFF):
            yield (record(4, 0, 0, 0, 0, rom.rom[ps:pe]),
                   ["job 4", f"yaz0 {ve - vs} {zlib.crc32(rom.file(i).bytes(0, ve - vs))}"])


def main(images=2, mm="/home/user/zeldaret/mm"):
    with tempfile.TemporaryDirectory(prefix="romdata-") as tmp:
        tmp = Path(tmp)
        program = build(Path(mm), tmp)
        total, kinds = 0, {}
        for seed in range(1, images + 1):
            image = synth.Image(check.TABLES, seed)
            z64 = image.pack(True)
            scenes, dyna, _, _ = check.read_all(z64, check.tables_for({"compressed": z64}))
            work = list(jobs(image, scenes, dyna, extract.Rom(z64, check.TABLES), random.Random(seed)))
            (tmp / "in").write_bytes(b"".join(w[0] for w in work))
            r = subprocess.run(["qemu-mips", str(program), str(tmp / "in")], capture_output=True, text=True)
            got, want = r.stdout.splitlines(), [line for w in work for line in w[1]]
            if got != want or r.returncode:
                at = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
                print(f"FAILED seed {seed} (exit code {r.returncode}), line {at} of {len(want)}:\n game: {got[at:at+1]}\n"
                      f" ours: {want[at:at+1]}\n before: {want[max(0, at - 3):at]}")
                return 1
            total += len(want)
            for w in work:
                kinds[w[1][0]] = kinds.get(w[1][0], 0) + 1
        names = {"job 1": "scene layers", "job 2": "room layers", "job 3": "dyna meshes", "job 4": "Yaz0 files"}
        print(f"the game's code and extract.py agree on {total:,} lines from {images} images: "
              + ", ".join(f"{n:,} {names[k]}" for k, n in kinds.items()))
        return 0


if __name__ == "__main__":
    sys.exit(main(int(sys.argv[1]) if len(sys.argv) > 1 else 2, *sys.argv[2:3]))
