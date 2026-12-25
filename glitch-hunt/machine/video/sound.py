#!/usr/bin/env python3
"""sound.py: the game's own sound for the film of youtube.py.      python3 sound.py

Every film is one deterministic run, so its sound can be had by playing the same presses again, without graphics, with an audio
plugin that keeps the samples (m64wavaudio.c). Two proofs that it is the same run: memory at the end equals a run without the
plugin (which film.py compared with the filmed one), and from savestates along the run the film's own pictures are drawn again.
Then the parts at normal speed get their sound; paused, slow and fast parts stay silent. Picture: copied, not encoded again.

  python3 sound.py                  record what is missing, mix, write $GH_YOUTUBE/mm-glitches-sound.mp4 (mm-glitches.mp4 is only read)
  python3 sound.py --record FILM    one film: $GH_YOUTUBE/sound/FILM.npz and .json with the proofs
$GH_SLOT: a command put before every emulator run (to wait for a free slot). Recorded sound never goes into the repository.
A film's savestate and presses are looked for in $GH_YOUTUBE/sources first, then in $GH_RUNS."""
import ctypes, json, os, shlex, subprocess, sys, tempfile

import numpy as np

import film

HERE = film.HERE
OUT = os.environ.get("GH_YOUTUBE", "/home/user/ext/glitch-hunt-emu/youtube")
RUNS = os.environ.get("GH_RUNS", "/home/user/ext/glitch-hunt-emu/runs")
KEPT, SRC, PLUGIN = OUT + "/sound", OUT + "/sources", OUT + "/sound/m64wavaudio.so"
API = os.path.join(os.environ.get("EXT", "/home/user/ext"), "mupen64plus-core/src/api")
SLOT = shlex.split(os.environ.get("GH_SLOT", ""))


def out_of(*cmd): return subprocess.run([*map(str, cmd)], check=True, capture_output=True, text=True).stdout


def frames_of(path): return int(out_of("ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "stream=nb_frames", "-of", "csv=p=0", path).strip().strip(","))


# ---- playing a film's presses again
def source(name):
    """Savestate, rows, and whether the rows count video frames."""
    own = name; there = lambda f: next((p for p in (f"{SRC}/{f}", f"{RUNS}/{f}") if os.path.exists(p)), None)
    while "-" in own and not there(own + ".ghs"): own = own.rsplit("-", 1)[0]
    rows = there(name + ".videoframes.json") or there(name + ".buttons.json")
    if not rows or not there(own + ".ghs"): raise SystemExit(f"{name}: no savestate or presses")
    return there(own + ".ghs"), film.rows_of(rows), rows.endswith(".videoframes.json")


def steps(rows, by_frame):
    for b, x, y, n in rows:
        if b == "RESET": yield b, 0, 0
        else:
            for _ in range(n): yield b, x, y
    while True: yield "", 0, 0


def replay(L, rows, by_frame, total, each_frame=lambda n: None, each_step=lambda i, n: None, skip=0, done=0):
    """Play until the film's last frame; gives back Link's place after every step. Frames are counted like the film's pictures."""
    from lab import Pad
    run, n, way = L.emu.run, [done], []
    def one(frames, inputs=None, **k):
        if frames != 1: raise SystemExit("sound: one video frame at a time, please")
        each_frame(n[0]); r = run(frames, inputs, **k); n[0] += 1; return r
    L.emu.run = one
    for i, (b, x, y) in enumerate(steps(rows, by_frame)):
        if i < skip: continue
        if n[0] >= total: break
        each_step(i, n[0])
        if b == "RESET": L.emu.reset(); continue
        if by_frame: L.ram.step(Pad.of(b, x, y), 1)
        else: L.play(b, 1, x, y)
        try: way.append([L.g("play.sceneId"), [str(round(v, 3)) for v in L.g("player.actor.world.pos")], n[0]])
        except Exception: way.append([None, None, n[0]])
    L.emu.run = run; return way


def build():
    os.makedirs(KEPT, exist_ok=True); c = HERE + "/m64wavaudio.c"
    if not os.path.exists(PLUGIN) or os.path.getmtime(PLUGIN) < os.path.getmtime(c):
        subprocess.run(["gcc", "-O2", "-Wall", "-shared", "-fPIC", "-fvisibility=hidden", "-DM64P_PLUGIN_PROTOTYPES", "-w", "-I", API, c, "-o", PLUGIN + ".new"], check=True); os.replace(PLUGIN + ".new", PLUGIN)


def listen():
    """From now on every Emu gets the plugin that keeps the sound (the core attaches audio before the controllers)."""
    sys.path.insert(0, os.path.join(HERE, "../emu")); import emu
    A = ctypes.CDLL(PLUGIN); old = emu.Emu._check
    def check(self, rc, what):
        old(self, rc, what)
        if what == "rsp PluginStartup": old(self, self.core.CoreAttachPlugin(3, ctypes.c_void_p(A._handle)), "attach audio")
    emu.Emu._check = check
    A.HsSoundChunks.restype = ctypes.c_size_t; return A


def on_timeline(chunks, pcm, total):
    """Samples were played just before the frame in which they came in; that fixes their place to a fraction of a frame.
    A stretch without a gap is laid down in one piece, evenly fitted to the frames (the sound chip runs up to 0.03 % off the picture);
    a new one starts where the chip had nothing to play (reset, some loading) or its rate changed. Also: the worst misfit in ms."""
    rate = int(np.bincount(chunks[:, 2]).argmax()); wav = np.zeros((round(total / 60 * rate) + rate, 2), np.int16); at = i = 0; info = []
    while i < len(chunks):
        end, j, t = 0.0, i, []
        while j < len(chunks) and chunks[j, 2] == chunks[i, 2]:
            f, p, r = chunks[j]; e = end + p / r; early, late = f / 60 - e, (f + 1) / 60 - e          # the stretch began between these two
            if t and early > min(q[2] for q in t[-60:]) + .0015: break
            t.append((e, early, late)); end = e; j += 1
        r = int(chunks[i, 2]); n = int(chunks[i:j, 1].sum()); cut = pcm[at:at + n]; at += n; t = np.array(t); slope = 0.0
        if end > 5:                                                       # one straight line through the middle of all windows
            k = np.arange(0, len(t), 60); mids = [((t[a:a + 60, 1].max() + t[a:a + 60, 2].min()) / 2, t[a:a + 60, 0].mean()) for a in k]; slope, start = np.polyfit([m[1] for m in mids], [m[0] for m in mids], 1)
        else: start = (t[:, 1].max() + t[:, 2].min()) / 2
        line = start + slope * t[:, 0]; miss = max(0, (t[:, 1] - line).max(), (line - t[:, 2]).max())
        m = round(n / r * rate * (1 + slope))
        if m != n: x = np.linspace(0, n - 1, max(m, 1)); cut = np.stack([np.interp(x, np.arange(n), cut[:, c]) for c in (0, 1)], 1).astype(np.int16)
        s = round(start * rate); cut = cut[max(0, -s):]; s = max(0, s); cut = cut[:max(0, len(wav) - s)]; wav[s:s + len(cut)] = cut
        info.append(dict(start=round(start, 4), seconds=round(end, 3), rate=r, off_percent=round(slope * 100, 4), misfit_ms=round(miss * 1000, 2))); i = j
    return wav, rate, info


def record(name):
    state, rows, by_frame = source(name); clip = f"{RUNS}/{name}.mp4"; total = frames_of(clip)
    A = listen(); L = film.lab(film.NORMAL, state); marks = {round(total * q) for q in (.15, .4, .65, .85)} | {total - 40}; saved = []
    marks = sorted(m for m in marks if 0 < m < total - 30) or [1]
    with tempfile.TemporaryDirectory(dir=KEPT) as t:
        def mark(i, n):
            if marks and n >= marks[0]: marks.pop(0); L.save_file(f"{t}/{i}.ghs"); saved.append([i, n])
        A.HsSoundStart(); way = replay(L, rows, by_frame, total, lambda n: A.HsSoundFrame(n), mark); ram = L.emu.ram_fingerprint()
        c, p = ctypes.c_void_p(), ctypes.c_void_p(); k = A.HsSoundChunks(ctypes.byref(c), ctypes.byref(p))
        chunks = np.frombuffer(ctypes.string_at(c, k * 12), np.uint32).reshape(-1, 3).astype(np.int64); pcm = np.frombuffer(ctypes.string_at(p, int(chunks[:, 1].sum()) * 4), np.int16).reshape(-1, 2)
        try: where = L.where(); ends = dict(scene=where["scene"], pos=where["pos"])
        except Exception: ends = "not in the game"
        L.emu.close(); info = on_timeline(chunks, pcm, total)[2]
        json.dump(saved, open(t + "/marks.json", "w")); me = [sys.executable, os.path.abspath(__file__)]
        subprocess.run([*me, "--plain", name, t + "/plain.json"], check=True); subprocess.run([*me, "--pictures", name, t], check=True)
        plain_way, plain_ram = json.load(open(t + "/plain.json")); pics = json.load(open(t + "/pictures.json"))
    say = dict(film=name, frames=way[-1][2], film_frames=total, ends=ends, same_way_without_plugin=json.loads(json.dumps(way)) == plain_way, same_memory_without_plugin=ram == plain_ram, pictures=pics, sound=info)
    np.savez(f"{KEPT}/{name}.npz", chunks=chunks, pcm=pcm, total=total)
    json.dump(say, open(f"{KEPT}/{name}.json", "w"), indent=1); print(json.dumps(say), flush=True)


def plain(name, out):
    state, rows, by_frame = source(name); L = film.lab(film.NORMAL, state)
    way = replay(L, rows, by_frame, frames_of(f"{RUNS}/{name}.mp4")); json.dump([way, L.emu.ram_fingerprint()], open(out, "w")); L.emu.close()


def pictures(name, t):
    """From each savestate of the replay draw half a second and look for it in the film: how far off the best match is, and how good."""
    state, rows, by_frame = source(name); clip = f"{RUNS}/{name}.mp4"; total = frames_of(clip); res = []; W, H = 312, 234
    L = film.lab(film.VIDEO, state); v = L.emu.video; buf = ctypes.create_string_buffer(640 * 625 * 4); w, h = ctypes.c_int(), ctypes.c_int()
    marks = json.load(open(t + "/marks.json")); todo = [(i, n, n) for i, n in marks]
    if not os.path.exists(t + "/0.ghs"): os.symlink(state, t + "/0.ghs")
    while todo:
        i, n, look = todo.pop(0); L.ram.load_state_file(f"{t}/{i}.ghs"); got = {}; run = L.emu.run      # draw from frame n on, compare from "look" on
        def keep(frames, inputs=None, **k):
            r = run(frames, inputs, **k); at = n + keep.n; keep.n += 1
            if keep.n > 12 and at > look and v.HsFilmPicture(buf, len(buf), ctypes.byref(w), ctypes.byref(h)):
                pic = np.frombuffer(buf.raw[:w.value * h.value * 4], np.uint8).reshape(h.value, w.value, 4)[:, :, :3].astype(float)
                ys = ((np.arange(H) + .5) * h.value / 240 + 2 * h.value / 240).astype(int); xs = ((np.arange(W) + .5) * w.value / 320 + 4 * w.value / 320).astype(int)
                got[at] = pic[ys][:, xs] @ (.299, .587, .114)
            return r
        keep.n = 0; L.emu.run = keep; replay(L, rows, by_frame, min(total, look + 36), skip=i, done=n); L.emu.run = run
        if not got: continue
        a, b = max(0, min(got) - 8), min(total, max(got) + 9)
        raw = subprocess.run(["ffmpeg", "-v", "error", "-ss", f"{max(0, a / 60 - .001):.4f}", "-i", clip, "-frames:v", str(b - a), "-vf", f"crop={film.W}:{film.H}:0:0,scale={W}:{H}:flags=area,format=gray", "-f", "rawvideo", "-"], capture_output=True, check=True).stdout
        seen = np.frombuffer(raw, np.uint8).reshape(-1, H, W).astype(float)
        err = {}
        for d in range(-8, 9):
            q = [np.abs(p - seen[k + d - a]).mean() for k, p in got.items() if 0 <= k + d - a < len(seen)]
            if len(q) >= len(got) // 2: err[d] = float(np.mean(q))
        best = min(err, key=err.get)
        before = [m for m in [[0, 0]] + marks if m[1] < n]
        if (err[best] > 3 or err[0] - err[best] > .05) and n == look and before: todo.insert(0, (*before[-1], look)); continue      # a still picture kept behind a menu is missing after a load: draw from the savestate before
        res.append(dict(second=round(look / 60, 1), best_offset_frames=best, difference=round(err[best], 2), at_zero=round(err[0], 2), farthest=round(max(err.values()), 2)))
    json.dump(res, open(t + "/pictures.json", "w")); L.emu.close()


# ---- the mix
RATE, IN, TAIL, LUFS, PEAK, MOST = 48000, .08, .35, -17.0, -2.0, 14.0      # fade in and ringing out (seconds), loudness of every clip, highest peak (dBTP), most gain (dB)
LATER = 1       # video frames. The game starts a sound up to 35 ms before the picture it belongs to is drawn (menus: 0 to 10 ms); one frame later puts all within about 20 ms, menus a little late, blows a little early


def ffpipe(data, *args, channels=2):
    """48 kHz float sound through ffmpeg, in and out as arrays."""
    r = subprocess.run(["ffmpeg", "-v", "error", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-", *map(str, args), "-f", "f32le", "-ac", "2", "-"], input=data.astype(np.float32).tobytes(), capture_output=True, check=True)
    return np.frombuffer(r.stdout, np.float32).reshape(-1, 2)


def loudness(data=None, path=None):
    """Integrated loudness (LUFS) and true peak (dBTP) by ITU-R BS.1770, silence gated out."""
    src = ["-i", path] if path else ["-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-"]
    e = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", *src, "-map", "0:a", "-af", "ebur128=peak=true:framelog=quiet", "-f", "null", "-"], input=None if path else data.astype(np.float32).tobytes(), capture_output=True, check=True).stderr.decode()
    e = e[e.rindex("Summary:"):]; num = lambda k: float(e.split(k)[1].split()[0].replace("-inf", "-99")); return num("I:"), num("Peak:")


def film_sound(name, cache={}):
    """A film's sound on the film's own timeline, 48 kHz."""
    if name not in cache:
        if len(cache) > 2: cache.pop(next(iter(cache)))
        z = np.load(f"{KEPT}/{name}.npz"); wav, rate, _ = on_timeline(z["chunks"], z["pcm"], int(z["total"]))
        r = subprocess.run(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", str(rate), "-ac", "2", "-i", "-", "-af", f"aresample={RATE}:filter_size=64:cutoff=0.97", "-f", "f32le", "-"], input=wav.tobytes(), capture_output=True, check=True).stdout
        cache[name] = np.frombuffer(r, np.float32).reshape(-1, 2)
    return cache[name]


def ramp(n): return np.sin(np.linspace(0, np.pi / 2, n))[:, None] ** 2


def mix():
    import youtube as yt, web
    silent, out = f"{yt.OUT}/mm-glitches.mp4", f"{yt.OUT}/mm-glitches-sound.mp4"; build()
    _, done, _ = yt.plan(); F = yt.FPS; at = 0; clips = []                                  # everything in video frames
    for files, _ in done:
        runs = []
        for f in files:
            n = frames_of(f)
            if f in yt.SPANS:
                (a, b, speed, _, name, *_), wait, hold = yt.SPANS[f]
                if speed == 1:
                    first = at + round(wait * F); length = min(round(b * F), frames_of(f"{RUNS}/{name}.mp4")) - round(a * F)
                    if abs(n - round(wait * F) - round(hold * F) - length) > 1: raise SystemExit(f"{f}: {n} pictures, expected {round(wait * F)} + {length} + {round(hold * F)}")
                    a = round(a * F)
                    if runs and runs[-1]["film"] == name and runs[-1]["at"] + runs[-1]["n"] == first and runs[-1]["a"] + runs[-1]["n"] == a: runs[-1]["n"] += length      # goes straight on
                    else: runs.append(dict(film=name, a=a, n=length, at=first))
            at += n
        if runs: clips.append(runs)
    total = at
    if total != frames_of(silent): raise SystemExit(f"{silent} has {frames_of(silent)} pictures, the parts have {total}: run youtube.py first")
    need = sorted({r["film"] for c in clips for r in c} - {n for n in {r["film"] for c in clips for r in c} if os.path.exists(f"{KEPT}/{n}.npz") and os.path.getmtime(f"{KEPT}/{n}.npz") > os.path.getmtime(f"{RUNS}/{n}.mp4")})
    for name in need: subprocess.run([*SLOT, sys.executable, os.path.abspath(__file__), "--record", name], check=True)
    for name in sorted({r["film"] for c in clips for r in c}):
        j = json.load(open(f"{KEPT}/{name}.json"))
        if j["frames"] != j["film_frames"] or not j["same_memory_without_plugin"] or any(p["best_offset_frames"] and p["at_zero"] - p["difference"] > .05 or p["at_zero"] > 5 for p in j["pictures"]): raise SystemExit(f"{name}: the replay is not the filmed run, see {KEPT}/{name}.json")
    track = np.zeros((total * RATE // F, 2), np.float32); report = []
    for runs in clips:
        one = np.zeros_like(track[:(runs[-1]["at"] + runs[-1]["n"] - runs[0]["at"]) * RATE // F + RATE]); zero = runs[0]["at"]
        for i, r in enumerate(runs):
            nxt = runs[i + 1]["at"] - r["at"] - r["n"] if i + 1 < len(runs) else 10 ** 6
            tail = IN if nxt == 0 else min(TAIL, nxt / F)                                    # a jump cut is a crossfade, before a silent part it rings out
            s = np.concatenate([np.zeros((LATER * RATE // F, 2), np.float32), film_sound(r["film"])])[r["a"] * RATE // F:][:round(r["n"] * RATE // F + tail * RATE)].copy(); k, q = round(IN * RATE), max(0, len(s) - r["n"] * RATE // F)
            s[:k] *= ramp(k)
            if q: s[-q:] *= ramp(q)[::-1]
            if q < k: s[-k:] *= ramp(k)[::-1]                                                # the film ends here
            p = (r["at"] - zero) * RATE // F; one[p:p + len(s)] += s
        heard = np.concatenate([one[(r["at"] - zero) * RATE // F:][:r["n"] * RATE // F] for r in runs]); loud, _ = loudness(heard)
        gain = min(LUFS - loud, MOST); p = zero * RATE // F; k = min(len(one), len(track) - p); track[p:p + k] += one[:k] * 10 ** (gain / 20)
        report.append(dict(at=round(zero / F, 2), film=runs[0]["film"], seconds=round(len(heard) / RATE, 1), runs=len(runs), was=loud, gain=round(gain, 1)))
    x4 = f"aresample={RATE * 4},alimiter=level_in=1:level_out=1:limit={10 ** ((PEAK - .3) / 20):.4f}:attack=2:release=60:level=false:latency=1,aresample={RATE}"
    limited = ffpipe(track, "-af", x4); track = np.zeros_like(track); track[:len(limited)] = limited[:len(track)]
    with tempfile.TemporaryDirectory(dir=KEPT) as t:
        track.astype(np.float32).tofile(t + "/a.f32")
        yt.ff("-i", silent, "-f", "f32le", "-ar", RATE, "-ac", 2, "-i", t + "/a.f32", "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", t + "/out.mp4"); os.replace(t + "/out.mp4", out)
    json.dump(dict(clips=report, runs=clips), open(KEPT + "/mix.json", "w"), indent=1)
    for r in report: print(r)
    print(out, "loudness %.1f LUFS, true peak %.1f dBTP" % loudness(path=out))


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["--record"]: build(); [record(n) for n in a[1:]]
    elif a[:1] == ["--plain"]: plain(*a[1:])
    elif a[:1] == ["--pictures"]: pictures(*a[1:])
    else: mix()
