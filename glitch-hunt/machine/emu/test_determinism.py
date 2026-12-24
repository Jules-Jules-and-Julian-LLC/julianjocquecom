#!/usr/bin/env python3
"""Determinism proof: same ROM + same savestate + same inputs => byte-identical machine state.

    python3 test_determinism.py [--rom ROM] [--frames 3000] [--cpu 2] [--all-cpus] [--json out.json]

Checks (each compares SHA-256 of all 8 MB of RDRAM, and of the complete savestate = CPU registers,
event queue, RCP registers, RSP memory, save media ...):
  A  same process:   load state, run N frames of random input on 4 controllers; twice.
  B  fresh process:  two new emulator processes load the state file and run the same input.
  C  power-on:       two fresh processes boot from power-on and run the same input (no savestate).
  D  transparency:   run N straight  ==  run N/2, save, load, run N/2.
  E  granularity:    run(N) in one call  ==  N calls of run(1).
  F  sensitivity:    flipping one stick bit in one frame changes RAM within the next 3 frames (so the
                     comparison can fail). Whether the change is still there at the end is recorded as
                     "one_bit_flip_persists_to_end": true for a program that remembers its input
                     (ghtest.z64), false for one that only displays the live pad (m64p_test_rom.v64).
  G  re-creation:    a second Emu created in the same process after close() matches a fresh process.
Every 500 frames a RAM fingerprint is logged so that a divergence can be located.
Without --rom the two freely redistributable plumbing ROMs are used; results are plumbing results.
"""
import argparse
import hashlib
import json
import os
import random
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import emu as E  # noqa: E402

CHORD_MASKS = (0x2000 | 0x1000 | 0x0020, 0x2000 | 0x1000 | 0x0010)   # crash / hang chords of ghtest.z64


def make_inputs(n, seed, safe=True):
    """n frames x 4 controllers of random buttons and stick positions, packed for Emu.run()."""
    r = random.Random(seed)
    out = []
    for _ in range(n):
        for c in range(4):
            b = r.getrandbits(14)
            if safe and c == 0 and b in CHORD_MASKS:
                b |= 0x0080
            out.append(E.pad(b, r.randint(-128, 127), r.randint(-128, 127)))
    return struct.pack("=%dI" % len(out), *out)


def digest(e):
    st = e.save_state()
    # the container header holds our own bookkeeping (frame counter), the rest is machine state
    return {"ram": e.ram_hash(), "state": hashlib.sha256(bytes(st[E.STATE_HEADER:])).hexdigest(), "cpu": e.cpu_fingerprint()}


def run_logged(e, inputs, n, chunk=500):
    log = []
    done = 0
    while done < n:
        k = min(chunk, n - done)
        e.run(k, inputs[done * 16:(done + k) * 16])
        done += k
        log.append("%016x" % e.ram_fingerprint())
    return log


def child(args):
    """Fresh process: optional state load, run, print digest as JSON."""
    e = E.Emu(args.rom, cpu=args.cpu, controllers=tuple(int(c) for c in args.controllers), msg_level=1)
    if args.state:
        e.load_state_file(args.state)
    elif args.warmup:
        e.run(args.warmup)
    inputs = open(args.inputs, "rb").read()
    t0 = time.perf_counter()
    log = run_logged(e, inputs, args.frames)
    dt = time.perf_counter() - t0
    d = digest(e)
    d["log"] = log
    d["fps"] = args.frames / dt
    e.close()
    print("RESULT " + json.dumps(d))


def spawn(rom, cpu, frames, inputs_path, state=None, warmup=0, controllers="1111"):
    cmd = [sys.executable, os.path.abspath(__file__), "--child", "--rom", rom, "--cpu", str(cpu),
           "--frames", str(frames), "--inputs", inputs_path, "--warmup", str(warmup),
           "--controllers", controllers]
    if state:
        cmd += ["--state", state]
    out = subprocess.run(cmd, capture_output=True, text=True, timeout=1800)
    for line in out.stdout.splitlines():
        if line.startswith("RESULT "):
            return json.loads(line[7:])
    raise RuntimeError("child failed: %s\n%s" % (out.stdout[-2000:], out.stderr[-2000:]))


def same(a, b):
    return a["ram"] == b["ram"] and a["state"] == b["state"] and a["cpu"] == b["cpu"]


def test_rom(rom, cpu, frames, warmup, tmp):
    res = {"rom": os.path.basename(rom), "cpu": cpu, "frames": frames, "checks": {}}
    inputs = make_inputs(frames, 1234)
    inputs_path = os.path.join(tmp, "inputs_%d.bin" % cpu)
    open(inputs_path, "wb").write(inputs)
    state_path = os.path.join(tmp, "state_%d.ghs" % cpu)

    e = E.Emu(rom, cpu=cpu, controllers=(1, 1, 1, 1), msg_level=1)
    res["rom_name"], res["rom_sha1"] = e.rom_name, e.rom_sha1
    e.run(warmup, make_inputs(warmup, 99))
    st = e.save_state_file(state_path)

    # A: same process, twice
    t0 = time.perf_counter()
    log1 = run_logged(e, inputs, frames)
    res["fps"] = round(frames / (time.perf_counter() - t0), 1)
    d1 = digest(e)
    e.load_state(st)
    log2 = run_logged(e, inputs, frames)
    d2 = digest(e)
    res["checks"]["A_same_process_reload"] = same(d1, d2) and log1 == log2
    res["ram_sha256"] = d1["ram"]
    res["state_sha256"] = d1["state"]
    res["polls_controller1_last_500_frames"] = e.health()["polls_last_run"][0]

    # D: savestate transparency
    e.load_state(st)
    half = frames // 2
    e.run(half, inputs[:half * 16])
    mid = e.save_state()
    e.run(7, None)                      # disturb the machine, then come back
    e.load_state(mid)
    e.run(frames - half, inputs[half * 16:])
    d4 = digest(e)
    res["checks"]["D_save_load_midway"] = same(d1, d4)

    # E: one frame per call
    e.load_state(st)
    for k in range(frames):
        e.run(1, inputs[k * 16:(k + 1) * 16])
    d5 = digest(e)
    res["checks"]["E_single_frame_steps"] = same(d1, d5)

    # F: the test must be able to fail
    bad = bytearray(inputs)
    w, = struct.unpack_from("=I", bad, half * 16)
    struct.pack_into("=I", bad, half * 16, w ^ 0x00010000)
    near = []
    for inp in (inputs, bytes(bad)):
        e.load_state(st)
        e.run(half, inp[:half * 16])
        near.append([])
        for k in range(half, min(half + 4, frames)):
            e.run(1, inp[k * 16:(k + 1) * 16])
            near[-1].append(e.ram_hash())
    e.run(frames - half - 4, bytes(bad)[(half + 4) * 16:])
    d6 = digest(e)
    if res["polls_controller1_last_500_frames"] > 0:
        res["checks"]["F_one_bit_changes_ram"] = near[0] != near[1]
        res["one_bit_flip_persists_to_end"] = d6["ram"] != d1["ram"]
    else:
        res["note"] = "ROM never reads the controller during the run: input sensitivity (F) not applicable"
    e.close()

    # G: a second emulator in this same process (after close) behaves like a fresh process
    e = E.Emu(rom, cpu=cpu, controllers=(1, 1, 1, 1), msg_level=1)
    logg = run_logged(e, inputs, frames)
    dg = digest(e)
    e.close()

    # B: two fresh processes from the state file
    b1 = spawn(rom, cpu, frames, inputs_path, state=state_path)
    b2 = spawn(rom, cpu, frames, inputs_path, state=state_path)
    res["checks"]["B_fresh_process_from_state"] = same(d1, b1) and same(d1, b2) and b1["log"] == log1
    if not res["checks"]["B_fresh_process_from_state"]:
        res["first_divergent_chunk"] = next((i for i, (x, y) in enumerate(zip(log1, b1["log"])) if x != y), None)

    # C: two fresh processes from power-on
    c1 = spawn(rom, cpu, frames, inputs_path, warmup=0)
    c2 = spawn(rom, cpu, frames, inputs_path, warmup=0)
    res["checks"]["C_power_on_twice"] = same(c1, c2) and c1["log"] == c2["log"]
    res["power_on_ram_sha256"] = c1["ram"]
    res["checks"]["G_second_instance_same_process"] = same(dg, c1) and logg == c1["log"]
    res["pass"] = all(res["checks"].values())
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", action="append")
    ap.add_argument("--frames", type=int, default=3000)
    ap.add_argument("--warmup", type=int, default=300)
    ap.add_argument("--cpu", type=int, default=E.CPU_DYNAREC)
    ap.add_argument("--all-cpus", action="store_true")
    ap.add_argument("--json")
    ap.add_argument("--child", action="store_true")
    ap.add_argument("--inputs")
    ap.add_argument("--state")
    ap.add_argument("--controllers", default="1111")
    args = ap.parse_args()
    if args.child:
        args.rom = args.rom[0]
        return child(args)

    roms = args.rom
    plumbing = False
    if not roms:
        plumbing = True
        roms = [os.path.join(E.LIBDIR, "ghtest.z64"), E.find_test_rom()]
        roms = [r for r in roms if os.path.isfile(r)]
    cpus = [2, 1, 0] if args.all_cpus else [args.cpu]
    results = []
    ok = True
    with tempfile.TemporaryDirectory(prefix="ghdet_") as tmp:
        for rom in roms:
            for cpu in cpus:
                r = test_rom(rom, cpu, args.frames, args.warmup, tmp)
                r["plumbing_rom"] = plumbing
                results.append(r)
                ok = ok and r["pass"]
                print("%s  %-22s cpu=%d frames=%d fps=%.0f polls=%d  %s" % (
                    "PASS" if r["pass"] else "FAIL", r["rom"], cpu, r["frames"], r["fps"],
                    r["polls_controller1_last_500_frames"], " ".join("%s=%s" % (k[0], "ok" if v else "FAIL")
                                                     for k, v in sorted(r["checks"].items()))))
                print("      ram sha256 %s" % r["ram_sha256"])
    # report only: do the three CPU cores agree with each other?
    by_rom = {}
    for r in results:
        by_rom.setdefault(r["rom"], {})[r["cpu"]] = r["ram_sha256"]
    for rom, d in by_rom.items():
        if len(d) > 1:
            print("cross-core agreement for %s: %s" % (rom, "identical" if len(set(d.values())) == 1 else "DIFFERENT " + str(d)))
    if args.json:
        json.dump({"pass": ok, "results": results}, open(args.json, "w"), indent=1)
    print("DETERMINISM", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
