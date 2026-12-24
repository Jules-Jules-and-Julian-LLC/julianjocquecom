#!/usr/bin/env python3
"""Is this file the game we need? Reads the ROM where it lies, copies nothing.

    python3 rom_id.py /path/to/rom        exit code 0 = right game, 3 = readable file but not the right one

The same cartridge image exists in three byte orders (.z64 as the console sees it, .v64 with the bytes of every
pair swapped, .n64 with every group of four reversed). The checksum is taken after bringing the bytes into .z64
order, in memory, so the file name's ending does not matter.
"""
import hashlib
import os
import re
import sys
import zipfile

DECOMP_ROMS = os.environ.get("GH_DECOMP", "/home/user/zeldaret/mm") + "/baseroms/n64-us"
# md5 -> which form. The decompilation documents both; these are its values, used if the checkout is not there.
_BUILTIN = {"2a0a8acb61538235bc1094d297fb6556": "original cartridge image (compressed, 32 MB)",
            "f46493eaa0628827dbd6ad3ecd8d65d6": "decompressed image as rebuilt by the decompilation project"}
RETAIL_MD5 = "2a0a8acb61538235bc1094d297fb6556"
NAME = "The Legend of Zelda: Majora's Mask, Nintendo 64, US version"
COUNTRIES = {"E": "US", "J": "Japanese", "P": "European", "D": "German", "F": "French", "I": "Italian", "S": "Spanish",
             "U": "Australian", "X": "European", "Y": "European"}


def expected():
    """{md5: description}, read from the decompilation's checksum files when they are there."""
    out = {}
    for fn, what in (("checksum-compressed.md5", _BUILTIN[RETAIL_MD5]),
                     ("checksum.md5", _BUILTIN["f46493eaa0628827dbd6ad3ecd8d65d6"])):
        try:
            md5 = re.match(r"([0-9a-f]{32})\s", open(os.path.join(DECOMP_ROMS, fn)).read()).group(1)
        except (OSError, AttributeError):
            continue
        out[md5] = what
    return out or dict(_BUILTIN)


def to_z64(raw):
    """(bytes in .z64 order, name of the order the file is in, or None if this is not an N64 image)."""
    head = bytes(raw[:4])
    if head == b"\x80\x37\x12\x40":
        return raw, ".z64 (native order)"
    if len(raw) % 4 == 0 and head in (b"\x37\x80\x40\x12", b"\x40\x12\x37\x80"):
        a = bytearray(raw)
        if head[0] == 0x37:
            a[0::2], a[1::2] = raw[1::2], raw[0::2]
            return bytes(a), ".v64 (bytes swapped in pairs)"
        for i in range(4):
            a[i::4] = raw[3 - i::4]
        return bytes(a), ".n64 (groups of four reversed)"
    return raw, None


def identify(path):
    """Look at a file; returns a dict with ok, form, md5 (of the .z64 order), and why (plain text) if not ok."""
    r = {"path": os.path.abspath(path), "ok": False, "why": None, "form": None, "md5": None, "order": None}
    if not os.path.isfile(path):
        r["why"] = "That is a folder. I need the ROM file itself." if os.path.isdir(path) else "There is no file at that path."
        return r
    size = r["bytes"] = os.path.getsize(path)
    if size > 128 << 20:
        r["why"] = "The file is %d MB; no Nintendo 64 cartridge is that large." % (size >> 20)
        return r
    try:
        with open(path, "rb") as f:
            raw = f.read()
    except OSError as ex:
        r["why"] = "I am not allowed to read it, or the disk failed: %s" % ex
        return r
    if zipfile.is_zipfile(path) or raw[:4] == b"Rar!" or raw[:6] == b"7z\xbc\xaf\x27\x1c" or raw[:2] == b"\x1f\x8b":
        r["why"] = "This is a compressed archive. Please unpack it and give me the ROM file inside."
        return r
    z, order = to_z64(raw)
    r["order"] = order
    r["md5"] = hashlib.md5(z).hexdigest()
    if order is None:
        r["why"] = "This does not look like a Nintendo 64 ROM (it does not start with the N64 header)."
        return r
    name = z[0x20:0x34].decode("latin-1").strip("\0 ")
    r.update(name=name, cart_id=z[0x3C:0x3E].decode("latin-1"), country=chr(z[0x3E]), version=z[0x3F])
    form = expected().get(r["md5"])
    if form:
        r.update(ok=True, form=form)
        return r
    if r["cart_id"] != "ZS":
        r["why"] = "This is a Nintendo 64 ROM, but another game: %r." % name
    elif r["country"] != "E":
        r["why"] = "This is Majora's Mask, but the %s version. The addresses this project uses are for the US version only." \
            % COUNTRIES.get(r["country"], "'%s'" % r["country"])
    elif size < 32 << 20:
        r["why"] = "This is the US Majora's Mask, but the file is too short (%.1f MB instead of 32): the copy is incomplete." % (size / 1048576)
    else:
        r["why"] = ("This is the US Majora's Mask, but its contents differ from the original cartridge: it is a patched "
                    "copy (a hack, translation or randomizer seed) or a damaged one.")
    return r


def refusal(r):
    """The polite no, with everything needed to put it right."""
    lines = ["I cannot use this file: %s" % r["path"], "", "  " + r["why"], ""]
    if r.get("md5"):
        lines += ["  Its checksum (md5%s):  %s" % (", in .z64 byte order" if r["order"] else "", r["md5"])]
    lines += ["  What I need is your own copy of %s." % NAME, "  Either form is fine, in any byte order (.z64, .v64 or .n64):"]
    lines += ["    md5 %s   %s" % kv for kv in expected().items()]
    lines += ["", "Nothing was changed or copied. When you have the right file, run the same command again."]
    return "\n".join(lines)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    r = identify(sys.argv[1])
    if not r["ok"]:
        print(refusal(r))
        sys.exit(3)
    print("Yes, this is %s.\n  %s, file is %s, md5 %s" % (NAME, r["form"], r["order"], r["md5"]))
