#!/usr/bin/env python3
"""Tests of the file check and of the whole command (python3 test_rom_checks.py). No game data is involved: the
"wrong" files are made up here (a cartridge header and zeros), and the project's own test ROM stands in for the
right one where the check has to say yes."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

import emu as E
import rom_checks as C
import rom_id

ROM = os.path.join(E.LIBDIR, "ghtest.z64")
fails = []


def check(name, ok, detail=""):
    print("%s  %s %s" % ("ok  " if ok else "FAIL", name, detail))
    if not ok:
        fails.append(name)


def swapped(z, order):
    a = bytearray(len(z))
    for i in range(0, len(z), 4):
        w = z[i:i + 4]
        a[i:i + 4] = bytes((w[1], w[0], w[3], w[2])) if order == "v64" else w[::-1]
    return bytes(a)


def header(cart=b"ZS", country=b"E", name=b"ZELDA MAJORA'S MASK ", size=1 << 20):
    h = bytearray(size)
    h[0:4], h[0x20:0x34], h[0x3C:0x3E], h[0x3E:0x3F] = b"\x80\x37\x12\x40", name.ljust(20), cart, country
    return bytes(h)


def run(*args, env=None):
    r = subprocess.run([os.path.join(C.HERE, "run_rom_checks.sh")] + list(args), capture_output=True, text=True, timeout=400,
                       env=dict(os.environ, **(env or {})))
    return r.returncode, r.stdout + r.stderr


def files_here():
    """Every file in this folder by name (not git status: that changes when somebody commits meanwhile)."""
    return {os.path.join(d, f) for d, _, fs in os.walk(C.HERE) if "__pycache__" not in d for f in fs}


def main():
    tmp = tempfile.mkdtemp(prefix="ghromid_")

    def file(name, data):
        p = os.path.join(tmp, name)
        with open(p, "wb") as f:
            f.write(data)
        return p

    exp = rom_id.expected()
    check("expected checksums: the decompilation's files and the built-in copy agree", exp == rom_id._BUILTIN, " ".join(exp))
    # ---- the right file in every byte order (the test ROM plays the right file, its checksum put on the list)
    z = open(ROM, "rb").read()
    md5, real = hashlib.md5(z).hexdigest(), rom_id.expected
    rom_id.expected = lambda: {md5: "stand-in"}
    for order in ("z64", "v64", "n64"):
        p = file("a.bin", z if order == "z64" else swapped(z, order))
        r = rom_id.identify(p)
        check(".%s byte order is recognised, whatever the file is called" % order, r["ok"] and r["order"].startswith("." + order) and r["md5"] == md5)
        with E.Emu(p) as e:
            e.run(200)
            r["ram"] = e.ram_hash()
        ref = r["ram"] if order == "z64" else ref
        check("... and the emulator runs it the same", r["ram"] == ref and e.rom_settings["md5"] == md5)
    rom_id.expected = real

    # ---- polite refusals through the real command
    with zipfile.ZipFile(os.path.join(tmp, "rom.zip"), "w") as f:
        f.writestr("rom.z64", header())
    cases = [("another game", ROM, "but another game"), ("a text file", file("notes.txt", b"hello"), "does not look like a Nintendo 64 ROM"),
             ("no such file", os.path.join(tmp, "nothing.z64"), "There is no file"), ("a folder", tmp, "That is a folder"),
             ("a zip file", os.path.join(tmp, "rom.zip"), "Please unpack it"), ("an empty file", file("empty.z64", b""), "does not look like"),
             ("Japanese version", file("j.z64", header(country=b"J")), "but the Japanese version"),
             ("European version", file("p.v64", swapped(header(country=b"P"), "v64")), "but the European version"),
             ("incomplete copy", file("s.n64", swapped(header(), "n64")), "too short"),
             ("changed copy", file("h.z64", header(size=32 << 20)), "contents differ from the original")]
    for name, path, words in cases:
        code, text = run(path)
        listed = all(m in text for m in exp)
        check("refused: %s" % name, code == C.WRONG_FILE and words in text and listed and "Nothing was changed or copied" in text
              and "Traceback" not in text and "STEP 2" not in text, "exit %d, both checksums shown: %s" % (code, listed))
        if name == "another game":
            print("\n".join("      | " + t for t in text.strip().split("\n")))

    # ---- nothing of the game may end up in the repository
    code, text = run("--homebrew", "--run-dir", os.path.join(C.HERE, "results", "runs"))
    check("results with savestates are refused inside the repository", code == C.IN_REPO and not os.path.exists(os.path.join(C.HERE, "results", "runs")))
    rom_id_identify, C.rom_id.identify = C.rom_id.identify, lambda p: {"ok": True, "path": os.path.abspath(p), "form": "", "order": "", "md5": "", "bytes": 0}
    try:
        code = C.main([os.path.join(C.HERE, "rom_checks.py"), "--run-dir", tmp])       # any file in the repo, pretending it is the ROM
    finally:
        C.rom_id.identify = rom_id_identify
    check("a ROM lying inside the repository is refused before anything runs", code == C.IN_REPO)

    # ---- the whole chain
    before = files_here()
    run_dir = os.path.join(tmp, "run")
    code, text = run("--homebrew", "--run-dir", run_dir, "--frames", "600", "--explore-minutes", "0.05")
    rep = json.load(open(os.path.join(run_dir, "report.json")))
    check("rehearsal goes through all six steps", code == 0 and all("STEP %d of 6" % i in text for i in range(1, 7)) and "Traceback" not in text)
    check("... repeats exactly, 17 of 17 memory checks, planted glitch confirmed, explorer ran",
          rep["start"]["repeats_exactly"] and rep["gameplay"]["repeats_exactly"] and rep["selfcheck"]["passed"] == rep["selfcheck"]["of"] == 17
          and len(rep["leads"]["confirmed"]) == 1 and rep["explorer"]["tries"] > 0)
    new = files_here() - before
    check("... and leaves no new file in this folder", not new, " ".join(sorted(new)))
    code, text = run("--homebrew", "--run-dir", run_dir, "--frames", "300", "--explore-minutes", "0", "--state", os.path.join(run_dir, "in_game.ghs"))
    check("a savestate can be the starting point", code == 0 and "Using your savestate" in text)
    code, text = run("--homebrew", "--run-dir", run_dir, "--frames", "300", "--state", os.path.join(tmp, "a.bin"))
    check("a file that is no savestate is refused in plain words", code == C.NO_GAMEPLAY and "could not load the savestate" in text and "Traceback" not in text)

    # ---- which leads can run
    def why(lead):
        return C.why_not_runnable(lead, os.path.join(tmp, "x.json"))
    good = {"inputs": [["A", 0, 0, 5]], "confirm": [{"field": "save.save.day", "op": ">", "value": 3}]}
    check("leads: runnable form accepted, others say what they lack",
          why(good) is None and why(dict(good, start_state="none.ghs")) == "needs the savestate none.ghs, which is not there"
          and why({"start": "on a ledge", "inputs": [{"frames": 2}], "success": "x"})
          == "needs a savestate at its starting place, an exact button script and machine-readable conditions" and why([]) == "not a lead")
    shutil.rmtree(tmp, ignore_errors=True)
    print("ONE-COMMAND TESTS:", "ALL PASS" if not fails else "FAILED: %s" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
