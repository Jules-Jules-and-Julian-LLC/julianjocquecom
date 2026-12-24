#!/usr/bin/env python3
"""Fleet runner: N worker processes, each owning one headless emulator, fed from a job queue.

    from fleet import Fleet
    with Fleet(rom_path, workers=4) as f:
        f.put_state("base", state_bytes)                   # shared with every worker via /dev/shm
        ids = [f.submit(state="base", inputs=inp, frames=600, ranges=[(0x801EF670, 0x100)])
               for inp in candidate_inputs]
        for res in f.results(len(ids)):                    # completion order
            ...
        ordered = f.map(list_of_job_dicts)                 # or: submit many, get them back in order

A job:
    state       key given to put_state() / save_as, or "power_on" (machine right after boot), or None
                (= continue from wherever this worker's emulator is; only sensible with workers=1)
    inputs      None, or packed uint32[n][4] bytes, or a list accepted by Emu.run()
    frames      how many video frames to run
    ranges      [(n64_address, length), ...] RAM to return afterwards (big-endian bytes)
    per_poll    inputs are per controller poll (.m64 semantics) instead of per frame
    ram_hash    also return SHA-256 of all RDRAM
    save_as     store the end state under this key so later jobs can start from it
    checkpoints [frame, ...] also return the ranges at these frame counts (ascending, < frames)
A result: dict(id, worker, ok, frames, seconds, ranges, health, crashed, [ram_hash], [checkpoints], [error]).

`python3 fleet.py --bench` measures total frames per second for 1..N workers.
"""
import argparse
import collections
import multiprocessing as mp
import os
import shutil
import sys
import tempfile
import time
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

STATE_CACHE = 4          # savestates (17 MB each) a worker keeps in memory


def _worker(idx, rom, opts, shm_dir, jobs, results):
    import emu as E
    try:
        e = E.Emu(rom, **opts)
    except Exception as ex:                      # noqa: BLE001
        results.put({"ready": False, "worker": idx, "error": "%s: %s" % (type(ex).__name__, ex)})
        return
    cache = collections.OrderedDict()
    cache_mtime = {}
    power_on = bytes(e.save_state())
    results.put({"ready": True, "worker": idx, "rom_name": e.rom_name, "rom_sha1": e.rom_sha1,
                 "state_size": e.state_size(), "pid": os.getpid()})

    def get_state(key):
        if key == "power_on":
            return power_on
        path = os.path.join(shm_dir, key + ".ghs")
        mt = os.stat(path).st_mtime_ns
        if key in cache and cache_mtime.get(key) == mt:
            cache.move_to_end(key)
            return cache[key]
        with open(path, "rb") as fh:
            data = bytearray(fh.read())
        cache[key] = data
        cache_mtime[key] = mt
        while len(cache) > STATE_CACHE:
            old, _ = cache.popitem(last=False)
            cache_mtime.pop(old, None)
        return data

    while True:
        job = jobs.get()
        if job is None:
            break
        res = {"id": job.get("id"), "worker": idx, "ok": False}
        fatal = False
        t0 = time.perf_counter()
        try:
            if job.get("state") is not None:
                e.load_state(get_state(job["state"]))
            elif job.get("state_bytes") is not None:
                e.load_state(job["state_bytes"])
            else:
                e.reset_exceptions()
            frames = int(job.get("frames", 0))
            inputs = job.get("inputs")
            ranges = job.get("ranges") or []
            per_poll = bool(job.get("per_poll"))
            done = 0
            cps = []
            for cp in list(job.get("checkpoints") or []) + [frames]:
                k = cp - done
                if k > 0:
                    chunk = inputs
                    if isinstance(inputs, (bytes, bytearray)) and not per_poll:
                        chunk = inputs[done * 16:(done + k) * 16] or inputs[-16:]
                    elif inputs is not None and not per_poll and not isinstance(inputs, (bytes, bytearray)):
                        chunk = inputs[done:done + k] or inputs[-1:]
                    done += e.run(k, chunk, per_poll=per_poll)
                if cp != frames:
                    cps.append(e.read_ranges(ranges))
            res["frames"] = done
            res["ranges"] = e.read_ranges(ranges)
            if cps:
                res["checkpoints"] = cps
            h = e.health()
            res["health"] = h
            res["crashed"] = h["crashed"]
            if job.get("ram_hash"):
                res["ram_hash"] = e.ram_hash()
            if job.get("save_as"):
                tmp = os.path.join(shm_dir, ".%s.%d.tmp" % (job["save_as"], idx))
                with open(tmp, "wb") as fh:
                    fh.write(e.save_state())
                os.replace(tmp, os.path.join(shm_dir, job["save_as"] + ".ghs"))
            res["ok"] = True
        except E.EmuCrash as ex:                 # the emulator itself died or stalled: this process is done
            res["error"] = "EmuCrash: %s" % ex
            fatal = True
        except Exception as ex:                  # noqa: BLE001
            res["error"] = "%s: %s\n%s" % (type(ex).__name__, ex, traceback.format_exc(limit=4))
        res["seconds"] = time.perf_counter() - t0
        results.put(res)
        if fatal:
            os._exit(3)
    try:
        e.close()
    except Exception:                            # noqa: BLE001
        pass


class Fleet:
    def __init__(self, rom, workers=2, start_timeout=120, **emu_opts):
        """emu_opts go to emu.Emu (cpu=..., controllers=..., count_per_op=...)."""
        self.rom = os.path.abspath(rom)
        self.opts = emu_opts
        self.ctx = mp.get_context("spawn")
        self.jobs = self.ctx.Queue()
        self.res = self.ctx.Queue()
        self.shm_dir = tempfile.mkdtemp(prefix="ghfleet_", dir="/dev/shm" if os.path.isdir("/dev/shm") else None)
        self.procs = {}
        self.info = {}
        self._next_id = 0
        self._pending = 0
        self.restarts = 0
        for i in range(workers):
            self._spawn(i)
        deadline = time.time() + start_timeout
        ready = 0
        while ready < workers:
            msg = self.res.get(timeout=max(1.0, deadline - time.time()))
            if not msg.get("ready"):
                self.close()
                raise RuntimeError("worker %s failed to start: %s" % (msg.get("worker"), msg.get("error")))
            self.info[msg["worker"]] = msg
            ready += 1

    def _spawn(self, i):
        p = self.ctx.Process(target=_worker, args=(i, self.rom, self.opts, self.shm_dir, self.jobs, self.res),
                             daemon=True)
        p.start()
        self.procs[i] = p

    @property
    def workers(self):
        return len(self.procs)

    def put_state(self, key, state):
        """Make a savestate (bytes from Emu.save_state()) available to all workers under `key`."""
        tmp = os.path.join(self.shm_dir, ".%s.parent.tmp" % key)
        with open(tmp, "wb") as fh:
            fh.write(state)
        os.replace(tmp, os.path.join(self.shm_dir, key + ".ghs"))

    def get_state(self, key):
        with open(os.path.join(self.shm_dir, key + ".ghs"), "rb") as fh:
            return bytearray(fh.read())

    def drop_state(self, key):
        try:
            os.unlink(os.path.join(self.shm_dir, key + ".ghs"))
        except OSError:
            pass

    def submit(self, **job):
        job.setdefault("id", self._next_id)
        self._next_id += 1
        self._pending += 1
        self.jobs.put(job)
        return job["id"]

    def results(self, n=None, timeout=600):
        """Yield n results (default: everything submitted so far) in completion order.
        A worker whose emulator died is replaced; its job comes back with ok=False."""
        n = self._pending if n is None else n
        got = 0
        while got < n:
            try:
                msg = self.res.get(timeout=5)
            except Exception:                    # queue.Empty
                timeout -= 5
                dead = [i for i, p in self.procs.items() if not p.is_alive()]
                for i in dead:
                    self.restarts += 1
                    self._spawn(i)
                if timeout <= 0:
                    raise TimeoutError("fleet: no result within the timeout")
                continue
            if "ready" in msg:                   # a replacement worker came up
                self.info[msg["worker"]] = msg
                continue
            if not msg.get("ok") and str(msg.get("error", "")).startswith("EmuCrash"):
                i = msg["worker"]
                self.procs[i].join(5)
                self.restarts += 1
                self._spawn(i)
            self._pending -= 1
            got += 1
            yield msg

    def map(self, jobs, timeout=600):
        """Run a list of job dicts, return results in the same order."""
        ids = [self.submit(**j) for j in jobs]
        by_id = {r["id"]: r for r in self.results(len(ids), timeout=timeout)}
        return [by_id[i] for i in ids]

    def close(self):
        for _ in self.procs:
            self.jobs.put(None)
        for p in self.procs.values():
            p.join(10)
            if p.is_alive():
                p.terminate()
        self.procs = {}
        shutil.rmtree(self.shm_dir, ignore_errors=True)

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()


def bench(rom, worker_counts, frames, jobs_per_worker, cpu):
    """Total emulated frames per wall-clock second, including savestate load and result transfer."""
    import emu as E
    import test_determinism as T
    out = []
    for n in worker_counts:
        with Fleet(rom, workers=n, cpu=cpu, controllers=(1, 1, 1, 1)) as f:
            # a common starting state: 120 frames after power-on, made by one worker
            f.map([dict(state="power_on", frames=120, save_as="base")])
            njobs = n * jobs_per_worker
            jobs = [dict(state="base", inputs=T.make_inputs(frames, 1000 + j), frames=frames,
                         ranges=[(0x80200000, 0x40)], ram_hash=(j < 2 * n)) for j in range(njobs)]
            # identical jobs 0 and n must agree whichever worker runs them
            jobs[n]["inputs"] = jobs[0]["inputs"]
            t0 = time.perf_counter()
            res = f.map(jobs)
            dt = time.perf_counter() - t0
            ok = all(r["ok"] for r in res)
            total = sum(r.get("frames", 0) for r in res)
            busy = sum(r["seconds"] for r in res)
            agree = res[0].get("ram_hash") == res[n].get("ram_hash") and res[0].get("ram_hash") is not None
            row = {"workers": n, "jobs": njobs, "frames_per_job": frames, "total_frames": total,
                   "wall_seconds": round(dt, 3), "fleet_fps": round(total / dt, 1),
                   "per_worker_fps": round(total / busy, 1) if busy else 0.0, "all_ok": ok,
                   "same_job_same_hash_across_workers": agree,
                   "workers_used": len(set(r["worker"] for r in res)), "cpu": cpu,
                   "rom": os.path.basename(rom)}
            out.append(row)
            print(row, flush=True)
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom")
    ap.add_argument("--bench", action="store_true")
    ap.add_argument("--workers", default="1,2,4")
    ap.add_argument("--frames", type=int, default=600)
    ap.add_argument("--jobs-per-worker", type=int, default=12)
    ap.add_argument("--cpu", type=int, default=2)
    ap.add_argument("--json")
    a = ap.parse_args()
    import emu as E
    rom = a.rom
    if not rom:
        rom = os.path.join(E.LIBDIR, "ghtest.z64")
        if not os.path.isfile(rom):
            rom = E.find_test_rom()
        print("no --rom given: PLUMBING TEST on", rom)
    rows = bench(rom, [int(x) for x in a.workers.split(",")], a.frames, a.jobs_per_worker, a.cpu)
    if a.json:
        import json
        json.dump(rows, open(a.json, "w"), indent=1)
