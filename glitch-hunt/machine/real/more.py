"""more.py: a few extra helpers on top of lab.py (kept apart so lab.py stays as it is).

    from more import Lab2, line, RUNS
Lab2 is Lab with the actor names put right (the list behind Lab.actors() is one off from actor 78 on), and with button
recording for replays: L.mark(name) saves the start state, L.export(name) writes every button row played since."""
import json
import os
import re

from lab import Lab, SAVE, INFO, WEEK, INV, EQUIPS  # noqa: F401

RUNS = "/home/user/ext/glitch-hunt-emu/runs"
DECOMP = os.environ.get("MM_DECOMP", "/home/user/zeldaret/mm")
OVERLAYS = 0x801AEFD0                                                  # gActorOverlayTable
RESULTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "results")


class Lab2(Lab):
    def __init__(self, *a, **k):
        super().__init__(*a, **k)
        v = {n: i for n, i in self.enum["actor"].items()}
        names = {i: n for n, i in v.items()}
        if names.get(79) == "ACTOR_BG_HEAVY_BLOCK":                    # slot 78 was skipped when the list was made
            names = {(i - 1 if i >= 79 else i): n for i, n in names.items()}
        self.map._names["actor"] = names

    def mark(self, name=None):
        """Start of the part that is played with buttons only. Returns the savestate."""
        self.log = []
        if name: self.save_file(os.path.join(RUNS, name + ".ghs"))
        return self.save()

    def rows(self):
        out = []
        for b, x, y, n in self.log:
            if out and out[-1][:3] == [b, x, y]: out[-1][3] += n
            else: out.append([b, x, y, n])
        return out

    def export(self, name):
        with open(os.path.join(RUNS, name + ".buttons.json"), "w") as f: json.dump(self.rows(), f)
        return self.rows()

    def replay(self, name):
        """Load a saved start and play its button rows again ([buttons, x, y, updates])."""
        self.ram.load_state_file(os.path.join(RUNS, name + ".ghs")); self.log = []
        for b, x, y, n in json.load(open(os.path.join(RUNS, name + ".buttons.json"))): self.play(b, n, x, y)

    def until(self, cond, limit=600, step=1, buttons="", x=0, y=0):
        """Hold the same input until cond() is true; number of updates, or None."""
        for i in range(0, limit, step):
            if cond(): return i
            self.play(buttons, step, x, y)
        return None

    def hearts(self): return self.u16(INFO + 0x12) / 16

    def line(self, t=""):
        w = self.where()
        print("%-30s %s room %s %s yaw %s %s text %s cs %s mask %s hearts %.2f %s" % (
            t, w["scene"], w["room"], w["pos"], w["yaw"], w["time"], w["text"], w["cs"], w["mask"], w["hp"], self.action()), flush=True)

    def func(self, actor, off):
        """Name of the actor function stored at actor + off (needs the decompiled source's symbol list), else its address."""
        if not hasattr(self, "_fn"):
            self._fn = {}
            try:
                for ln in open(os.path.join(DECOMP, "tools/disasm/n64-us/functions.txt")):
                    m = re.match(r"(\w+) = (0x[0-9A-Fa-f]+);", ln)
                    if m: self._fn[int(m[2], 16)] = m[1]
            except OSError: pass
        row = OVERLAYS + 0x20 * self.u16(actor); p = self.u32(actor + off)
        v = p - self.u32(row + 0x10) + self.u32(row + 8)
        return self._fn.get(v, hex(v))

    def result(self, doc, d):
        with open(os.path.join(RESULTS, doc + ".json"), "w") as f: json.dump(d, f, indent=1, ensure_ascii=False)
