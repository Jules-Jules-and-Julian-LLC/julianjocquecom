#!/usr/bin/env python3
"""First-contact checks for a ROM (called by run_rom_checks.sh):
boot, run N frames, save a state, run N more with scripted input, reload the state (in this process
and in a fresh process), re-run, compare RAM hashes, print speed and savestate timings."""
import argparse
import hashlib
import json
import os
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import emu as E                # noqa: E402
import test_determinism as T   # noqa: E402

# md5 of the images the decompilation project documents (baseroms/n64-us/checksum*.md5)
KNOWN_MD5 = {
    "2a0a8acb61538235bc1094d297fb6556": "Majora's Mask (US), retail image (compressed) - the expected file",
    "f46493eaa0628827dbd6ad3ecd8d65d6": "Majora's Mask (US), decompressed rebuild of the decompilation project",
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--frames", type=int, default=2000)
    ap.add_argument("--cpu", type=int, default=E.CPU_DYNAREC)
    ap.add_argument("--json")
    a = ap.parse_args()
    N = a.frames
    raw = open(a.rom, "rb").read()
    md5 = hashlib.md5(raw).hexdigest()
    out = {"rom": os.path.abspath(a.rom), "bytes": len(raw), "file_md5": md5, "cpu": a.cpu, "frames": N}
    print("ROM file      %s (%d bytes)" % (a.rom, len(raw)))
    print("file md5      %s  %s" % (md5, KNOWN_MD5.get(md5, "(not one of the documented Majora's Mask US images; "
                                                         "byte-swapped .v64/.n64 files hash differently)")))
    e = E.Emu(a.rom, cpu=a.cpu, msg_level=2)
    out.update(rom_name=e.rom_name, rom_sha1=e.rom_sha1, settings=e.rom_settings,
               crc="%08X-%08X" % e.rom_crc, rdram_mb=e.rdram_size >> 20)
    print("internal name %r  crc %s  country 0x%02X  cart id %s" % (e.rom_name, out["crc"], e.rom_country, e.rom_cart_id))
    print("core settings %s" % json.dumps(e.rom_settings))
    print("native md5    %s  %s" % (e.rom_settings["md5"], KNOWN_MD5.get(e.rom_settings["md5"], "")))

    # 1. boot and run N frames with a neutral pad
    e.run(N)
    fps_boot = e.last_fps
    h = e.health()
    print("boot + %d frames: %.0f frames/s (%.1fx real time at 60 Hz)  polls %s  exceptions %s" % (
        N, fps_boot, fps_boot / 60.0, h["polls_last_run"], h["exceptions"] or "none"))
    out.update(fps_boot=round(fps_boot, 1), health_after_boot={k: h[k] for k in ("crashed", "frames_since_poll", "polls_last_run")})
    if h["crashed"]:
        print("WARNING: the emulated CPU took a fatal exception during boot: %s" % h["fatal_exceptions"])

    # 2. savestate timings
    buf = bytearray(e.state_size())
    t = time.perf_counter(); st = e.save_state(buf); t_save = time.perf_counter() - t
    t = time.perf_counter(); e.load_state(st); t_load = time.perf_counter() - t
    tmp = tempfile.mkdtemp(prefix="ghcheck_")
    path = os.path.join(tmp, "check.ghs")
    t = time.perf_counter(); e.save_state_file(path); t_fsave = time.perf_counter() - t
    t = time.perf_counter(); e.load_state_file(path); t_fload = time.perf_counter() - t
    print("savestate: memory save %.1f ms, load %.1f ms (%d bytes); file save %.1f ms, load %.1f ms (%d bytes)" % (
        t_save * 1e3, t_load * 1e3, len(st), t_fsave * 1e3, t_fload * 1e3, os.path.getsize(path)))
    out.update(save_ms=round(t_save * 1e3, 2), load_ms=round(t_load * 1e3, 2), file_save_ms=round(t_fsave * 1e3, 2),
               file_load_ms=round(t_fload * 1e3, 2), state_bytes=len(st), state_file_bytes=os.path.getsize(path))

    # 3. run N frames of scripted input, reload, re-run, compare
    inputs = T.make_inputs(N, 4242, safe=True)
    ipath = os.path.join(tmp, "inputs.bin")
    open(ipath, "wb").write(inputs)
    h0 = e.ram_hash()
    e.run(N, inputs)
    fps_run = e.last_fps
    h1 = e.ram_hash()
    e.load_state_file(path)
    h0b = e.ram_hash()
    e.run(N, inputs)
    h2 = e.ram_hash()
    hl = e.health()
    e.close()
    fresh = T.spawn(a.rom, a.cpu, N, ipath, state=path, controllers="1000")
    ok = (h0 == h0b) and (h1 == h2) and (fresh["ram"] == h1)
    print("scripted input, %d frames: %.0f frames/s (%.1fx real time)" % (N, fps_run, fps_run / 60.0))
    print("RAM sha256 after state load    %s" % h0)
    print("RAM sha256 run 1               %s" % h1)
    print("RAM sha256 run 2 (reloaded)    %s  %s" % (h2, "same" if h1 == h2 else "DIFFERENT"))
    print("RAM sha256 run 3 (new process) %s  %s" % (fresh["ram"], "same" if fresh["ram"] == h1 else "DIFFERENT"))
    print("controller polls in last run: %s, exceptions: %s" % (hl["polls_last_run"], hl["exceptions"] or "none"))
    print("RESULT: %s  (%.0f frames/s)" % ("PASS - savestate reload is deterministic" if ok else "FAIL - runs diverged", fps_run))
    out.update(fps=round(fps_run, 1), ram_after_load=h0, ram_run1=h1, ram_run2=h2, ram_fresh_process=fresh["ram"],
               deterministic=ok)
    if a.json:
        json.dump(out, open(a.json, "w"), indent=1, default=str)
    import shutil
    shutil.rmtree(tmp, ignore_errors=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
