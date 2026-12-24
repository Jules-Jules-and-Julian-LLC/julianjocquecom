#!/usr/bin/env python3
"""Rebuild tables.json from the decompilation's source text (no game file involved).

Usage: python3 maketables.py [/home/user/zeldaret/mm]

tables.json holds only what extract.py needs: checksums, where the file table starts, the order and names of the
files in the image, the ids and names of scenes, actors and objects, the entrance table, and where each moving
object's collision header sits. extract.py runs from tables.json alone, without the decompilation.
"""
import csv
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def table_rows(text, prefix):
    """(title from the comment line above, macro suffix, [arguments]) for every PREFIX...( ) line of the US version."""
    title, count, skip = None, 0, False
    for line in text.splitlines():
        if line.startswith("#if"):
            assert line == "#if MM_VERSION >= N64_US", line   # the only condition these tables use
        skip = (skip or line.startswith("#else")) and not line.startswith("#endif")
        m = None if skip else re.match(r"\s*/\*\s*(0x[0-9A-Fa-f]+)\s*\*/\s*" + prefix + r"(\w*)\((.*)\)", line)
        if m:
            assert int(m.group(1), 16) == count, line           # the id written in the comment is the position
            count += 1
            yield title, m.group(2), [a.strip() for a in m.group(3).split(",")]
            title = None
        else:
            m = re.match(r"\s*//\s*(.+?)\s*$", line)
            title = m.group(1) if m else None


def entrance_table(mm, scene_ids):
    """Per entrance scene (entrance >> 9): its name and, per spawn, the rows [scene id, spawn, flags] by layer."""
    src = (mm / "src/code/z_scene_table.c").read_text()
    names = re.findall(r"/\*\s*0x[0-9A-F]+\s*\*/\s*ENTR_SCENE_(\w+),", (mm / "include/z64scene.h").read_text())

    def number(word):  # a number or a scene name; one spawn number is written as SCENE_KAKUSIANA (7)
        sign, word = (-1, word[1:]) if word.startswith("-") else (1, word)
        return sign * (scene_ids[word] if word in scene_ids else int(word, 0))

    rows = {}
    for name, body in re.findall(r"EntranceTableEntry (\w+)\[\] = \{(.*?)\n\};", src, re.S):
        rows[name] = [[number(s), number(n), int(f, 0)]
                      for s, n, f in re.findall(r"\{\s*(-?\w+),\s*(\w+),\s*(\w+)\s*\}", body)]
    lists = {name: re.findall(r"\w+", body)
             for name, body in re.findall(r"EntranceTableEntry\* (\w+)\[\] = \{(.*?)\n\};", src, re.S)}
    body = re.search(r"sSceneEntranceTable\[\] = \{(.*?)\n\};", src, re.S).group(1)
    out = []
    for kind, args in re.findall(r"SCENE_ENTRANCE(_NONE)?\(([^)]*)\)", body):
        spawns = [] if kind else [rows[r] for r in lists[args.split(",")[0].strip()]]
        out.append({"name": names[len(out)], "spawns": spawns})
    return out


def dyna_symbols(mm, file_names, vram, actor_by_overlay):
    """Every <Collision> symbol of the asset lists: where it is and which actors' source names it."""
    users = {}
    for d in sorted((mm / "src/overlays/actors").iterdir()):
        words = set()
        for f in d.glob("*.[ch]"):
            words.update(re.findall(r"\b[A-Za-z_]\w+\b", f.read_text(errors="replace")))
        for w in words:
            users.setdefault(w, []).append(actor_by_overlay.get(d.name, d.name))
    out = []
    for xml in sorted((mm / "assets/xml").rglob("*.xml")):
        text = re.sub(r"<!--.*?-->", "", xml.read_text(encoding="utf-8-sig"), flags=re.S)
        for attrs, body in re.findall(r"<File\s+([^>]*)>(.*?)</File>", text, re.S):
            a = dict(re.findall(r'(\w+)="([^"]*)"', attrs))
            for c in re.findall(r"<Collision\s+([^>]*?)/?>", body):
                c = dict(re.findall(r'(\w+)="([^"]*)"', c))
                name = a["Name"]
                assert name in file_names, name
                base = int(a["BaseAddress"], 16) if "BaseAddress" in a else int(a["Segment"]) << 24
                if "BaseAddress" in a:
                    assert vram[name] == base, name
                out.append([c["Name"], name, int(c["Offset"], 16), base, sorted(users.get(c["Name"], []))])
    assert len({r[0] for r in out}) == len(out)
    return sorted(out)


def build(mm):
    mm = Path(mm)
    base = mm / "baseroms/n64-us"
    rows = list(csv.reader((base / "segments.csv").read_text().splitlines()))[1:]
    files = [r[0] for r in rows]
    vram = {r[0]: int(r[1], 16) for r in rows if r[1]}
    variables = dict((n, int(a, 16)) for n, a in re.findall(
        r"^(\w+) = 0x([0-9A-F]+);", (mm / "tools/disasm/n64-us/variables.txt").read_text(), re.M))
    sums = {v: {k: (mm / f"baseroms/{v}/{f}.md5").read_text().split()[0]
                for k, f in (("compressed", "checksum-compressed"), ("decompressed", "checksum"))}
            for v in ("n64-us", "n64-jp-1.1")}

    scenes, scene_ids = [], {}
    for title, kind, a in table_rows((mm / "include/tables/scene_table.h").read_text(), "DEFINE_SCENE"):
        enum, seg = (a[0], None) if kind == "_UNSET" else (a[1], a[0])
        scene_ids[enum] = len(scenes)
        scenes.append([enum, seg, title if seg else None])
    actors = []
    for _, kind, a in table_rows((mm / "include/tables/actor_table.h").read_text(), "DEFINE_ACTOR"):
        actors.append([a[0], None] if kind == "_UNSET" else [a[1], a[0]])
    objects = []
    for _, kind, a in table_rows((mm / "include/tables/object_table.h").read_text(), "DEFINE_OBJECT"):
        objects.append([a[0], None] if kind == "_UNSET" else [a[1], None if kind == "_EMPTY" else a[0]])
    assert all(o[1] in files for o in objects if o[1]) and all(s[1] in files for s in scenes if s[1])

    overlays = {"ovl_" + a[1]: a[0] for a in actors if a[1]}
    overlays["ovl_player_actor"] = "ACTOR_PLAYER"
    return {
        "about": "Generated by maketables.py from the decompilation's source text. No game data.",
        "decomp_commit": subprocess.run(["git", "-C", str(mm), "rev-parse", "HEAD"], capture_output=True,
                                        text=True).stdout.strip(),
        "md5": sums,
        "dmadata_start": int(re.search(r"dmadata_start:\s*(\w+)", (base / "config.yml").read_text()).group(1), 16),
        "code_vram": vram["code"],
        "gSceneTable": variables["gSceneTable"],
        "gObjectTable": variables["gObjectTable"],
        "files": files,
        "scenes": scenes,
        "actors": actors,
        "objects": objects,
        "entrances": entrance_table(mm, scene_ids),
        "dyna": dyna_symbols(mm, set(files), vram, overlays),
    }


def dump(t):
    """One line per top-level key, so that a change in the decompilation gives a readable diff."""
    return "{\n" + ",\n".join(json.dumps(k) + ": " + json.dumps(v, separators=(",", ":")) for k, v in t.items()) + "\n}\n"


if __name__ == "__main__":
    t = build(sys.argv[1] if len(sys.argv) > 1 else "/home/user/zeldaret/mm")
    (HERE / "tables.json").write_text(dump(t))
    print({k: len(v) for k, v in t.items() if isinstance(v, (list, dict))})
