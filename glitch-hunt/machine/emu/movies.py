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

Console resets inside a movie are kept as movie.events, [(sample index, "HardReset" | "SoftReset"), ...].
A movie read from a file and written again is byte-identical for .m64 (fields this module does not
interpret are carried along) and line-identical for the input log and header of a .bk2.

The formats follow the programs that define them, read on 2026-12-24:
  .m64  mupen64/mupen64-rr-lua @ 6ff5ed43: struct CoreVCRMovieHeader (src/Core/include/Core/Types.hpp) and
        vcr_read_movie_header / vcr_handle_playback (src/Core/R4300/VCR.cpp)
  .bk2  TASEmulators/BizHawk @ b4775057: Bk2LogEntryGenerator, Bk2Controller.SetFromMnemonic,
        Bk2MnemonicLookup, HeaderKeys, BinaryStateLump; the N64 stick rule from N64Input.cs of releases
        1.11.6 ... 2.9.1

Nothing here needs the emulator; `python3 movies.py info file` prints a summary, `test_movies.py` tests it.
"""
import io
import json
import re
import struct
import sys
import zipfile

# same bit layout as emu.Buttons (kept local so this module stands alone)
BTN = {"DR": 0x0001, "DL": 0x0002, "DD": 0x0004, "DU": 0x0008, "START": 0x0010, "Z": 0x0020,
       "B": 0x0040, "A": 0x0080, "CR": 0x0100, "CL": 0x0200, "CD": 0x0400, "CU": 0x0800,
       "R": 0x1000, "L": 0x2000}

M64_START_SNAPSHOT, M64_START_POWER_ON, M64_START_EEPROM = 1, 2, 4
M64_START_NAMES = {1: "savestate", 2: "power-on", 4: "power-on, keeping the existing save file"}
M64_HEADER = 0x400
M64_RESET_WORD = 0xC000       # both reserved button bits and nothing else: "reset the console here"


class MovieError(ValueError):
    pass


class Movie:
    def __init__(self, samples=None, per_poll=False, controllers=(1, 0, 0, 0), meta=None, events=None,
                 raw_header=None):
        self.samples = samples if samples is not None else []
        self.per_poll = per_poll
        self.controllers = tuple(controllers)
        self.meta = meta or {}
        self.events = events or []         # [(sample index, "HardReset" | "SoftReset"), ...]
        self.raw_header = raw_header       # .m64 only: the 1024 header bytes as read, template for write_m64

    @property
    def why_not_from_power_on(self):
        """None when the movie can be replayed on a freshly started console, else the reason it cannot."""
        return self.meta.get("not_from_power_on")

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
def _m64_present(cflags, count):
    present = [(cflags >> i) & 1 for i in range(4)]
    return present if any(present) else [1 if i < max(count, 1) else 0 for i in range(4)]


def _cstr(b):
    return b.split(b"\0", 1)[0].decode("utf-8", "replace")


# header fields of a version-3 file: name -> (offset, struct format). Strings are listed separately.
_M64_FIELDS = {
    "version": (0x04, "<I"), "uid": (0x08, "<I"), "vi_count": (0x0C, "<I"), "rerecords_low": (0x10, "<I"),
    "fps": (0x14, "<B"), "controller_count": (0x15, "<B"), "extended_version": (0x16, "<B"),
    "extended_flags": (0x17, "<B"), "declared_samples": (0x18, "<I"), "start_type": (0x1C, "<H"),
    "controller_flags": (0x20, "<I"), "rerecords_high": (0x2C, "<I"), "rom_crc32": (0xE4, "<I"),
    "rom_country": (0xE8, "<H"),
}
_M64_STRINGS = {"rom_name": (0xC4, 32), "video_plugin": (0x122, 64), "sound_plugin": (0x162, 64),
                "input_plugin": (0x1A2, 64), "rsp_plugin": (0x1E2, 64), "author": (0x222, 222),
                "description": (0x300, 256)}


def read_m64(path_or_bytes):
    """Mupen64 rerecording movie, version 3 (every published .m64), or the older 1/2 with a 512-byte header.
    The four bytes of a sample are already in the mupen BUTTONS layout, so they are taken over unchanged.

    meta: vi_count is the length in video frames, declared_samples the number of input samples the header
    claims, start_type 1 savestate / 2 power-on / 4 power-on with the save file kept, controller_flags the
    raw bit field (bits 0-3 plugged in, 4-7 memory pak, 8-11 rumble pak)."""
    raw = path_or_bytes if isinstance(path_or_bytes, (bytes, bytearray)) else open(path_or_bytes, "rb").read()
    if raw[:4] != b"M64\x1a":
        raise MovieError("not an .m64 file (bad signature)")
    if len(raw) < 0x24:
        raise MovieError(".m64 file is cut off inside the header (%d bytes)" % len(raw))
    version, = struct.unpack_from("<I", raw, 4)
    if version not in (1, 2, 3):
        raise MovieError("unsupported .m64 version %d" % version)
    hsize = M64_HEADER if version == 3 else 0x200
    if len(raw) < hsize:
        raise MovieError(".m64 version %d file is cut off inside the header (%d bytes)" % (version, len(raw)))
    meta = {"format": "m64"}
    for name, (off, fmt) in _M64_FIELDS.items():
        if off < 0x24 or version == 3:
            meta[name] = struct.unpack_from(fmt, raw, off)[0]
    if version == 3:
        for name, (off, size) in _M64_STRINGS.items():
            meta[name] = _cstr(raw[off:off + size])
        if meta["extended_version"] >= 4:                # how the recording emulator's timing was set
            meta["cpu_count_factor"], meta["rcp_lag_factor"] = struct.unpack_from("<dd", raw, 0x30)
    if not meta["extended_version"]:                     # these bytes mean nothing in older files
        meta["rerecords_high"] = 0
    meta["rerecords"] = meta["rerecords_low"] | meta["rerecords_high"] << 32
    cflags = meta["controller_flags"]
    present = _m64_present(cflags, meta["controller_count"])
    npres = sum(present)
    n_declared = meta["declared_samples"]
    avail_words = (len(raw) - hsize) // 4
    # The header counts single 4-byte samples, all controllers together. Files that count rows (one sample
    # per plugged-in controller) exist too; the file length tells which one it is.
    per_row = npres > 1 and n_declared * npres == avail_words
    want_words = n_declared * npres if per_row else n_declared
    n_words = min(want_words, avail_words)
    n = n_words // npres
    words = struct.unpack_from("<%dI" % (n * npres), raw, hsize)
    samples, events = [], []
    k = 0
    for r in range(n):
        row = [0, 0, 0, 0]
        for c in range(4):
            if present[c]:
                row[c] = words[k]
                k += 1
                if row[c] == M64_RESET_WORD:
                    events.append((r, "HardReset"))
        samples.append(row)
    meta.update({"start_type_name": M64_START_NAMES.get(meta["start_type"], "unknown (%d)" % meta["start_type"]),
                 "truncated": want_words > avail_words, "extra_bytes_after_samples": len(raw) - hsize - 4 * n_words,
                 "samples_counted_per_row": per_row,
                 "mempak": [(cflags >> (4 + i)) & 1 for i in range(4)],
                 "rumblepak": [(cflags >> (8 + i)) & 1 for i in range(4)]})
    if meta["start_type"] & M64_START_SNAPSHOT:
        meta["not_from_power_on"] = "the movie starts from a savestate (start type 1; needs its .st file)"
    return Movie(samples, per_poll=True, controllers=present, meta=meta, events=events,
                 raw_header=bytes(raw[:hsize]) if version == 3 else None)


def write_m64(path, movie, rom_name=None, rom_crc32=None, rom_country=None, vi_count=None, fps=None,
              start_type=None, author=None, description=None, rerecords=None, uid=None, controller_flags=None):
    """Write a version-3 .m64; movie.samples are per-poll samples. A field left at None keeps the value it had
    in the file the movie was read from, or gets a default for a movie made here: start from power-on, 60 VI
    per second, as many VIs as samples, the plugged-in controllers without paks."""
    present = [1 if c else 0 for c in movie.controllers]
    npres = sum(present)
    if not npres:
        raise MovieError("a movie needs at least one controller")
    n = len(movie.samples)
    fresh = movie.raw_header is None
    hdr = bytearray(M64_HEADER if fresh else movie.raw_header)
    m = movie.meta

    def put(name, value, default):
        if value is None:
            if not fresh:
                return
            value = m[name] if m.get("format") == "m64" and name in m else default
        off, fmt = _M64_FIELDS[name]
        struct.pack_into(fmt, hdr, off, value)

    def put_str(name, value, default):
        if value is None:
            if not fresh:
                return
            value = m.get(name) or default
        off, size = _M64_STRINGS[name]
        b = value.encode("utf-8")
        while len(b) > size:                 # cut at a character boundary
            value = value[:-1]
            b = value.encode("utf-8")
        hdr[off:off + size] = b.ljust(size, b"\0")

    hdr[0:4] = b"M64\x1a"
    put("version", 3, 3)
    put("uid", uid, 0)
    put("vi_count", vi_count, n)
    put("rerecords_low", None if rerecords is None else rerecords & 0xFFFFFFFF, 0)
    if rerecords is not None and hdr[_M64_FIELDS["extended_version"][0]]:
        put("rerecords_high", rerecords >> 32, 0)
    put("fps", fps, 60)
    same_pads = not fresh and present == _m64_present(struct.unpack_from("<I", hdr, 0x20)[0], hdr[0x15])
    if not same_pads:
        put("controller_count", npres, npres)
    # one count for all controllers together, as Mupen64 writes it (or rows, if that is how it was read)
    put("declared_samples", n if m.get("samples_counted_per_row") else n * npres, 0)
    put("start_type", start_type, M64_START_POWER_ON)
    if controller_flags is not None or not same_pads:
        flags = controller_flags if controller_flags is not None else m.get("controller_flags", 0)
        put("controller_flags", (flags & ~0xF) | sum(1 << i for i in range(4) if present[i]), 0)
    put("rom_crc32", None if rom_crc32 is None else rom_crc32 & 0xFFFFFFFF, 0)
    put("rom_country", rom_country, 0x45)
    put_str("rom_name", rom_name, "")
    put_str("video_plugin", None, "none (headless)")
    put_str("sound_plugin", None, "none (headless)")
    put_str("input_plugin", None, "glitch-hunt scripted input")
    put_str("rsp_plugin", None, "mupen64plus-rsp-hle")
    put_str("author", author, "")
    put_str("description", description, "")
    out = [bytes(hdr)]
    for row in movie.samples:
        out.append(struct.pack("<%dI" % npres, *(row[c] & 0xFFFFFFFF for c in range(4) if present[c])))
    data = b"".join(out)
    if path is not None:
        with open(path, "wb") as f:
            f.write(data)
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


_BK2_CONSOLE_CHAR = {"Reset": "r", "Power": "P"}


def _parse_logkey(line):
    """'LogKey:#Reset|Power|#P1 X Axis|P1 Y Axis|...|' -> list of groups, each a list of control names."""
    return [[n for n in g.split("|") if n] for g in line.split(":", 1)[1].strip().split("#")[1:]]


def _split_player(name):
    """'P1 DPad U' -> (0, 'DPad U'); 'Reset' -> (None, 'Reset')."""
    m = re.match(r"P(\d+) (.*)$", name)
    return (int(m.group(1)) - 1, m.group(2)) if m else (None, name)


def parse_bk2_input_log(text):
    """Text of 'Input Log.txt' -> (samples, controllers_present, events).
    events: list of (frame, name) for console buttons such as Reset / Power.

    Reads a line the way BizHawk does: walk the controls in LogKey order, step over every '|', an axis is a
    number up to the next comma, a button is one character that is pressed unless it is '.'."""
    controls = None
    samples, events = [], []
    present = [0, 0, 0, 0]
    for line in text.lstrip("\ufeff").splitlines():
        if line.startswith("LogKey:"):
            controls = [_split_player(name) for g in _parse_logkey(line) for name in g]
            for player, _ in controls:
                if player is not None and player < 4:
                    present[player] = 1
            continue
        if not line.startswith("|"):
            continue
        if controls is None:
            raise MovieError("input line before LogKey (old BizHawk movie format is not supported)")
        row = [0, 0, 0, 0]
        stick = [[0, 0] for _ in range(4)]
        digital = [set() for _ in range(4)]
        pos = 0
        try:
            for player, key in controls:
                while line[pos] == "|":
                    pos += 1
                if key.endswith("Axis"):
                    end = line.index(",", pos)
                    val = int(line[pos:end])
                    pos = end + 1
                    if player is not None and player < 4:
                        stick[player][0 if key.startswith("X") else 1] = max(-128, min(127, val))
                    continue
                pressed = line[pos] != "."
                pos += 1
                if not pressed:
                    continue
                if player is None:
                    events.append((len(samples), key))
                elif player < 4:
                    row[player] |= _BK2_BUTTONS.get(key, 0)
                    if key in _BK2_DIGITAL_STICK:
                        digital[player].add(key)
        except (IndexError, ValueError):
            raise MovieError("input line %d does not fit the LogKey: %r" % (len(samples) + 1, line))
        if line[pos:].strip("|") != "":
            raise MovieError("input line %d has more controls than the LogKey: %r" % (len(samples) + 1, line))
        for c in range(4):
            # BizHawk releases (checked 1.11.6 to 2.9.1): a digital direction means full deflection and wins
            # over the axis value; left is looked at before right, up before down
            for axis, order in ((0, ("A Left", "A Right")), (1, ("A Up", "A Down"))):
                for key in order:
                    if key in digital[c]:
                        stick[c][axis] = _BK2_DIGITAL_STICK[key][axis]
                        break
            row[c] |= ((stick[c][0] & 0xFF) << 16) | ((stick[c][1] & 0xFF) << 24)
        samples.append(row)
    if controls is None:
        raise MovieError("no LogKey line in the input log")
    return samples, present, events


def read_bk2(path_or_file):
    """BizHawk 2.x movie archive: 'Input Log.txt', 'Header.txt', 'SyncSettings.json'. A movie that is anchored
    to a savestate or to a save file cannot be replayed from power-on; why_not_from_power_on says so."""
    with zipfile.ZipFile(path_or_file) as z:
        names = {n.lower(): n for n in z.namelist()}

        def text_of(name):
            return z.read(names[name]).decode("utf-8-sig", "replace") if name in names else None

        log = text_of("input log.txt")
        if log is None:
            raise MovieError("no 'Input Log.txt' in archive (not a .bk2 movie?)")
        samples, present, console = parse_bk2_input_log(log)
        meta = {"format": "bk2", "files": sorted(z.namelist()), "events": console, "vi_count": len(samples)}
        logkey = next(l for l in log.splitlines() if l.startswith("LogKey:"))
        hdr = {}
        for line in (text_of("header.txt") or "").splitlines():
            if line.strip():
                k, _, v = line.partition(" ")
                hdr[k] = v
        sync = text_of("syncsettings.json")
        comments = text_of("comments.txt")
    meta.update({"header": hdr, "logkey": logkey, "sync_settings_text": (sync or "").strip(),
                 "comments": (comments or "").strip(), "rom_name": hdr.get("GameName", ""),
                 "author": hdr.get("Author", ""), "platform": hdr.get("Platform", ""), "core": hdr.get("Core", ""),
                 "rom_hash": hdr.get("SHA1") or hdr.get("MD5") or hdr.get("CRC32") or "",
                 "emulator": hdr.get("OriginalEmuVersion") or hdr.get("emuVersion", "")})
    try:
        meta["rerecords"] = int(hdr.get("rerecordCount", "0") or 0)
    except ValueError:
        meta["rerecords"] = 0
    try:
        meta["sync_settings"] = json.loads(sync) if sync and sync.strip() else {}
    except ValueError:
        meta["sync_settings"] = None

    def flag(key):
        return hdr.get(key, "").strip().lower() == "true"

    meta["starts_from_savestate"] = flag("StartsFromSavestate") or any(
        n in names for n in ("core.bin", "core.bin.zst", "coretext.txt", "coretext.txt.zst"))
    meta["starts_from_saveram"] = flag("StartsFromSaveRam") or any(
        n in names for n in ("moviesaveram.bin", "moviesaveram.bin.zst"))
    if meta["starts_from_savestate"]:
        meta["not_from_power_on"] = "the movie starts from a savestate of the emulator it was made with"
    elif meta["starts_from_saveram"]:
        meta["not_from_power_on"] = "the movie starts with a save file (MovieSaveRam.bin), which is not supported"
    resets = {"Reset": "SoftReset", "Power": "HardReset"}
    return Movie(samples, per_poll=False, controllers=present, meta=meta,
                 events=[(f, resets[n]) for f, n in console if n in resets])


def format_bk2_input_log(movie):
    """The input log as BizHawk writes it. A movie read from a .bk2 keeps its own LogKey (column order)."""
    key = movie.meta.get("logkey")
    if not key:
        key = "LogKey:#Reset|Power|" + "".join(
            "#" + "".join("P%d %s|" % (p + 1, n) for n in _BK2_ORDER) for p in range(4) if movie.controllers[p])
    groups = [[_split_player(n) for n in g] for g in _parse_logkey(key)]
    console = {}
    for f, name in movie.meta["events"] if movie.meta.get("format") == "bk2" else \
            [(f, {"SoftReset": "Reset", "HardReset": "Power"}[e]) for f, e in movie.events]:
        console.setdefault(f, set()).add(name)
    lines = ["[Input]", key]
    for k, row in enumerate(movie.samples):
        s = "|"
        for g in groups:
            for player, name in g:
                b, x, y = unword(row[player]) if player is not None and player < 4 else (0, 0, 0)
                if name.endswith("Axis"):
                    s += "%5d," % (x if name.startswith("X") else y)
                elif player is None:
                    s += _BK2_CONSOLE_CHAR.get(name, "!") if name in console.get(k, ()) else "."
                else:                       # digital-stick columns stay empty: the axes carry the deflection
                    s += _BK2_CHAR.get(name, "?") if b & _BK2_BUTTONS.get(name, 0) else "."
            s += "|"
        lines.append(s)
    lines.append("[/Input]")
    return "\r\n".join(lines) + "\r\n"


def write_bk2(path, movie, game_name=None, author=None, sha1=None):
    """Write a BizHawk 2.x archive. A movie read from a .bk2 keeps its header lines, sync settings and
    comments; otherwise a minimal header is made. Savestates and save files are not carried over."""
    if movie.meta.get("format") == "bk2":
        hdr = dict(movie.meta["header"])
        for k in ("StartsFromSavestate", "StartsFromSaveRam"):
            hdr.pop(k, None)
    else:
        hdr = {"MovieVersion": "BizHawk v2.0.0", "Author": "", "emuVersion": "glitch-hunt",
               "OriginalEmuVersion": "glitch-hunt", "Platform": "N64", "GameName": movie.meta.get("rom_name", ""),
               "SHA1": "", "Core": "Mupen64Plus", "rerecordCount": "0"}
    for k, v in (("GameName", game_name), ("Author", author), ("SHA1", sha1 and sha1.upper())):
        if v is not None:
            hdr[k] = v
    buf = io.BytesIO() if path is None else None
    with zipfile.ZipFile(path if path is not None else buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("BizState 1.0", "3")
        z.writestr("BizVersion.txt", "glitch-hunt\r\n")
        z.writestr("Header.txt", "".join("%s %s\r\n" % kv for kv in hdr.items()))
        z.writestr("Comments.txt", movie.meta.get("comments", "") + "\r\n")
        z.writestr("Subtitles.txt", "\r\n")
        z.writestr("SyncSettings.json", (movie.meta.get("sync_settings_text") or "{}") + "\r\n")
        z.writestr("Input Log.txt", format_bk2_input_log(movie))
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


def ports(movie):
    """What to plug into the four controller ports for this movie, as Emu(controllers=...) wants it:
    0 nothing, 1 pad, 2 pad with memory pak, 3 pad with rumble pak."""
    out = [1 if c else 0 for c in movie.controllers]
    if movie.meta.get("format") == "m64":
        for i in range(4):
            if out[i] and movie.meta["rumblepak"][i]:
                out[i] = 3
            elif out[i] and movie.meta["mempak"][i]:
                out[i] = 2
    elif movie.meta.get("format") == "bk2":
        # BizHawk's N64 sync settings: {"o": {"Controllers": [{"PakType": 1 none | 2 memory | 3 rumble, "IsConnected": true}]}}
        cfg = movie.meta.get("sync_settings") or {}
        cfg = cfg.get("o", cfg) if isinstance(cfg, dict) else {}
        pads = cfg.get("Controllers") if isinstance(cfg, dict) else None
        for i, c in enumerate(pads if isinstance(pads, list) else []):
            if i < 4 and isinstance(c, dict):
                out[i] = {2: 2, 3: 3}.get(c.get("PakType"), 1) if c.get("IsConnected") else 0
    return tuple(out)


def replay(emu, movie, max_frames=None, chunk=600, on_chunk=None, first_sample=0):
    """Feed a movie to an emu.Emu. Returns the number of video frames emulated.

    Per-frame movies (.bk2) run one frame per sample. Per-poll movies (.m64) run until every sample has been
    consumed by a controller poll (or max_frames, default: the movie's VI count + 10% + 600). Console resets
    in movie.events happen where the movie has them. first_sample: skip this many samples; a .bk2 that starts
    from power-on needs first_sample=emu.frame, because BizHawk counts the frames before the first vertical
    interrupt too. on_chunk(emu, frames_done) is called whenever frames_done is a multiple of `chunk` and
    once more at the end. movie.meta["samples_consumed"] tells how much of the movie was used."""
    data = movie.to_bytes()
    n = len(movie.samples)
    events = sorted(e for e in movie.events if e[0] >= first_sample)
    pos, done, reported = first_sample, 0, -1
    if max_frames is None:
        max_frames = n if not movie.per_poll else int(max(movie.meta.get("vi_count", n), n) * 1.1) + 600
    first = next((i for i in range(4) if movie.controllers[i]), 0)
    while pos < n and done < max_frames:
        k = min(chunk - done % chunk, max_frames - done)
        at = events[0][0] if events else n
        if not movie.per_poll:
            if events and at == pos:                       # BizHawk resets, then runs the frame
                emu.reset(hard=events.pop(0)[1] == "HardReset")
                continue
            k = min(k, at - pos)
            pos += k
            done += emu.run(k, data[(pos - k) * 16:pos * 16])
        else:
            end = min(at + 1, n)                           # Mupen64 resets at the poll that reads the reset word
            done += emu.run(k, data[pos * 16:end * 16], per_poll=True, stop_on_polls=True)
            pos = min(pos + emu.health()["polls_last_run"][first], end)
            if events and pos == at + 1:
                emu.reset(hard=events.pop(0)[1] == "HardReset")
        movie.meta["samples_consumed"] = pos
        if on_chunk and done % chunk == 0 and done != reported:
            on_chunk(emu, done)
            reported = done
    movie.meta["samples_consumed"] = pos
    if on_chunk and done != reported:
        on_chunk(emu, done)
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
