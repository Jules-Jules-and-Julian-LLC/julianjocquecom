#!/usr/bin/env python3
"""Speed measurements: one emulator per CPU core type, savestates, a fleet of 1, 2 and 4, and the explorer.

    python3 measure.py [--rom ROM] [--state in_game.ghs] [--workers 1,2,4] [--json FILE]

Two numbers for everything: per second on the clock (what you get right now, less when other programs are busy) and
per second of processor time (what one core delivers when it has nothing else to do; other programs disturb it much
less). Without --rom it measures the project's homebrew ROM, which is far lighter than a commercial game: a real
game WILL be slower. With the game, give it the in_game.ghs that run_rom_checks.sh leaves behind.
"""
import argparse
import json
import os
import resource
import statistics
import subprocess
import sys
import time

import emu as E
import test_determinism as T

HERE = os.path.dirname(os.path.abspath(__file__))


def timed(fn):
    w, c = time.perf_counter(), time.process_time()
    fn()
    return time.perf_counter() - w, time.process_time() - c


def one(rom, cpu, state, frames=1200, rounds=5):
    """One emulator in this process: speed with random input, savestate times. The best of a few rounds counts."""
    e = E.Emu(rom, cpu=cpu)
    try:
        if state:
            e.load_state_file(state)
        else:
            e.run(120)
        start = bytes(e.save_state())
        inputs = T.make_inputs(frames, 5)
        runs = []
        for _ in range(rounds + 1):                    # the first round warms up the recompiler
            e.load_state(start)
            runs.append(timed(lambda: e.run(frames, inputs)))
        runs = runs[1:]
        buf, path = bytearray(e.state_size()), "/dev/shm/gh_measure_%d.ghs" % os.getpid()
        st = e.save_state(buf)
        ms = {}
        for name, n, fn in (("save_memory", 25, lambda: e.save_state(buf)), ("load_memory", 25, lambda: e.load_state(st)),
                            ("save_file", 7, lambda: e.save_state_file(path)), ("load_file", 7, lambda: e.load_state_file(path))):
            t = [timed(fn)[0] * 1e3 for _ in range(n)]
            ms[name] = {"median_ms": round(statistics.median(t), 2), "best_ms": round(min(t), 2)}
        size = os.path.getsize(path)
        os.unlink(path)
        return {"cpu_core": cpu, "frames": frames, "rounds": rounds, "fps_clock_best": round(frames / min(w for w, _ in runs), 1),
                "fps_clock_median": round(frames / statistics.median(w for w, _ in runs), 1),
                "fps_per_cpu_second": round(frames / statistics.median(c for _, c in runs), 1),
                "savestate": ms, "state_bytes": len(st), "state_file_bytes": size}
    finally:
        e.close()


def explorer(rom, state):
    """The search loop of ../search: every frame is followed by a snapshot of the game and all its checks."""
    e = E.Emu(rom)
    try:
        import standin
        if state:
            e.load_state_file(state)
        else:
            e.run(60)
            standin.install(e)
        import explore
        from emu_adapter import MupenAdapter
        ex = explore.Explorer(MupenAdapter(e), seed=1)
        ex.seed_current()
        f0 = e.total_frames
        emulating = e.total_seconds
        w, c = timed(lambda: ex.run(25))
        n = e.total_frames - f0
        return {"tries": 25, "frames": n, "fps_clock": round(n / w, 1), "fps_per_cpu_second": round(n / c, 1),
                "share_of_time_spent_emulating": round((e.total_seconds - emulating) / w, 3)}
    finally:
        e.close()


def fleet(rom, n, frames, jobs):
    import fleet as F
    c0 = resource.getrusage(resource.RUSAGE_CHILDREN)
    row = F.bench(rom, [n], frames, jobs, 2)[0]
    c1 = resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu = (c1.ru_utime + c1.ru_stime) - (c0.ru_utime + c0.ru_stime)
    row["cpu_seconds"] = round(cpu, 2)
    row["fps_per_cpu_second"] = round(row["total_frames"] / cpu, 1)
    return row


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom")
    ap.add_argument("--state")
    ap.add_argument("--workers", default="1,2,4")
    ap.add_argument("--json")
    ap.add_argument("--part", help=argparse.SUPPRESS)
    a = ap.parse_args()
    rom = a.rom or os.path.join(E.LIBDIR, "ghtest.z64")
    if a.part:                                         # each part in its own process
        kind, arg = a.part.split(":")
        r = one(rom, int(arg), a.state) if kind == "one" else explorer(rom, a.state)
        print("RESULT " + json.dumps(r))
        return 0

    def part(p):
        cmd = [sys.executable, os.path.abspath(__file__), "--rom", rom, "--part", p] + (["--state", a.state] if a.state else [])
        load = os.getloadavg()[0]
        r = subprocess.run(cmd, capture_output=True, text=True)
        line = [t for t in r.stdout.splitlines() if t.startswith("RESULT ")]
        if not line:
            raise SystemExit("measuring %s failed:\n%s" % (p, r.stderr[-800:]))
        d = json.loads(line[0][7:])
        d["load_average_before"] = round(load, 2)
        return d
    out = {"when": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "rom": os.path.basename(rom), "is_the_game": bool(a.rom),
           "machine": {"cores": os.cpu_count(), "cpu": next((x.split(":", 1)[1].strip() for x in open("/proc/cpuinfo") if x.startswith("model name")), "")},
           "one_emulator": [], "fleet": []}
    names = {2: "recompiler (dynarec)", 1: "cached interpreter", 0: "pure interpreter"}
    for cpu in (2, 1, 0):
        d = part("one:%d" % cpu)
        out["one_emulator"].append(d)
        print("%-22s %6.0f frames per CPU second | on the clock %6.0f best, %6.0f median (load %.1f)" % (
            names[cpu], d["fps_per_cpu_second"], d["fps_clock_best"], d["fps_clock_median"], d["load_average_before"]), flush=True)
    s = out["one_emulator"][0]
    print("savestate %.1f MB: " % (s["state_bytes"] / 1e6) + ", ".join("%s %.1f ms (best %.1f)" % (k.replace("_", " "), v["median_ms"], v["best_ms"])
                                                                       for k, v in s["savestate"].items()))
    try:
        d = out["explorer"] = part("explorer:0")
        print("explorer loop          %6.0f frames per CPU second | on the clock %6.0f; %.0f%% of the time is emulation, the rest checks (load %.1f)" % (
            d["fps_per_cpu_second"], d["fps_clock"], 100 * d["share_of_time_spent_emulating"], d["load_average_before"]), flush=True)
    except SystemExit as ex:                           # (needs the game in normal play)
        print("explorer loop not measured: %s" % str(ex).splitlines()[-1])
    for n in [int(x) for x in a.workers.split(",")]:
        load = os.getloadavg()[0]
        sys.stdout.flush()
        row = fleet(rom, n, 600, 12)
        row["load_average_before"] = round(load, 2)
        out["fleet"].append(row)
        print("fleet of %d             %6.0f frames per CPU second | on the clock %6.0f together (load %.1f)" % (
            n, row["fps_per_cpu_second"], row["fleet_fps"], load), flush=True)
    if a.json:
        with open(a.json, "w") as f:
            json.dump(out, f, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
