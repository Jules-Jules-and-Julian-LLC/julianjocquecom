#!/usr/bin/env python3
"""film.py: turn a savestate and a list of button presses into an mp4.

    python3 film.py STATE.ghs BUTTONS.json OUT.mp4 [--caption "one line"] [--no-control] [--fps 30] [--tail 20] [--no-check]

BUTTONS.json is what lab.py logs: [[buttons, stick_x, stick_y, game_updates], ...], e.g. [["R CR", 50, -63, 1], ["", 0, 0, 20]].
A file named *.videoframes.json counts video frames instead of game updates, for the title screen, the file menu and the RESET button:
its rows are [button bits as the game sees them (A = 0x8000), stick_x, stick_y, frames] or ["RESET", 0, 0, 0].
The picture is the game's own 320x240, drawn in software and enlarged four times without smoothing. Below it: the caption and the
controller; a button that was let go a moment ago keeps a coloured ring, because many presses last only 1/20 second.
The game itself makes 20 pictures a second; at 60 fps each one is shown three times, as on the console.

Unless --no-check is given, the same presses are also played in the normal build without graphics, and Link's place and scene are
compared after every game update, and all of memory at the end. Exit code 1 if they differ. Needs ./build.sh once."""
import argparse, ctypes, json, os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
VIDEO = os.environ.get("GH_VIDEO_LIBDIR", "/home/user/ext/glitch-hunt-video")
NORMAL = os.environ.get("GH_EMU_BASE", "/home/user/ext/glitch-hunt-emu")
W, H = 1248, 936                          # 312 x 234 game pixels, four times


BITS = dict(A=0x8000, B=0x4000, Z=0x2000, START=0x1000, DU=0x800, DD=0x400, DL=0x200, DR=0x100, L=0x20, R=0x10, CU=8, CD=4, CL=2, CR=1)


def rows_of(path):
    j = json.load(open(path))
    if isinstance(j, dict): j = j.get("rows") or j.get("buttons")
    names = lambda b: b if isinstance(b, str) else " ".join(k for k, v in BITS.items() if b & v)
    j = [(names(b), x, y, n) for b, x, y, n in j]
    return [(b, int(x), int(y), int(n)) for b, x, y, n in j]


def lab(libdir, state):
    os.environ["GH_EMU_LIBDIR"] = libdir
    sys.path.insert(0, os.path.join(HERE, "../real"))
    from lab import Lab
    return Lab(state=state)


def trace(L, rows, each=None, by_frame=False):
    """Play the rows one game update (or video frame) at a time; what the game looks like after each: scene, Link's place, video frames so far."""
    from lab import Pad
    out = []
    for b, x, y, n in rows:
        if b == "RESET": L.emu.reset(); continue
        for _ in range(n):
            if each: each(b, x, y)
            if by_frame: L.ram.step(Pad.of(b, x, y), 1)
            else: L.play(b, 1, x, y)
            try: out.append([L.g("play.sceneId"), [str(round(v, 3)) for v in L.g("player.actor.world.pos")], L.emu.total_frames])
            except Exception: out.append([None, None, L.emu.total_frames])     # between two scenes
    return out


class Film:
    """Takes the picture after every video frame and feeds ffmpeg."""
    def __init__(self, L, out, caption, control, fps):
        import numpy as np
        from pad import Strip, H as SH
        self.np, self.L, self.v = np, L, L.emu.video
        self.v.HsFilmUnfinished.restype = ctypes.c_ulonglong
        self.buf = ctypes.create_string_buffer(640 * 625 * 4); self.pw, self.ph = ctypes.c_int(), ctypes.c_int()
        self.strip, self.fps = Strip(W, caption, control), fps
        self.held, self.stick, self.let_go = frozenset(), (0, 0), {}
        self.n = self.sent = 0; self.waiting = []; self.origin = self.v.HsFilmOrigin(); self.last = (None, None)
        self.ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H + SH}", "-r", str(fps), "-i", "-",
                                    "-c:v", "libx264", "-preset", "veryfast", "-crf", "19", "-threads", "1", "-pix_fmt", "yuv420p", "-movflags", "+faststart", out], stdin=subprocess.PIPE)
        run = L.emu.run
        def one_by_one(frames, inputs=None, **k):
            if frames != 1: raise SystemExit("film: one video frame at a time, please")
            r = run(frames, inputs, **k); self.take(); return r
        L.emu.run = one_by_one

    def pad(self, b, x, y):
        held = frozenset(b.split())
        for k in self.held - held: self.let_go[k] = self.n
        self.held, self.stick = held, (x, y)

    def picture(self):
        np = self.np
        if not self.v.HsFilmPicture(self.buf, len(self.buf), ctypes.byref(self.pw), ctypes.byref(self.ph)): return None
        w, h = self.pw.value, self.ph.value
        return np.frombuffer(self.buf.raw[:w * h * 4], np.uint8).reshape(h, w, 4)[:, :, :3]

    def take(self):
        recent = frozenset(k for k, n in self.let_go.items() if self.n - n < 18)
        self.n += 1
        if self.fps == 30 and self.n % 2: return
        item = (self.picture(), (self.held, recent, *self.stick))
        if self.waiting is not None:
            # the savestate's own picture is blank (made without graphics): show the first drawn one in its place
            self.waiting.append(item)
            fresh = self.v.HsFilmOrigin() != self.origin and self.v.HsVideoDlistCount() > 1 and item[0] is not None
            if not fresh and len(self.waiting) < self.fps // 3: return
            todo, self.waiting = [(item[0], p) for _, p in self.waiting], None
            for it in todo: self.send(*it)
        else: self.send(*item)

    def send(self, pic, pad):
        np = self.np
        if not (pad == self.last[1] and (pic is self.last[0] or pic is not None and self.last[0] is not None and np.array_equal(pic, self.last[0]))):
            if pic is None: big = np.zeros((H, W, 3), np.uint8)
            else:                                                              # cut the black rim, enlarge without smoothing
                h, w = pic.shape[:2]
                ys = (np.arange(H) * 234 // H + 2) if h == 240 else (np.arange(H) + .5) * 234 / H * h / 240 + 2 * h / 240
                xs = (np.arange(W) * 312 // W + 4) if w == 320 else (np.arange(W) + .5) * 312 / W * w / 320 + 4 * w / 320
                big = pic[ys.astype(int)][:, xs.astype(int)]
            self.frame = big.tobytes() + self.strip.draw(*pad).tobytes(); self.last = (pic, pad)
        self.ff.stdin.write(self.frame); self.sent += 1

    def close(self):
        if self.waiting: 
            for it in self.waiting: self.send(*it)
        self.ff.stdin.close(); return self.ff.wait()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("state"); p.add_argument("buttons"); p.add_argument("out")
    p.add_argument("--caption", default=""); p.add_argument("--control", action=argparse.BooleanOptionalAction, default=True, help="show the controller (default)")
    p.add_argument("--fps", type=int, choices=(30, 60), default=60)
    p.add_argument("--tail", type=int, default=20, help="game updates to keep filming, hands off, after the last press")
    p.add_argument("--check", action=argparse.BooleanOptionalAction, default=True, help="compare with the build without graphics")
    p.add_argument("--trace-only", action="store_true", help=argparse.SUPPRESS)
    a = p.parse_args(); rows = rows_of(a.buttons); by_frame = a.buttons.endswith(".videoframes.json")
    tail = [("", 0, 0, a.tail * (3 if by_frame else 1))] if a.tail else []
    if a.trace_only:
        L = lab(NORMAL, a.state); json.dump([trace(L, rows + tail, by_frame=by_frame), L.emu.ram_fingerprint()], open(a.out, "w")); L.emu.close(); return 0
    repo = subprocess.run(["git", "-C", HERE, "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip()
    if repo and os.path.abspath(a.out).startswith(repo + os.sep): sys.exit("film: clips show game pictures and stay outside the repository")
    t0 = time.time(); L = lab(VIDEO, a.state)
    if not hasattr(L.emu.video, "HsFilmPicture"): sys.exit("film: run build.sh first")
    if a.check:
        ref = L.emu._tmp + "/ref.json"
        chk = subprocess.Popen([sys.executable, os.path.abspath(__file__), a.state, a.buttons, ref, "--trace-only", "--tail", str(a.tail)])
    f = Film(L, a.out, a.caption, a.control, a.fps); got = trace(L, rows + tail, f.pad, by_frame); ram = L.emu.ram_fingerprint()
    bad = f.close(); lost = f.v.HsFilmUnfinished(); code = 0
    say = dict(clip=a.out, seconds=round(f.sent / a.fps, 1), **{"video_frames" if by_frame else "game_updates": len(got)}, took=round(time.time() - t0, 1), MB=round(os.path.getsize(a.out) / 1e6, 1))
    if bad: say["ffmpeg"] = "failed"; code = 1
    if lost: say["unfinished_drawings"] = int(lost)
    if a.check:
        chk.wait(); want, want_ram = json.load(open(ref))
        diff = next((i for i, (g, w) in enumerate(zip(got, want)) if g[:2] != w[:2]), None)
        say["same_as_without_graphics"] = diff is None and len(got) == len(want)
        say["same_timing"] = [g[2] for g in got] == [w[2] for w in want]
        say["same_memory_at_end"] = ram == want_ram
        if diff is not None: say["first_difference"] = dict(update=diff, film=got[diff], without=want[diff]); code = 1
    try: where = L.where(); say["ends"] = dict(scene=where["scene"], pos=where["pos"])
    except Exception: say["ends"] = "not in the game (title screen or menu)"
    L.emu.close()
    print(json.dumps(say)); return code


if __name__ == "__main__": sys.exit(main())
