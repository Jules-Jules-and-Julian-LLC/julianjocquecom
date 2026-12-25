#!/usr/bin/env python3
"""Turn your own copy of Majora's Mask (N64, US retail) into plain JSON for the offline tools.

    python3 extract.py FILE [--out DIR] [--scene NAME]

Standard library only. Everything it knows about the game's layout comes from tables.json (made by maketables.py from
the decompilation). Output must be outside any git repository. See README.md for the format.
"""
import argparse
import hashlib
import json
import os
import struct
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
DEFAULT_OUT = "/tmp/claude-0/s/758334020455/scratchpad/romdata-out/"
RETAIL_SIZE = 0x2000000                         # a 256 Mbit cartridge; only used to word messages
ORDERS = {b"\x80\x37\x12\x40": "z64", b"\x40\x12\x37\x80": "n64", b"\x37\x80\x40\x12": "v64"}
NOT_STORED = 0xFFFFFFFF                         # file table entries that describe data the image does not hold
CAM_SETTINGS = 0x5B                             # CAM_SET_MAX


class Stop(Exception):
    """The file cannot be used. The text is the one plain sentence shown to the owner."""


class Bad(Exception):
    """Something inside the image does not add up. Reported as a warning; the rest is still read."""


def round_up(n, to):
    return (n + to - 1) // to * to


# ---------------------------------------------------------------------------------------------- the image as a whole

def to_z64(data):
    """(bytes in console order, name of the order they were stored in)."""
    order = ORDERS.get(bytes(data[:4]))
    if order == "z64" or order is None:
        return data, order
    padded = bytearray(data) + bytes(-len(data) % 4)
    out = bytearray(len(padded))
    for i, j in enumerate((1, 0, 3, 2) if order == "v64" else (3, 2, 1, 0)):
        out[i::4] = padded[j::4]
    return bytes(out), order


def file_table(rom, start):
    """The game's own list of files: (virtual start, virtual end, start in the image, end in the image or 0)."""
    out = []
    while start + 16 <= len(rom):
        entry = struct.unpack_from(">4I", rom, start)
        if not any(entry):
            return out
        out.append(entry)
        start += 16
    raise Bad("the file table has no end")


def full_size(rom, tables):
    """How long a complete image with this file table is (the build pads to 8 MiB, or 128 KiB when decompressed)."""
    try:
        entries = file_table(rom, tables["dmadata_start"])
    except Bad:
        return RETAIL_SIZE
    if len(entries) != len(tables["files"]):
        return RETAIL_SIZE
    if any(pe not in (0, NOT_STORED) for _, _, _, pe in entries):
        return round_up(max(pe or ps + ve - vs for vs, ve, ps, pe in entries if ps != NOT_STORED), 1 << 23)
    return round_up(entries[-1][1], 1 << 17)


def identify(data, tables):
    """Decide what the file is. Returns (console-order bytes, details) or raises Stop with one plain sentence."""
    head = bytes(data[:8])
    if head[:4] not in ORDERS:
        for magic, kind in ((b"PK\x03\x04", "zip"), (b"7z\xbc\xaf", "7z"), (b"Rar!", "rar"), (b"\x1f\x8b", "gzip")):
            if head.startswith(magic):
                raise Stop(f"This is a {kind} archive, not the game itself: unpack it and give me the file inside.")
        if head[:4] == b"\x12\x40\x80\x37":
            raise Stop("This is an N64 game file, but its bytes are in an order I cannot read (it is none of .z64, "
                       ".n64 or .v64): convert it to .z64 and try again.")
        raise Stop("This is not an N64 game file at all: it is empty." if not data else
                   f"This is not an N64 game file at all: it starts with {head[:4].hex(' ')} instead of 80 37 12 40.")
    rom, order = to_z64(data)
    md5 = hashlib.md5(rom).hexdigest()
    details = {"size": len(data), "byte_order": order, "md5_as_z64": md5, "verified": True, "extra_bytes": 0}
    known = {tables["md5"]["n64-us"][k]: k for k in ("compressed", "decompressed")}
    right = "This is the right version: Majora's Mask, N64, US retail ({}, .{} byte order)."
    if md5 in known:
        return rom, dict(details, sentence=right.format(known[md5], order))

    name = bytes(rom[0x20:0x34]).decode("ascii", "replace").strip()
    code, region = bytes(rom[0x3B:0x3E]), bytes(rom[0x3E:0x3F])
    if len(rom) < 0x40:
        raise Stop(f"This file is cut short: it holds only {len(data)} bytes of an N64 game.")
    if code != b"NZS":
        raise Stop(f"This is a different N64 game (\"{name}\"), not Majora's Mask.")
    if region != b"E":
        where = {b"J": "Japanese", b"P": "European"}.get(region, f"non-US (region code {region!r})")
        raise Stop(f"This is the {where} version of Majora's Mask, not the US one this tool needs.")
    full = full_size(rom, tables)
    for size in {full, RETAIL_SIZE}:
        if len(rom) > size and (cut := hashlib.md5(rom[:size]).hexdigest()) in known:
            extra = len(data) - size
            return rom[:size], dict(details, md5_as_z64=cut, extra_bytes=extra, sentence=right.format(known[cut], order)
                                    + f" The file is too long (an overdump): I ignored {extra:,} extra bytes at its end.")
    if len(data) < full:
        raise Stop(f"This file is cut short: it has {len(data):,} bytes, but a complete copy has {full:,}.")
    if len(data) > full:
        raise Stop(f"This file is too long ({len(data) - full:,} bytes more than a complete copy), and what comes before "
                   "the extra bytes is not the US retail game either: it was changed or badly copied.")
    raise Stop("This says it is the US version of Majora's Mask, but its checksum is not the retail one "
               f"(got {md5}): it was changed (a patch, a randomizer) or badly copied.")


def literal_runs(head):
    """One Yaz0 group: a positive number copies that many bytes, 0 is one back reference."""
    out = []
    for bit in range(7, -1, -1):
        if head >> bit & 1:
            if out and out[-1]:
                out[-1] += 1
            else:
                out.append(1)
        else:
            out.append(0)
    return tuple(out)


RUNS = [literal_runs(i) for i in range(256)]


class File:
    """One file of the image. Yaz0 data is unpacked only as far as somebody reads, which is what makes this fast."""

    def __init__(self, name, size, raw, packed):
        self.name, self.size, self.src, self.pos = name, size, raw, 16
        self.buf = bytearray() if packed else raw
        if packed and raw[:8] != b"Yaz0" + size.to_bytes(4, "big"):
            raise Bad(f"{name}: not Yaz0 data of {size} bytes")
        if not packed and len(raw) != size:
            raise Bad(f"{name}: cut off")

    def unpack(self, end):
        src, out, p, size = self.src, self.buf, self.pos, self.size
        try:
            while len(out) < end:
                for n in RUNS[src[p]] if size - len(out) > 2184 else self.last_runs(src[p], p, size - len(out)):
                    if n:
                        out += src[p + 1:p + 1 + n]
                        p += n
                    else:
                        b = src[p + 1]
                        back = ((b & 15) << 8 | src[p + 2]) + 1
                        n = b >> 4
                        if n:
                            n += 2
                            p += 2
                        else:
                            n = src[p + 3] + 18
                            p += 3
                        at = len(out) - back
                        if at < 0:
                            raise IndexError
                        out += out[at:at + n] if n <= back else (out[at:] * (n // back + 1))[:n]
                p += 1
        except IndexError:
            raise Bad(f"{self.name}: broken Yaz0 data") from None
        if len(out) > size:
            raise Bad(f"{self.name}: Yaz0 data overruns its size")
        self.pos = p

    def last_runs(self, head, p, left):
        """The runs of a group near the end of the file, without the unused bits after the last byte."""
        for n in RUNS[head]:
            if left <= 0:
                return
            if n:
                n = min(n, left)
                p, left = p + n, left - n
            else:
                long = self.src[p + 1] >> 4 == 0
                left -= self.src[p + 3] + 18 if long else (self.src[p + 1] >> 4) + 2
                p += 3 if long else 2
            yield n

    def bytes(self, at, n):
        if at < 0 or at + n > self.size:
            raise Bad(f"{self.name}: data at 0x{at:X} runs past the end of the file")
        if len(self.buf) < at + n:
            self.unpack(at + n)
        return self.buf[at:at + n]

    def read(self, fmt, at):
        return struct.unpack(fmt, self.bytes(at, struct.calcsize(fmt)))

    def rows(self, fmt, at, count):
        return list(map(list, struct.iter_unpack(fmt, self.bytes(at, struct.calcsize(fmt) * count))))


class Rom:
    def __init__(self, rom, tables):
        self.t, self.warnings, self.rom = tables, [], rom
        self.entries = file_table(rom, tables["dmadata_start"])
        if len(self.entries) != len(tables["files"]):
            raise Bad(f"the file table lists {len(self.entries)} files instead of {len(tables['files'])}")
        self.index = {n: i for i, n in enumerate(tables["files"])}
        self.at_vrom = {e[0]: i for i, e in enumerate(self.entries) if e[1] > e[0]}
        self.packed = any(pe not in (0, NOT_STORED) for _, _, _, pe in self.entries)

    def file(self, which):
        """A file by name or by position in the file table."""
        i = which if isinstance(which, int) else self.index[which]
        vs, ve, ps, pe = self.entries[i]
        if ps == NOT_STORED:
            raise Bad(f"{self.t['files'][i]}: not stored in the image")
        return File(self.t["files"][i], ve - vs, self.rom[ps:pe or ps + ve - vs], pe != 0)

    def check_range(self, what, start, end, name):
        """The address the game's own table gives must be the file the decompilation names there."""
        want = self.entries[self.index[name]][:2] if name else (0, 0)
        if (start, end) != want and not (name is None and start == end):
            self.warnings.append(f"{what}: the game's table says {start:X}-{end:X}, the file list says "
                                 f"{want[0]:X}-{want[1]:X}")


# ------------------------------------------------------------------------------------------------ collision

def exit_index(w0):
    return w0 >> 8 & 0x1F


def collision(f, base, at, blocks=()):
    """A CollisionHeader and all it points to. base is what pointers into this file are relative to."""
    def off(pointer):
        if not base <= pointer < base + f.size:
            raise Bad(f"{f.name}: pointer {pointer:08X} in the collision header at 0x{at:X} leaves the file")
        return pointer - base

    h = f.read(">6hH2xIH2xIIIH2xI", at)
    nv, vp, np, pp, sp, cp, nw, wp = h[6:]
    vertices = f.rows(">3h", off(vp), nv) if nv else []
    raw = struct.iter_unpack(">4H4h", f.bytes(off(pp), 16 * np)) if np else ()
    polys = [[t, a & 0x1FFF, b & 0x1FFF, c, x, y, z, d, a >> 13, b >> 13] for t, a, b, c, x, y, z, d in raw]
    # No count is stored for surface types: the polygons say how many there are.
    types = f.rows(">2I", off(sp), max(p[0] for p in polys) + 1) if polys and sp else []
    waters = [{"min": [x, y, z], "x_length": xl, "z_length": zl, "properties": p, "bg_cam": p & 0xFF,
               "light": p >> 8 & 0x1F, "room": p >> 13 & 0x3F, "disabled": p >> 19 & 1}
              for x, y, z, xl, zl, p in (f.rows(">5h2xI", off(wp), nw) if nw else ())]
    out = {"bounds": [list(h[0:3]), list(h[3:6])], "vertices": vertices, "polys": polys, "surface_types": types,
           "water_boxes": waters, "bg_cams": []}
    if cp:
        blocks = {off(p) for p in (vp, pp, sp, wp) if p} | {at, *blocks}
        out["bg_cams"] = [{"setting": setting, "count": count, "data": f.rows(">3h", start, count) if start is not None else []}
                          for setting, count, start in camera_list(f, base, off(cp), blocks)]
        # Eight zero bytes at the end are filler unless something asks for that camera.
        used = {t[0] & 0xFF for t in types} | {w["bg_cam"] for w in waters}
        while out["bg_cams"] and not any(out["bg_cams"][-1].values()) and len(out["bg_cams"]) - 1 not in used:
            out["bg_cams"].pop()
    return out


def lost_corners(mesh):
    """How many polygons name a vertex that does not exist."""
    return sum(max(p[1:4]) >= len(mesh["vertices"]) for p in mesh["polys"])


def list_end(blocks, at, f):
    """Where the next known block of data starts: lists without a stored length end there at the latest."""
    return min((b for b in blocks if b > at), default=f.size)


def has_points(f, start, count, blocks):
    """Whether `count` points can be at `start`: inside the file, with no other block of data starting among them."""
    return start & 1 == 0 and 0 <= start <= f.size - 6 * count and not any(start < b < start + 6 * count for b in blocks)


def camera_list(f, base, at, blocks):
    """(setting, count, offset of the points or None) of a BgCamInfo list. It has no stored length: it ends at the next
    known block, or at the first record that cannot be one. (blocks may grow while the caller goes through the list.)"""
    first = at
    while at + 8 <= list_end(blocks, first, f):
        setting, count, pointer = f.read(">HhI", at)
        if setting >= CAM_SETTINGS or count < 0 or pointer and not has_points(f, pointer - base, count, blocks):
            return
        yield setting, count, pointer - base if pointer else None
        at += 8


def path_list(f, base, at, blocks):
    """(count, next path, value, offset of the points) of a Path list, which has no stored length either."""
    first = at
    while at + 8 <= list_end(blocks, first, f):
        count, following, value, pointer = f.read(">BBhI", at)
        if not count or not has_points(f, pointer - base, count, blocks):
            return
        yield count, following, value, pointer - base
        at += 8


# ------------------------------------------------------------------------------------------------ scenes and rooms

DEG = struct.unpack(">f", struct.pack(">f", 0x8000 / 180.0))[0]


def binang(degrees):
    """DEG_TO_BINANG: single precision product, cut to a whole number, kept to 16 bits."""
    n = int(struct.unpack(">f", struct.pack(">f", degrees * DEG))[0]) & 0xFFFF
    return n - 0x10000 if n & 0x8000 else n


BINANG = [binang(d) for d in range(512)]


class Reader:
    def __init__(self, rom):
        self.rom, self.t = rom, rom.t
        self.actor_names = [a[0] for a in rom.t["actors"]]
        self.object_names = [o[0] for o in rom.t["objects"]]

    # -- headers

    @staticmethod
    def commands(f, at):
        """(code, data1, data2) of every command of a header, up to its end marker."""
        out = []
        while True:
            code, d1, d2 = f.read(">BB2xI", at)
            if code == 0x14:
                return out
            out.append((code, d1, d2))
            at += 8

    def alternates(self, f, seg, main):
        """Offsets of the alternate headers (layer 1, 2, ...), None where the list holds no header.

        The list has no stored length. It ends where the next block of the file starts, or at the first entry that
        does not lead to a header. Entries at the end that hold nothing are dropped: they mean "use the main header".
        """
        at = next((d2 & 0xFFFFFF for code, _, d2 in main if code == 0x18), None)
        if at is None:
            return []
        out, blocks = [], self.blocks(f, seg, [main])
        while at + 4 * len(out) + 4 <= list_end(blocks, at, f):
            pointer, = f.read(">I", at + 4 * len(out))
            if pointer:
                if pointer >> 24 != seg or pointer & 3 or pointer & 0xFFFFFF >= f.size:
                    break
                try:
                    header = self.commands(f, pointer & 0xFFFFFF)
                except Bad:
                    break
                if any(c[0] > 0x1E for c in header):
                    break
                blocks |= {pointer & 0xFFFFFF} | self.blocks(f, seg, [header])
            out.append(pointer & 0xFFFFFF if pointer else None)
        out = out[:(list_end(blocks, at, f) - at) // 4]
        while out and out[-1] is None:
            out.pop()
        return out

    POINTER = {0, 1, 2, 3, 4, 6, 0xA, 0xB, 0xC, 0xD, 0xE, 0xF, 0x13, 0x17, 0x18, 0x1A, 0x1B, 0x1C, 0x1E}

    def blocks(self, f, seg, headers):
        """Where blocks of data are known to start, from every pointer reachable from these headers."""
        out = {d2 & 0xFFFFFF for h in headers for code, _, d2 in h if code in self.POINTER and d2 >> 24 == seg}

        def follow(*pointers):
            out.update(p & 0xFFFFFF for p in pointers if p >> 24 == seg and p & 0xFFFFFF < f.size)

        data = sorted({(code, d1, d2 & 0xFFFFFF) for h in headers for code, d1, d2 in h if d2 >> 24 == seg})
        cameras = []
        for code, d1, at in data:
            try:
                if code == 3:                               # collision header
                    pointers = f.read(">16xI4xIII4xI", at)
                    follow(*pointers)
                    if pointers[3]:
                        cameras.append(pointers[3] & 0xFFFFFF)
                elif code in (2, 0x17):                     # cutscene cameras, cutscene scripts
                    for n in range(d1):
                        follow(*f.read(">4xI" if code == 2 else ">I4x", at + 8 * n))
                elif code == 0x1C:                          # map data
                    follow(*f.read(">I", at))
                elif code == 0x1A:                          # animated materials: a negative segment marks the last
                    more = True
                    while more:
                        s, params = f.read(">b3xI", at)
                        follow(params)
                        at, more = at + 8, s > 0
            except Bad:
                pass
        # Last the lists without a stored length, when most of what can follow them is known.
        for at in cameras:
            for _, _, start in camera_list(f, seg << 24, at, out):
                out.add(at if start is None else start)
        for code, _, at in data:
            if code == 0xD:
                for *_, start in path_list(f, seg << 24, at, out):
                    out.add(start)
        return out

    def layer(self, f, seg, layer, alternates, at=0):
        """code -> (data1, data2) after the game has run the header for one layer (Scene_ExecuteCommands)."""
        seen = {}
        for code, d1, d2 in self.commands(f, at):
            if code == 0x18 and 0 < layer <= len(alternates) and alternates[layer - 1] is not None and at == 0:
                seen.update(self.layer(f, seg, layer, alternates, alternates[layer - 1]))
                break                                       # the game turns the next command into an end marker
            seen[code] = (d1, d2)
        return seen

    # -- records

    def name(self, names, i):
        return names[i] if 0 <= i < len(names) else None

    def actor(self, w):
        """An ActorEntry the way Actor_SpawnEntry decodes it. w: eight unsigned 16-bit words."""
        rot = []
        for word, small in ((w[4], w[0] & 0x4000), (w[5], w[0] & 0x8000), (w[6], w[0] & 0x2000)):
            r = word >> 7
            rot.append(BINANG[r] if not small else r - 360 if r > 180 else r)
        return {"id": w[0] & 0x1FFF, "name": self.name(self.actor_names, w[0] & 0x1FFF),
                "pos": [v - 0x10000 if v & 0x8000 else v for v in w[1:4]], "rot": rot, "params": w[7],
                "cs": w[5] & 0x7F, "half_days": (w[4] & 7) << 7 | w[6] & 0x7F, "raw": w}

    def transition_actor(self, w):
        signed = [v - 0x100 if v & 0x80 else v for v in (w[0] >> 8, w[0] & 0xFF, w[1] >> 8, w[1] & 0xFF)]
        return {"id": w[2] & 0x1FFF, "name": self.name(self.actor_names, w[2] & 0x1FFF),
                "sides": [{"room": signed[0], "bg_cam": signed[1]}, {"room": signed[2], "bg_cam": signed[3]}],
                "pos": [v - 0x10000 if v & 0x8000 else v for v in w[3:6]], "rot": [0, BINANG[w[6] >> 7], 0],
                "params": w[7], "cs": w[6] & 0x7F, "raw": w}

    def exit_target(self, e):
        """The entrance table row an exit leads to, as text, or None if the table has no such row."""
        table = self.t["entrances"]
        spawns = table[e >> 9]["spawns"] if e >> 9 < len(table) else []
        rows = spawns[e >> 4 & 0x1F] if e >> 4 & 0x1F < len(spawns) else []
        if e & 0xF >= len(rows):
            return None
        scene, spawn, _ = rows[e & 0xF]
        return f"{self.t['scenes'][abs(scene)][0]} spawn {spawn}"

    # -- whole scenes

    def scene(self, sid):
        enum, seg_name, title = self.t["scenes"][sid]
        f = self.rom.file(seg_name)
        main = self.commands(f, 0)
        alt = self.alternates(f, 2, main)
        headers = [main] + [self.commands(f, a) for a in alt if a is not None]
        blocks = self.blocks(f, 2, headers)
        blocks.update(a for a in alt if a is not None)
        meshes, rooms, layers = {}, {}, []
        need = {}                                           # layer -> spawns the entrance table can ask for
        for e in self.t["entrances"]:
            for rows in e["spawns"]:
                for n, (to, spawn, _) in enumerate(rows):
                    if abs(to) == sid:
                        need[n] = max(need.get(n, 0), spawn + 1)

        def at(cmd):
            if cmd[1] >> 24 != 2 or cmd[1] & 0xFFFFFF >= f.size:
                raise Bad(f"{f.name}: header pointer {cmd[1]:08X} leaves the file")
            return cmd[1] & 0xFFFFFF

        # Exits and entrances have no stored length either: read to the next block, then drop zeros at the end (filler)
        # beyond what the polygons, the spawn list or the entrance table ask for in any layer that uses the list.
        cs = [self.layer(f, 2, n, alt) for n in range(len(alt) + 1)]
        least = {}
        for n, c in enumerate(cs):
            if 3 in c and at(c[3]) not in meshes:
                meshes[at(c[3])] = collision(f, 2 << 24, at(c[3]), blocks)
            if 0x13 in c:
                types = meshes[at(c[3])]["surface_types"] if 3 in c else []
                least[at(c[0x13])] = max([least.get(at(c[0x13]), 0)] + [exit_index(t[0]) for t in types])
            if 6 in c:
                least[at(c[6])] = max(least.get(at(c[6]), 0), need.get(n, 0), c[0][0] if 0 in c else 0)
        for n, c in enumerate(cs):
            out = {"collision": list(meshes).index(at(c[3])) if 3 in c else None}
            exits = []
            if 0x13 in c:
                start = at(c[0x13])
                exits = [e for e, in f.rows(">H", start, (list_end(blocks, start, f) - start) // 2)]
                out["exit_slots"] = len(exits)
                while len(exits) > least[start] and not exits[-1]:
                    exits.pop()
            out["exits"] = exits
            out["exit_targets"] = [self.exit_target(e) for e in exits]
            out["spawns"] = [self.actor(w) for w in f.rows(">8H", at(c[0]), c[0][0])] if 0 in c else []
            entrances = []
            if 6 in c:
                start = at(c[6])
                entrances = f.rows(">2B", start, (list_end(blocks, start, f) - start) // 2)
                while len(entrances) > least[start] and entrances[-1] == [0, 0]:
                    entrances.pop()
            out["entrances"] = [{"spawn": s, "room": r} for s, r in entrances]
            out["transition_actors"] = ([self.transition_actor(w) for w in f.rows(">8H", at(c[0xE]), c[0xE][0])]
                                        if 0xE in c and c[0xE][0] else [])
            out["paths"] = [{"next": following, "value": value, "points": f.rows(">3h", start, count)} for count, following,
                            value, start in path_list(f, 2 << 24, at(c[0xD]), blocks)] if 0xD in c else []
            layers.append(out)
            rooms[n] = [self.room(enum, i, vs, ve, n) for i, (vs, ve) in
                        enumerate(f.rows(">2I", at(c[4]), c[4][0]))] if 4 in c else []
        empty = {"bounds": None, "vertices": [], "polys": [], "surface_types": [], "water_boxes": [], "bg_cams": []}
        meshes = list(meshes.values()) or [empty]
        first = layers[0]
        return {"scene": {"id": sid, "name": enum, "file": seg_name, "title": title}, "layers": len(layers),
                **(meshes[first["collision"] or 0]), "exits": first["exits"], "exit_targets": first["exit_targets"],
                "spawns": first["spawns"], "entrances": first["entrances"],
                "transition_actors": first["transition_actors"], "paths": first["paths"],
                "rooms": [rooms[n] for n in range(len(layers))], "by_layer": layers, "other_collisions": meshes[1:]}

    def room(self, scene, i, vs, ve, layer):
        which = self.rom.at_vrom.get(vs)
        if which is None or self.rom.entries[which][1] != ve:
            raise Bad(f"{scene}: room {i} is at {vs:X}-{ve:X}, which is no file of the image")
        if which not in self.room_files:
            f = self.rom.file(which)
            self.room_files[which] = f, self.alternates(f, 3, self.commands(f, 0))
        f, alt = self.room_files[which]
        c = self.layer(f, 3, layer, alt)
        out = {"room": i, "file": f.name, "actors": [], "objects": []}
        for code in (1, 0xB):
            if code in c and c[code][0]:
                if c[code][1] >> 24 != 3:
                    raise Bad(f"{f.name}: header pointer {c[code][1]:08X} leaves the file")
                at, count = c[code][1] & 0xFFFFFF, c[code][0]
                if code == 1:
                    out["actors"] = [self.actor(w) for w in f.rows(">8H", at, count)]
                else:
                    out["objects"] = [{"id": o, "name": self.name(self.object_names, o)}
                                      for o, in f.rows(">h", at, count)]
        return out

    def scenes(self, wanted):
        """Yields (scene id, data) and checks the game's own scene and object tables on the way."""
        code = self.rom.file("code")
        base = self.t["code_vram"]
        for i, (enum, seg_name, _) in enumerate(self.t["scenes"]):
            start, end = code.read(">2I", self.t["gSceneTable"] - base + 16 * i)
            self.rom.check_range(enum, start, end, seg_name)
        for i, (enum, seg_name) in enumerate(self.t["objects"]):
            start, end = code.read(">2I", self.t["gObjectTable"] - base + 8 * i)
            self.rom.check_range(enum, start, end, seg_name)
        for i in wanted:
            self.room_files = {}
            try:
                s = self.scene(i)
            except Bad as e:
                self.rom.warnings.append(f"{self.t['scenes'][i][0]} skipped: {e}")
                continue
            for mesh in [s, *s["other_collisions"]]:
                if lost_corners(mesh):
                    self.rom.warnings.append(f"{s['scene']['name']}: {lost_corners(mesh)} polygons name a missing vertex")
            yield i, s

    def dyna(self):
        """symbol -> collision mesh of every moving object the decompilation names."""
        out, files = {}, {}
        for symbol, file_name, at, base, users in self.t["dyna"]:
            try:
                f = files.get(file_name) or files.setdefault(file_name, self.rom.file(file_name))
                out[symbol] = {"file": file_name, "offset": at, "used_by": users, **collision(f, base, at)}
                if lost_corners(out[symbol]):
                    self.rom.warnings.append(f"{symbol}: {lost_corners(out[symbol])} polygons name a missing vertex")
            except Bad as e:
                self.rom.warnings.append(f"{symbol} skipped: {e}")
        return out


# ------------------------------------------------------------------------------------------------ command line

def find_scene(tables, text):
    """Scene ids that match an id, an internal name (SCENE_TOWN, Z2_TOWN, town) or part of an English title."""
    want = text.lower().removeprefix("scene_")
    try:
        ids = [int(text, 0)]
        return [i for i in ids if 0 <= i < len(tables["scenes"]) and tables["scenes"][i][1]]
    except ValueError:
        pass
    named = [(i, s) for i, s in enumerate(tables["scenes"]) if s[1]]
    exact = [i for i, s in named if want in (s[0].lower().removeprefix("scene_"), s[1].lower(), (s[2] or "").lower())]
    return exact or [i for i, s in named if want in (s[2] or "").lower()]


def git_repository(path):
    """The git repository a path lies in, or None. Works for paths that do not exist yet."""
    path = Path(os.path.realpath(path))
    for d in (path, *path.parents):
        if (d / ".git").exists() or ((d / "HEAD").is_file() and (d / "objects").is_dir() and (d / "refs").is_dir()):
            return d
    return None


def write_json(path, data):
    path.write_text(json.dumps(data, separators=(",", ":")))


def main(argv=None):
    ap = argparse.ArgumentParser(description="Turn your own Majora's Mask (N64, US) file into JSON.")
    ap.add_argument("file", help="your game file (.z64, .n64 or .v64, compressed or decompressed)")
    ap.add_argument("--out", default=DEFAULT_OUT, help="where to write, outside any git repository (default %(default)s)")
    ap.add_argument("--scene", help="only this scene: id, internal name (Z2_TOWN) or title (\"East Clock Town\")")
    ap.add_argument("--unverified", action="store_true", help="go on although the checksum is wrong (test images, hacks)")
    ap.add_argument("--tables", default=str(HERE / "tables.json"), help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    began = time.time()
    tables = json.loads(Path(a.tables).read_text())

    repo = git_repository(a.out)
    if repo:
        print(f"I will not write there: {a.out} is inside the git repository {repo}. Choose a folder outside it with --out.")
        return 2
    wanted = [i for i, s in enumerate(tables["scenes"]) if s[1]]
    if a.scene:
        wanted = find_scene(tables, a.scene)
        if len(wanted) != 1:
            names = ", ".join(f"{tables['scenes'][i][1]} ({tables['scenes'][i][2]})" for i in wanted)
            print(f"\"{a.scene}\" matches several scenes: {names}." if wanted else
                  f"No scene is called \"{a.scene}\". The names are in tables.json, for example Z2_TOWN or \"East Clock Town\".")
            return 2
    try:
        data = Path(a.file).read_bytes()
    except OSError as e:
        print(f"I cannot read {a.file}: {e.strerror}.")
        return 1
    try:
        rom_bytes, details = identify(data, tables)
        print(details["sentence"])
    except Stop as e:
        print(e)
        rom_bytes, order = to_z64(data)
        if not a.unverified or order is None:
            return 1
        print("Going on because of --unverified; the output is marked as not verified.")
        details = {"size": len(data), "byte_order": order, "md5_as_z64": hashlib.md5(rom_bytes).hexdigest(),
                   "verified": False, "extra_bytes": 0, "sentence": str(e)}
    if git_repository(a.file):
        print("Note: your game file itself lies inside a git repository. Move it out so that it can never be committed.")

    out = Path(a.out)
    (out / "scenes").mkdir(parents=True, exist_ok=True)
    try:
        rom = Rom(rom_bytes, tables)
        reader = Reader(rom)
        rows = []
        for i, s in reader.scenes(wanted):
            name = f"scenes/{i:03d}_{s['scene']['file']}.json"
            write_json(out / name, s)
            rows.append({**s["scene"], "json": name, "layers": s["layers"], "rooms": len(s["rooms"][0]),
                         "vertices": len(s["vertices"]), "polys": len(s["polys"]), "exits": len(s["exits"]),
                         "actors_per_layer": [sum(len(r["actors"]) for r in layer) for layer in s["rooms"]]})
        meshes = reader.dyna()
    except Bad as e:
        print(f"The image is damaged: {e}.")
        return 1
    write_json(out / "dyna.json", meshes)
    details["compressed"] = rom.packed
    (out / "index.json").write_text(json.dumps({
        "source": details, "decomp_commit": tables["decomp_commit"], "warnings": rom.warnings, "scenes": rows,
        "dyna": {"json": "dyna.json", "meshes": len(meshes)}}, indent=1))
    print(f"Wrote {len(rows)} scenes and {len(meshes)} moving-object meshes to {out} in {time.time() - began:.1f} s.")
    if rom.warnings:
        print(f"{len(rom.warnings)} warnings, listed in index.json. The first: {rom.warnings[0]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
