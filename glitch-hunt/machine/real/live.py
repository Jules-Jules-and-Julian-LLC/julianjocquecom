"""live.py: small helpers on top of lab.py, used by several play_*.py scripts. Nothing here changes the game except place().

    acts(L, "EN_ITEM00")    live actors with the right names, as (name, address, params, position, room label)
    rooms(L)                (area Link is counted in, second area held at the same time or -1)
    Run(L, "doc")           save the start state, record the buttons, replay them, write results/<doc>.json"""
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
RUNS = os.environ.get("MM_RUNS", "/home/user/ext/glitch-hunt-emu/runs")
_ACTORS = json.load(open(os.path.join(HERE, "../romdata/tables.json")))["actors"]


def aname(i): return _ACTORS[i][0].replace("ACTOR_", "")


def acts(L, name=None):
    out = [(aname(L.u16(a)), a, p, pos, L.map.read(L.ram, "actor.room", a)) for _, a, p, pos in L.actors()]
    return [x for x in out if name is None or x[0] == name]


def rooms(L): return L.g("play.roomCtx.curRoom.num"), L.g("play.roomCtx.prevRoom.num")


def squash(rows):
    """Join neighbouring rows with the same buttons and stick."""
    out = []
    for b, x, y, n in rows:
        if n <= 0: continue
        if out and out[-1][:3] == [b, x, y]: out[-1][3] += n
        else: out.append([b, x, y, n])
    return out


class Run:
    """The filmed part of a find: start state plus button rows, both kept outside the repository."""
    def __init__(self, L, doc):
        self.L, self.doc = L, doc
        os.makedirs(RUNS, exist_ok=True)
        self.state, self.rows = os.path.join(RUNS, doc + ".ghs"), os.path.join(RUNS, doc + ".buttons.json")
        L.save_file(self.state); L.log = []

    def done(self):
        rows = squash(self.L.log)
        json.dump(rows, open(self.rows, "w"), separators=(",", ":"))
        return rows


def replay(L, doc):
    """Play the recorded buttons again from the recorded start state."""
    L.ram.load_state_file(os.path.join(RUNS, doc + ".ghs")); L.log = []
    for b, x, y, n in json.load(open(os.path.join(RUNS, doc + ".buttons.json"))): L.play(b, n, x, y)


def write_result(doc, **kw):
    order = ("find", "works", "what_happened", "control", "setup_by_memory", "buttons", "differs_from_writeup", "extra")
    d = {k: kw.get(k) for k in order}
    with open(os.path.join(HERE, "results", doc + ".json"), "w") as f: json.dump(d, f, indent=1, ensure_ascii=False); f.write("\n")
