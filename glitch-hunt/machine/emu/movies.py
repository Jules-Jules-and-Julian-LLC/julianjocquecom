#!/usr/bin/env python3
"""Input movies: Mupen64 .m64 files and the input log inside BizHawk .bk2 archives.

Both formats are converted to / from one in-memory form, `Movie`:
    samples    list of [c1, c2, c3, c4] 32-bit controller words in the layout used by emu.pad()
               (buttons in bits 0-15, stick X in 16-23, stick Y in 24-31; +Y is up)
    per_poll   True  -> sample k answers the k-th controller poll of the game (.m64)
               False -> sample k is held for the whole k-th video frame, lag frames included (.bk2)

    from movies import read_movie, replay
    m = read_movie("run.m64")
    replay(emu, m)                    # emu freshly booted (movie must start from power-on)

Nothing here needs the emulator; `python3 movies.py info file` prints a summary.
"""
import io
import json
import struct
import sys
import zipfile

# same bit layout as emu.Buttons (kept local so this module stands alone)
BTN = {"DR": 0x0001, "DL": 0x0002, "DD": 0x0004, "DU": 0x0008, "START": 0x0010, "Z": 0x0020,
       "B": 0x0040, "A": 0x0080, "CR": 0x0100, "CL": 0x0200, "CD": 0x0400, "CU": 0x0800,
       "R": 0x1000, "L": 0x2000}

M64_START_SNAPSHOT, M64_START_POWER_ON, M64_START_EEPROM = 1, 2, 4


class MovieError(ValueError):
    pass


class Movie:
    def __init__(self, samples=None, per_poll=False, controllers=(1, 0, 0, 0), meta=None):
        self.samples = samples if samples is not None else []
        self.per_poll = per_poll
        self.controllers = tuple(controllers)
        self.meta = meta or {}

    def __len__(self):
        return len(self.samples)

    def to_bytes(self):
        """Packed native uint32[n][4], ready for Emu.run(inputs=...)."""
        flat = [w & 0xFFFFFFFF for s in self.samples for w in s]
        return struct.pack("=%dI" % len(flat), *flat)

    def __repr__(self):
        return "<Movie %d samples %s controllers=%s %s>" % (
            len(self.samples), "per-poll" if self.per_poll else "per-frame", self.controllers,
            {k: v for k, v in self.meta.items() if k in ("format", "rom_name", "vi_count", "start_type", "author")})


def word(buttons=0, x=0, y=0):
    return (buttons & 0xFFFF) | ((x & 0xFF) << 16) | ((y & 0xFF) << 24)


def unword(w):
    x, y = (w >> 16) & 0xFF, (w >> 24) & 0xFF
    return w & 0xFFFF, x - 256 if x > 127 else x, y - 256 if y > 127 else y


# ------------------------------------------------------------------------------------------ .m64
def _cstr(b):
    return b.split(b"\0", 1)[0].decode("utf-8", "replace")


def read_m64(path_or_bytes):
    """Mupen64 rerecording movie (versions 1-3). The four bytes of a sample are already in the
    mupen BUTTONS layout, so they are taken over unchanged."""
    raw = path_or_bytes if isinstance(path_or_bytes, (bytes, bytearray)) else open(path_or_bytes, "rb").read()
    if raw[:4] != b"M64\x1a":
        raise MovieError("not an .m64 file (bad signature)")
    version, uid, vi_count, rerecords, fps, ncont = struct.unpack_from("<IIIIBB", raw, 4)
    n_samples, start_type = struct.unpack_from("<IH", raw, 0x18)
    cflags, = struct.unpack_from("<I", raw, 0x20)
    if version == 3:
        hsize = 0x400
        meta = {
            "rom_name": _cstr(raw[0xC4:0xE4]), "rom_crc32": struct.unpack_from("<I", raw, 0xE4)[0],
            "rom_country": struct.unpack_from("<H", raw, 0xE8)[0],
            "video_plugin": _cstr(raw[0x122:0x162]), "sound_plugin": _cstr(raw[0x162:0x1A2]),
            "input_plugin": _cstr(raw[0x1A2:0x1E2]), "rsp_plugin": _cstr(raw[0x1E2:0x222]),
            "author": _cstr(raw[0x222:0x300]), "description": _cstr(raw[0x300:0x400]),
        }
    elif version in (1, 2):
        hsize = 0x200
        meta = {}
    else:
        raise MovieError("unsupported .m64 version %d" % version)
    present = [(cflags >> i) & 1 for i in range(4)]
    if not any(present):
        present = [1 if i < max(ncont, 1) else 0 for i in range(4)]
    npres = sum(present)
    body = raw[hsize:]
    avail = len(body) // (4 * npres)
    n = min(n_samples, avail) if n_samples else avail
    words = struct.unpack_from("<%dI" % (n * npres), body, 0)
    samples = []
    k = 0
    for _ in range(n):
        row = [0, 0, 0, 0]
        for c in range(4):
            if present[c]:
                row[c] = words[k]
                k += 1
        samples.append(row)
    meta.update({"format": "m64", "version": version, "uid": uid, "vi_count": vi_count, "rerecords": rerecords,
                 "fps": fps, "start_type": start_type, "controller_flags": cflags,
                 "declared_samples": n_samples, "truncated": n < n_samples,
                 "mempak": [(cflags >> (4 + i)) & 1 for i in range(4)],
                 "rumblepak": [(cflags >> (8 + i)) & 1 for i in range(4)]})
    return Movie(samples, per_poll=True, controllers=present, meta=meta)


def write_m64(path, movie, rom_name="", rom_crc32=0, rom_country=0x45, vi_count=None, fps=60,
              start_type=M64_START_POWER_ON, author="", description="", rerecords=0, uid=0):
    """Write a version-3 .m64. movie.samples are taken as per-poll samples."""
    present = list(movie.controllers)
    hdr = bytearray(0x400)
    hdr[0:4] = b"M64\x1a"
    n = len(movie.samples)
    struct.pack_into("<IIIIBB", hdr, 4, 3, uid, n if vi_count is None else vi_count, rerecords, fps, sum(present))
    struct.pack_into("<IH", hdr, 0x18, n, start_type)
    struct.pack_into("<I", hdr, 0x20, sum(1 << i for i in range(4) if present[i]))

    def put(off, size, s):
        b = s.encode("utf-8")[:size - 1]
        hdr[off:off + len(b)] = b

    put(0xC4, 32, rom_name)
    struct.pack_into("<IH", hdr, 0xE4, rom_crc32 & 0xFFFFFFFF, rom_country)
    put(0x122, 64, "none (headless)")
    put(0x162, 64, "none (headless)")
    put(0x1A2, 64, "glitch-hunt scripted input")
    put(0x1E2, 64, "mupen64plus-rsp-hle")
    put(0x222, 222, author)
    put(0x300, 256, description)
    out = [bytes(hdr)]
    for row in movie.samples:
        for c in range(4):
            if present[c]:
                out.append(struct.pack("<I", row[c] & 0xFFFFFFFF))
    data = b"".join(out)
    if path is not None:
        open(path, "wb").write(data)
    return data


# ------------------------------------------------------------------------------------------ .bk2
# BizHawk N64 button names (as they appear in the LogKey line) -> our bit masks
_BK2_BUTTONS = {
    "DPad U": BTN["DU"], "DPad D": BTN["DD"], "DPad L": BTN["DL"], "DPad R": BTN["DR"],
    "Start": BTN["START"], "Z": BTN["Z"], "B": BTN["B"], "A": BTN["A"],
    "C Up": BTN["CU"], "C Down": BTN["CD"], "C Left": BTN["CL"], "C Right": BTN["CR"],
    "L": BTN["L"], "R": BTN["R"],
}
_BK2_DIGITAL_STICK = {"A Up": (0, 127), "A Down": (0, -128), "A Left": (-128, 0), "A Right": (127, 0)}
_BK2_ORDER = ["X Axis", "Y Axis", "A Up", "A Down", "A Left", "A Right", "DPad U", "DPad D", "DPad L", "DPad R",
              "Start", "Z", "B", "A", "C Up", "C Down", "C Right", "C Left", "L", "R"]
_BK2_CHAR = {"A Up": "U", "A Down": "D", "A Left": "L", "A Right": "R", "DPad U": "U", "DPad D": "D",
             "DPad L": "L", "DPad R": "R", "Start": "S", "Z": "Z", "B": "B", "A": "A", "C Up": "u",
             "C Down": "d", "C Right": "r", "C Left": "l", "L": "l", "R": "r"}


def _parse_logkey(line):
    """'LogKey:#Reset|Power|#P1 X Axis|P1 Y Axis|...|#P2 ...|' -> list of groups, each a list of names."""
    body = line.split(":", 1)[1].strip()
    groups = []
    for g in body.split("#"):
        if not g:
            continue
        groups.append([n for n in g.split("|") if n != ""])
    return groups


def parse_bk2_input_log(text):
    """Text of 'Input Log.txt' -> (samples, controllers_present, events).
    events: list of (frame, name) for console buttons such as Reset / Power."""
    groups = None
    samples, events = [], []
    present = [0, 0, 0, 0]
    for line in text.splitlines():
        line = line.rstrip("\r\n")
        if line.startswith("LogKey:"):
            groups = _parse_logkey(line)
            for g in groups:
                for name in g:
                    if len(name) > 2 and name[0] == "P" and name[1].isdigit() and name[2] == " ":
                        present[int(name[1]) - 1] = 1
            continue
        if not line.startswith("|"):
            continue
        if groups is None:
            raise MovieError("input line before LogKey (old BizHawk movie format is not supported)")
        parts = line.split("|")[1:-1]
        if len(parts) != len(groups):
            raise MovieError("input line has %d groups, LogKey has %d: %r" % (len(parts), len(groups), line))
        row = [0, 0, 0, 0]
        stick = [[0, 0] for _ in range(4)]
        for g, part in zip(groups, parts):
            pos = 0
            for name in g:
                player = None
                key = name
                if len(name) > 2 and name[0] == "P" and name[1].isdigit() and name[2] == " ":
                    player = int(name[1]) - 1
                    key = name[3:]
                if key.endswith("Axis"):
                    end = part.find(",", pos)
                    if end < 0:
                        raise MovieError("axis value without comma in %r" % line)
                    val = int(part[pos:end].strip() or "0")
                    pos = end + 1
                    if player is not None and player < 4:
                        stick[player][0 if key.startswith("X") else 1] = max(-128, min(127, val))
                    continue
                ch = part[pos] if pos < len(part) else "."
                pos += 1
                if ch == ".":
                    continue
                if player is None:
                    events.append((len(samples), key))
                elif player < 4:
                    if key in _BK2_BUTTONS:
                        row[player] |= _BK2_BUTTONS[key]
                    elif key in _BK2_DIGITAL_STICK:
                        dx, dy = _BK2_DIGITAL_STICK[key]
                        if dx:
                            stick[player][0] = dx
                        if dy:
                            stick[player][1] = dy
        for c in range(4):
            row[c] |= ((stick[c][0] & 0xFF) << 16) | ((stick[c][1] & 0xFF) << 24)
        samples.append(row)
    return samples, present, events


def read_bk2(path_or_file):
    """BizHawk 2.x movie archive. Reads 'Input Log.txt' and 'Header.txt'; reports whether the movie is
    anchored to a savestate (Core.bin / Core.txt present), which cannot be replayed from power-on."""
    z = zipfile.ZipFile(path_or_file)
    names = {n.lower(): n for n in z.namelist()}
    if "input log.txt" not in names:
        raise MovieError("no 'Input Log.txt' in archive (not a .bk2 movie?)")
    text = z.read(names["input log.txt"]).decode("utf-8", "replace")
    samples, present, events = parse_bk2_input_log(text)
    meta = {"format": "bk2", "events": events, "files": sorted(z.namelist())}
    if "header.txt" in names:
        hdr = {}
        for line in z.read(names["header.txt"]).decode("utf-8", "replace").splitlines():
            if " " in line:
                k, v = line.split(" ", 1)
                hdr[k] = v.strip()
        meta["header"] = hdr
        meta["rom_name"] = hdr.get("GameName", "")
        meta["author"] = hdr.get("Author", "")
        meta["platform"] = hdr.get("Platform", "")
        meta["rerecords"] = int(hdr.get("rerecordCount", "0") or 0)
    if "syncsettings.json" in names:
        try:
            meta["sync_settings"] = json.loads(z.read(names["syncsettings.json"]).decode("utf-8", "replace"))
        except ValueError:
            meta["sync_settings"] = None
    meta["starts_from_savestate"] = any(n.startswith("core.") or n.startswith("core") and n.endswith(".bin")
                                        for n in names)
    meta["starts_from_saveram"] = "movieSaveRam.bin".lower() in names
    return Movie(samples, per_poll=False, controllers=present, meta=meta)


def format_bk2_input_log(movie):
    present = [i for i in range(4) if movie.controllers[i]]
    key = "LogKey:#Reset|Power|" + "".join(
        "#" + "".join("P%d %s|" % (p + 1, n) for n in _BK2_ORDER) for p in present)
    inv = {v: k for k, v in _BK2_BUTTONS.items()}
    lines = ["[Input]", key]
    for row in movie.samples:
        s = "|..|"
        for p in present:
            b, x, y = unword(row[p])
            s += "%5d,%5d," % (x, y)
            for n in _BK2_ORDER[2:]:
                if n in _BK2_DIGITAL_STICK:
                    s += "."
                else:
                    s += _BK2_CHAR[n] if b & _BK2_BUTTONS[n] else "."
            s += "|"
        lines.append(s)
    lines.append("[/Input]")
    return "\r\n".join(lines) + "\r\n"


def write_bk2(path, movie, game_name="", author="", sha1=""):
    """Write a minimal BizHawk 2.x archive (header + input log). Enough for this module to read back
    and for BizHawk to open; BizHawk will still ask for matching sync settings."""
    hdr = ["MovieVersion BizHawk v2.0.0", "Author " + author, "emuVersion glitch-hunt", "Platform N64",
           "GameName " + game_name, "SHA1 " + sha1.upper(), "Core Mupen64Plus", "rerecordCount 0"]
    buf = io.BytesIO() if path is None else None
    with zipfile.ZipFile(path if path is not None else buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("Header.txt", "\r\n".join(hdr) + "\r\n")
        z.writestr("Input Log.txt", format_bk2_input_log(movie))
        z.writestr("Comments.txt", "")
        z.writestr("Subtitles.txt", "")
        z.writestr("SyncSettings.json", "{}")
    return buf.getvalue() if buf is not None else None


# ------------------------------------------------------------------------------------------ common
def read_movie(path):
    with open(path, "rb") as f:
        sig = f.read(4)
    if sig == b"M64\x1a":
        return read_m64(path)
    if sig[:2] == b"PK":
        return read_bk2(path)
    raise MovieError("unknown movie format: %s" % path)


def replay(emu, movie, max_frames=None, chunk=600, on_chunk=None):
    """Feed a movie to a (freshly booted) emu.Emu. Returns the number of video frames emulated.

    Per-frame movies (.bk2) run exactly len(movie) frames. Per-poll movies (.m64) run until every
    sample has been consumed by a controller poll (or max_frames, default: the movie's VI count + 10%
    + 600). on_chunk(emu, frames_done) is called every `chunk` frames, e.g. to hash RAM for a sync log."""
    data = movie.to_bytes()
    n = len(movie.samples)
    done = 0
    if not movie.per_poll:
        total = n if max_frames is None else min(n, max_frames)
        while done < total:
            k = min(chunk, total - done)
            got = emu.run(k, data[done * 16:(done + k) * 16])
            done += got
            if on_chunk:
                on_chunk(emu, done)
        return done
    if max_frames is None:
        max_frames = int(movie.meta.get("vi_count", n) * 1.1) + 600
    consumed = 0
    while consumed < n and done < max_frames:
        k = min(chunk, max_frames - done)
        got = emu.run(k, data[consumed * 16:], per_poll=True, stop_on_polls=True)
        done += got
        first = next((i for i in range(4) if movie.controllers[i]), 0)
        polled = emu.health()["polls_last_run"][first]
        if polled == 0 and got >= k:
            # a whole chunk without a poll: keep going, the game may be loading
            pass
        consumed += polled
        if on_chunk:
            on_chunk(emu, done)
    movie.meta["samples_consumed"] = min(consumed, n)
    return done


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "info":
        m = read_movie(sys.argv[2])
        print(m)
        for k, v in sorted(m.meta.items()):
            if k not in ("events", "sync_settings", "header"):
                print("  %-22s %r" % (k, v))
        held = sum(1 for s in m.samples if any(s))
        print("  non-neutral samples    %d of %d" % (held, len(m.samples)))
    else:
        print(__doc__)
