#!/usr/bin/env python3
"""From "here is my own ROM file" to running lead tests, in six steps. Start it through run_rom_checks.sh:

    ./run_rom_checks.sh /path/to/your/rom          the real thing
    ./run_rom_checks.sh --homebrew                 rehearsal on the project's own test ROM (no game involved)

options   --state FILE            use this savestate as the starting point instead of playing in from power-on
          --explore-minutes M     how long the explorer may look around at the end (default 2, 0 = not at all)
          --frames N              length of the "does it repeat exactly" test (default 3000)
          --cpu 0|1|2             CPU core: 2 recompiler (default, fastest), 1 cached interpreter, 0 interpreter
          --run-dir DIR           where savestates and results go (default: next to the emulator, outside the repo)

exit code 0 everything ran   3 wrong or unreadable file   4 a file lies inside the repository   5 emulator trouble
          6 did not reach the point where Link can walk   7 the game's memory does not look as expected

The ROM is read where it lies and never copied. Savestates hold game memory, so they are never written into the
repository either. Leads that come out "not confirmed" do not change the exit code: that is a normal answer.
"""
import argparse
import glob
import json
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))                   # .../glitch-hunt
REPO = os.path.realpath(os.path.dirname(PROJECT))
SEARCH = os.path.join(PROJECT, "machine", "search")
LEADS = os.path.join(PROJECT, "leads")
sys.path.insert(0, HERE)
if SEARCH not in sys.path:
    sys.path.insert(1, SEARCH)
import emu as E                             # noqa: E402
import explore                              # noqa: E402
import rom_id                               # noqa: E402
import selfcheck                            # noqa: E402
import test_determinism as T                # noqa: E402
from emu_adapter import MupenAdapter        # noqa: E402
from gameplay import reach_gameplay         # noqa: E402

OK, WRONG_FILE, IN_REPO, EMU_TROUBLE, NO_GAMEPLAY, BAD_MEMORY = 0, 3, 4, 5, 6, 7
NATIVE = ("libmupen64plus.so.2", "libm64host.so", "mupen64plus-rsp-hle.so", "libm64nullvideo.so", "mupen64plus.ini")
# without these the search tools would be reading the wrong places; the other self-checks are allowed to fail
VITAL = ("PlayState found", "Player actor found", "save context holds a loaded file", "controller input sent")
MAX_CELLS = 120                             # the explorer keeps one 17 MB savestate per place it found: about 2 GB


class Stop(Exception):
    def __init__(self, code, text):
        super().__init__(text)
        self.code = code


def say(text=""):
    print("\n".join("   " + t if t else "" for t in str(text).split("\n")), flush=True)


def step(n, title):
    print("\nSTEP %d of 6   %s" % (n, title), flush=True)


def inside_repo(path):
    p = os.path.realpath(path)
    return p == REPO or p.startswith(REPO + os.sep)


# ---------------------------------------------------------------------------------------------------------- 1, 2
def check_file(a, out):
    step(1, "Is this the right game file?")
    if a.homebrew:
        a.rom = os.path.join(E.LIBDIR, "ghtest.z64")
        say("REHEARSAL. This is the project's own tiny test program, not the game: no version check. Everything below\n"
            "that looks like the game is made-up memory (standin.py). It shows that the steps work, nothing more.")
        return
    who = rom_id.identify(a.rom)
    if not who["ok"]:
        raise Stop(WRONG_FILE, rom_id.refusal(who))
    if inside_repo(a.rom):
        raise Stop(IN_REPO, "This is the right game, but the file lies inside the project's repository:\n  %s\n"
                   "Please move it somewhere outside %s first, so that it can never be uploaded by accident." % (who["path"], REPO))
    say("Yes: %s.\nForm: %s. Byte order: %s. md5 %s\nI only read the file where it is. It is not copied or changed."
        % (rom_id.NAME, who["form"], who["order"], who["md5"]))
    out["rom"] = {k: who[k] for k in ("form", "order", "md5", "bytes")}


def check_build(a, out):
    step(2, "Is the emulator built?")
    missing = [f for f in NATIVE if not os.path.isfile(os.path.join(E.LIBDIR, f))]
    if a.homebrew and not os.path.isfile(a.rom):
        missing.append(os.path.basename(a.rom))
    if not missing:
        say("Yes, in %s" % E.LIBDIR)
        return
    say("Not yet (missing: %s). \n"
        "Building it now; that takes a minute or two and needs access to GitHub." % ", ".join(missing))
    log = os.path.join(a.run_dir, "build.log")
    with open(log, "w") as f:
        rc = subprocess.call([os.path.join(HERE, "build.sh")], stdout=f, stderr=subprocess.STDOUT)
    if rc:
        raise Stop(EMU_TROUBLE, "The build failed. The end of its messages (all of them are in %s):\n%s"
                   % (log, "".join(open(log, errors="replace").readlines()[-12:])))
    say("Built.")


# ------------------------------------------------------------------------------------------------------------- 3
def median_ms(times, fn):
    out = []
    for _ in range(times):
        t = time.perf_counter()
        fn()
        out.append((time.perf_counter() - t) * 1e3)
    return statistics.median(out)


def repeats(a, e, frames, state_file, tmp, seed):
    """The same savestate and the same random button presses three times (the third in a new process)."""
    inputs = T.make_inputs(frames, seed, safe=True)
    ipath = os.path.join(tmp, "inputs.bin")
    with open(ipath, "wb") as f:
        f.write(inputs)
    hashes = []
    for _ in range(2):
        e.load_state_file(state_file)
        e.run(frames, inputs)
        hashes.append(e.ram_hash())
    fps, health = e.last_fps, e.health()
    hashes.append(T.spawn(a.rom, a.cpu, frames, ipath, state=state_file, controllers="1000")["ram"])
    return len(set(hashes)) == 1, hashes, fps, health


def check_emulator(a, e, out, tmp):
    step(3, "Does it start, how fast is it, and does it do exactly the same twice?")
    boot = e.save_state()
    e.run(a.frames)
    h, fps_boot = e.health(), e.last_fps
    if h["crashed"]:
        raise Stop(EMU_TROUBLE, "The program crashed while starting: %s\nThis is most likely a fault of the emulator set-up, not of your file."
                   % (MupenAdapter(e).crashed(),))
    say("It starts: %d frames (%.0f seconds of game time) without a crash; it reads the controller %d times and hands over\n"
        "%d pictures to draw." % (a.frames, a.frames / 60, h["polls_last_run"][0], h["display_lists"] or 0))
    buf, path = bytearray(e.state_size()), os.path.join(tmp, "check.ghs")
    st = e.save_state(buf)
    ms = {"memory_save": median_ms(7, lambda: e.save_state(buf)), "memory_load": median_ms(7, lambda: e.load_state(st)),
          "file_save": median_ms(3, lambda: e.save_state_file(path)), "file_load": median_ms(3, lambda: e.load_state_file(path))}
    same, hashes, fps, h = repeats(a, e, a.frames, path, tmp, 4242)
    say("Speed: %.0f frames per second (%.0f times a real console), with random button presses %.0f (%.0f times)."
        % (fps_boot, fps_boot / 60, fps, fps / 60))
    say("Savestates: %.0f MB; in memory %.1f ms to save, %.1f ms to load; as a file %.0f ms and %.0f ms."
        % (len(st) / 1e6, ms["memory_save"], ms["memory_load"], ms["file_save"], ms["file_load"]))
    out["start"] = {"frames": a.frames, "fps_no_input": round(fps_boot, 1), "fps_random_input": round(fps, 1), "state_bytes": len(st),
                    "state_ms": {k: round(v, 2) for k, v in ms.items()}, "repeats_exactly": same, "ram_sha256": hashes,
                    "load_average": round(os.getloadavg()[0], 2)}
    if not same:
        raise Stop(EMU_TROUBLE, "It does NOT repeat exactly: the same savestate and buttons gave different memory:\n  %s\n"
                   "Findings could not be trusted, so I stop here. Try --cpu 1 (slower) and report which one works." % "\n  ".join(hashes))
    say("Same savestate, same %d frames of button presses, three runs (one in a new process): all 8 MB of memory identical." % a.frames)
    e.load_state(boot)


# ------------------------------------------------------------------------------------------------------------- 4
def get_into_game(a, e, ram, out, tmp):
    step(4, "Get to the point where Link can walk")
    path = os.path.join(a.run_dir, "in_game.ghs")
    if a.state:
        if inside_repo(a.state):
            raise Stop(IN_REPO, "The savestate %s lies inside the repository. It contains game memory: please move it out." % a.state)
        try:
            ram.load_state_file(a.state)
        except (E.EmuError, OSError, ValueError) as ex:
            raise Stop(NO_GAMEPLAY, "I could not load the savestate %s: %s" % (a.state, ex))
        say("Using your savestate %s" % a.state)
    if a.homebrew:
        import standin
        e.run(60)
        standin.install(e)
        say("(rehearsal: the made-up game memory is now in place; the way through the real menus is not shown here)")
    elif not a.state:
        say("I watch the game's memory and press what each screen needs: title screen, a new file named \"A\", text boxes.")
    t0, f0 = time.time(), e.total_frames
    ok, info = reach_gameplay(ram, say=lambda s: say(s.strip()))
    took, frames = time.time() - t0, e.total_frames - f0
    out["gameplay"] = {"reached": ok, "info": info, "seconds": round(took, 1), "frames": frames}
    if not ok:
        shot = os.path.join(a.run_dir, "stuck.ghs")
        e.save_state_file(shot)
        raise Stop(NO_GAMEPLAY, "I did not get there: %s.\nThis automatic way in was written without the game to test it on, so it may need a correction.\n"
                   "What helps: replay a movie that gets into the game and keep a savestate from it\n"
                   "  python3 %s/replay.py --rom %s --movie MOVIE --keep FRAME=%s\n"
                   "and run this command again with --state %s. The moment I stopped at is in %s."
                   % (info, HERE, a.rom, path, path, shot))
    e.save_state_file(path)
    a.in_game = path
    say("There: %s (%d frames in %.0f seconds)." % (info, frames, took))
    say("Saved as the starting point for hunts: %s" % path)
    same, hashes, fps, h = repeats(a, e, 600, path, tmp, 99)
    out["gameplay"].update(state=path, fps_random_input=round(fps, 1), repeats_exactly=same, ram_sha256=hashes)
    if not same:
        raise Stop(EMU_TROUBLE, "From here the emulator does NOT repeat exactly, so findings could not be trusted:\n  %s" % "\n  ".join(hashes))
    say("From here too, 600 frames of button presses give identical memory three times, at %.0f frames per second." % fps)
    e.load_state_file(path)


# ------------------------------------------------------------------------------------------------------------- 5
def check_memory(a, e, ram, out):
    step(5, "Is the game's memory laid out the way the search tools expect? (machine/search/selfcheck.py)")
    rows = selfcheck.selfcheck(ram)
    e.load_state_file(a.in_game)
    good = sum(r["ok"] for r in rows)
    for r in rows:
        say("%s  %s: %s" % ("ok  " if r["ok"] else "FAIL", r["check"], r["detail"]))
    out["selfcheck"] = {"passed": good, "of": len(rows), "failed": [r for r in rows if not r["ok"]]}
    vital = [r["check"] for r in rows if not r["ok"] and r["check"].startswith(VITAL)]
    if vital:
        raise Stop(BAD_MEMORY, "%d of %d passed, but without these the leads cannot be tested: %s." % (good, len(rows), "; ".join(vital)))
    say("%d of %d passed.%s" % (good, len(rows), "" if good == len(rows) else
                                " The failed ones do not stop the lead tests, but findings that rest on them must be doubted."))


# ------------------------------------------------------------------------------------------------------------- 6
def read_leads(files):
    """[(name, lead or None, why it cannot run yet)] from lead files; a file holds one lead or a list of them."""
    out = []
    for path in files:
        short = os.path.splitext(os.path.basename(path))[0]
        try:
            with open(path) as f:
                data = json.load(f)
        except (OSError, ValueError) as ex:
            out.append((short, None, "the file cannot be read: %s" % ex))
            continue
        items = data if isinstance(data, list) else [data]
        if not items:
            out.append((short, None, "nothing in it yet"))
        for i, lead in enumerate(items):
            name = short + ("" if len(items) == 1 else "[%d]" % i)
            why = why_not_runnable(lead, path)
            if why is None:
                lead = dict(lead, name="%s: %s" % (name, lead["name"]) if lead.get("name") else name)
                if lead.get("start_state"):
                    lead["start_state"] = os.path.join(os.path.dirname(path), lead["start_state"])
            out.append((name, None if why else lead, why))
    return out


def why_not_runnable(lead, path):
    """None if explore.confirm_lead can run it, else what it still lacks, in words."""
    if not isinstance(lead, dict):
        return "not a lead"
    rows, goal, want, need = lead.get("inputs"), lead.get("goal"), lead.get("confirm"), []
    state = lead.get("start_state")
    if state and not os.path.isfile(os.path.join(os.path.dirname(path), state)):
        need.append("the savestate %s, which is not there" % state)
    elif not state and lead.get("start"):
        need.append("a savestate at its starting place")
    # rows written as {"frames": 160, ...} are not converted: such plans count game updates (20 per second), while
    # a runnable script counts video frames (60 per second), and only the author knows which was meant
    if not (rows and isinstance(rows, list) and all(isinstance(r, list) and 3 <= len(r) <= 4 for r in rows)) and not isinstance(goal, dict):
        need.append("an exact button script")
    if not (isinstance(want, list) and want and all(isinstance(c, dict) and ("field" in c or "oracle" in c) for c in want)):
        need.append("machine-readable conditions")
    if not need:
        return None
    return "needs " + (", ".join(need[:-1]) + " and " + need[-1] if len(need) > 1 else need[0])


def run_leads(a, e, ram, out):
    step(6, "Try the written leads, then let the explorer look around")
    files = sorted(glob.glob(os.path.join(LEADS, "*.json")))
    leads = read_leads(files)
    if a.homebrew:                          # leads are about the real game; run the one made for the pretend memory
        leads = [(n, None, w or "is about the real game, not run in a rehearsal") for n, _, w in leads]
        leads += read_leads([os.path.join(SEARCH, "tests", "example_lead.json")])
    results = []
    for name, lead, why in leads:
        if lead is None:
            continue
        e.load_state_file(a.in_game)
        t = time.time()
        try:
            res = explore.confirm_lead(ram, lead, state_loader=ram.load_state_file, seed=0)
            if res.get("confirmed") and res.get("inputs_rle"):              # found by searching: does it happen again?
                e.load_state_file(a.in_game)
                again = {k: v for k, v in lead.items() if k != "goal"}
                res["repeated"] = explore.confirm_lead(ram, dict(again, inputs=res["inputs_rle"]), state_loader=ram.load_state_file).get("confirmed")
        except Exception as ex:             # one bad lead must not end the run
            res = {"name": name, "confirmed": False, "error": "%s: %s" % (type(ex).__name__, ex)}
        results.append(res)
        word = "CONFIRMED" if res.get("confirmed") else "could not run" if res.get("error") else "not confirmed"
        say("%-13s  %s (%.1f s)%s" % (word, lead["name"], time.time() - t, "  " + res["error"] if res.get("error") else
            "  but it did NOT happen again when repeated" if res.get("repeated") is False else ""))
        for c in res.get("conditions", []):
            say("                 %s" % ", ".join("%s %s" % (k, c[k]) for k in c))
    waiting = [(n, w) for n, lead, w in leads if lead is None]
    if waiting:
        say("%d not runnable by machine%s:" % (len(waiting), " here" if a.homebrew else " yet"))
        groups = {}                         # one line per file and reason, not one per entry
        for n, w in waiting:
            groups.setdefault((n.split("[")[0], w), []).append(n)
        for (n, w), entries in groups.items():
            say("  %-24s %s%s" % (n, w, " (%d entries)" % len(entries) if len(entries) > 1 else ""))
    if not results:
        say("No lead could be run by machine. That is not an error: the plans above are written for people, and someone\n"
            "with the game running has to turn each into a runnable lead first (README.md, \"Runnable leads\").")
    out["leads"] = {"run": len(results), "confirmed": [r["name"] for r in results if r.get("confirmed")],
                    "waiting": [{"lead": n, "why": w} for n, w in waiting]}
    with open(os.path.join(a.run_dir, "leads.json"), "w") as f:
        json.dump(results, f, indent=1, default=str)

    if a.explore_minutes > 0:
        e.load_state_file(a.in_game)
        ex = explore.Explorer(ram, seed=0)
        ex.seed_current()
        say("Explorer: random play from the starting point for %g minutes ..." % a.explore_minutes)
        end, t, f0 = time.time() + a.explore_minutes * 60, time.time(), e.total_frames
        rep = ex.run(10 ** 9, stop=lambda x: time.time() > end or len(x.archive) >= MAX_CELLS)
        took = time.time() - t
        path = os.path.join(a.run_dir, "explore.json")
        with open(path, "w") as f:
            json.dump(rep, f, indent=1, default=str)
        say("%d tries, %d frames (%.0f per second including the checks after each frame), %d different places, %d findings"
            % (rep["iterations"], rep["frames_run"], (e.total_frames - f0) / took, rep["cells"], len(rep["findings"])))
        if rep["cells"] >= MAX_CELLS:
            say("(stopped early: it keeps a savestate for every place, and %d of them fill about 2 GB)" % MAX_CELLS)
        for g in rep["findings"][:10]:
            say("  [severity %s] %s: %s" % (g["hit"]["severity"], g["hit"]["oracle"], g["hit"]["summary"]))
        say("Findings are things to look at, not proven glitches. With their button scripts: %s" % path)
        out["explorer"] = {"tries": rep["iterations"], "frames": rep["frames_run"], "places": rep["cells"], "findings": len(rep["findings"]),
                           "seconds": round(took, 1), "file": path}


# ----------------------------------------------------------------------------------------------------------- main
def summary(a, out):
    s, g, m, l, x = (out.get(k) or {} for k in ("start", "gameplay", "selfcheck", "leads", "explorer"))
    print("\nRESULT%s" % ("   (REHEARSAL on the homebrew test ROM: says nothing about the game)" if a.homebrew else ""))
    rows = [("right file", "test ROM" if a.homebrew else out.get("rom") and "yes")]
    rows += [("starts and repeats exactly", s and "%s, %.0f frames per second" % ("yes" if s["repeats_exactly"] else "NO", s["fps_random_input"])),
             ("Link can walk", g and ("yes, %.0f frames per second there" % g["fps_random_input"] if g.get("fps_random_input") else
                                      "yes" if g["reached"] else "no")),
             ("memory as expected", m and "%d of %d checks" % (m["passed"], m["of"])),
             ("leads", l and "%d run, %d confirmed, %d waiting for a button script" % (l["run"], len(l["confirmed"]), len(l["waiting"]))),
             ("explorer", x and "%d tries, %d findings to look at" % (x["tries"], x["findings"]) or
              (l and a.explore_minutes <= 0 and "skipped, as asked"))]
    for k, v in rows:
        say("%-28s %s" % (k, v or "not reached"))
    path = os.path.join(a.run_dir, "report.json")
    with open(path, "w") as f:
        json.dump(out, f, indent=1, default=str)
    say("numbers: %s" % path)
    if out.get("exit_code") == OK and not a.homebrew:
        say("\nTo go on from the same starting point:\n"
            "  python3 %s/hunt.py --rom %s --state %s explore --iterations 2000 --out FILE\n"
            "  python3 %s/hunt.py --rom %s --state %s lead LEAD.json\n"
            "How fast several emulators are together:  python3 %s/fleet.py --rom %s --bench --workers 1,2,4 --frames 600"
            % (SEARCH, a.rom, a.in_game, SEARCH, a.rom, a.in_game, HERE, a.rom))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("rom", nargs="?")
    ap.add_argument("--homebrew", action="store_true")
    ap.add_argument("--state")
    ap.add_argument("--explore-minutes", type=float)
    ap.add_argument("--frames", type=int, default=3000)
    ap.add_argument("--cpu", type=int, default=E.CPU_DYNAREC, choices=(0, 1, 2))
    ap.add_argument("--run-dir", default=os.environ.get("GH_RUN_DIR"))
    a = ap.parse_args(argv)
    if not a.rom and not a.homebrew:
        print(__doc__)
        return 2
    if a.explore_minutes is None:
        a.explore_minutes = 0.1 if a.homebrew else 2.0
    a.run_dir = a.run_dir or os.path.join(E.LIBDIR, "runs", "homebrew" if a.homebrew else "game")
    if inside_repo(a.run_dir):
        print("Results include savestates with game memory, so --run-dir must be outside %s." % REPO)
        return IN_REPO
    out = {"when": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "homebrew_rehearsal": a.homebrew, "cpu": a.cpu, "exit_code": None}
    e, tmp = None, tempfile.mkdtemp(prefix="ghcheck_")
    try:
        check_file(a, out)
        os.makedirs(a.run_dir, exist_ok=True)
        check_build(a, out)
        e = E.Emu(a.rom, cpu=a.cpu)
        ram = MupenAdapter(e)
        check_emulator(a, e, out, tmp)
        get_into_game(a, e, ram, out, tmp)
        check_memory(a, e, ram, out)
        run_leads(a, e, ram, out)
        out["exit_code"] = OK
    except Stop as ex:
        out["exit_code"], out["stopped"] = ex.code, str(ex)
        say(ex)
    except E.EmuError as ex:
        out["exit_code"], out["stopped"] = EMU_TROUBLE, str(ex)
        say("The emulator stopped: %s\nThe file may be fine; this points to the emulator. Please pass this message on." % ex)
    finally:
        if e is not None:
            e.close()
        shutil.rmtree(tmp, ignore_errors=True)
    if out["exit_code"] not in (WRONG_FILE, IN_REPO):
        summary(a, out)
    return out["exit_code"]


if __name__ == "__main__":
    sys.exit(main())
