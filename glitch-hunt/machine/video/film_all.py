#!/usr/bin/env python3
"""film_all.py [name ...]: film every <name>.ghs + <name>.buttons.json in the runs directory to <name>.mp4, shortest first.
<name>.videoframes.json is used instead of the buttons file where there is one. A name without a state of its own uses the one it
starts with (c148-1-sand: c148-1.ghs). Clips that are newer than their two files are left alone. Captions: captions.json, else the name. $GH_RUNS changes the directory."""
import glob, json, os, shutil, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
RUNS = os.environ.get("GH_RUNS", "/home/user/ext/glitch-hunt-emu/runs")
CAPTIONS = json.load(open(os.path.join(HERE, "captions.json")))
END = ".buttons.json"

todo = []
for f in glob.glob(os.path.join(RUNS, "*" + END)):
    name = own = os.path.basename(f)[:-len(END)]; clip = os.path.join(RUNS, name + ".mp4")
    while "-" in own and not os.path.exists(os.path.join(RUNS, own + ".ghs")): own = own.rsplit("-", 1)[0]
    state = os.path.join(RUNS, own + ".ghs"); full = os.path.join(RUNS, name + ".videoframes.json")
    if os.path.exists(full): f = full
    if sys.argv[1:] and name not in sys.argv[1:] or not os.path.exists(state): continue
    if os.path.exists(clip) and os.path.getmtime(clip) > max(os.path.getmtime(f), os.path.getmtime(state)): continue
    todo.append((sum(r[3] for r in json.load(open(f))) // (3 if f == full else 1), name, state, f, clip))
for n, name, state, f, clip in sorted(todo):
    with tempfile.TemporaryDirectory(dir=RUNS) as t:                  # copies: the files may be made anew meanwhile
        t0 = time.time(); s, b, out = shutil.copy(state, t), shutil.copy(f, t), os.path.join(t, "clip.mp4")
        r = subprocess.run([sys.executable, os.path.join(HERE, "film.py"), s, b, out, "--caption", CAPTIONS.get(name, name)], capture_output=True, text=True)
        print(name, r.returncode, (r.stdout + r.stderr[-600:]).strip().replace(out, clip), flush=True)
        if os.path.exists(out) and r.stdout: os.utime(out, (t0, t0)); os.replace(out, clip)
