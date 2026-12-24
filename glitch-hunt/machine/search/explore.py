"""Go-Explore style search driver, plus a mode that tries to confirm a written lead.

Archive of cells keyed by (scene, room, coarse player position, key player state bits,
inventory hash). Each cell holds a savestate and the inputs that reached it. Loop: pick a
cell, restore it, run an input sequence from one of the pluggable generators, snapshot
every frame, add any new cells, and run every oracle over the trajectory.

Runs against any ramio.RamIO. With the fake RAM it only proves the loop works; real
search needs the emulator adapter (see README.md).
"""
from __future__ import annotations

import hashlib
import json
import math
import random
from dataclasses import dataclass, field
from typing import Any, Callable, Dict, List, Optional, Sequence, Tuple

import oracles as orc
from ramap import RamMap, default_map
from ramio import (BTN_A, BTN_B, BTN_CDOWN, BTN_CLEFT, BTN_CRIGHT, BTN_CUP, BTN_L, BTN_R, BTN_START, BTN_Z,
                   NEUTRAL, Pad, STICK_MAX)
from snapshot import GameSnapshot, Snapshotter

# ---------------------------------------------------------------------------------------
# input generators (pluggable)
# ---------------------------------------------------------------------------------------


@dataclass
class GenContext:
    rng: random.Random
    snap: GameSnapshot
    ramap: RamMap
    max_len: int = 120


Generator = Callable[[GenContext], List[Pad]]
GENERATORS: Dict[str, Generator] = {}


def generator(name: str):
    def deco(fn: Generator) -> Generator:
        GENERATORS[name] = fn
        return fn
    return deco


def _stick(angle: float, mag: int = STICK_MAX) -> Tuple[int, int]:
    return int(round(math.sin(angle) * mag)), int(round(math.cos(angle) * mag))


def _rand_dir(rng) -> Tuple[int, int]:
    return _stick(rng.choice(range(16)) * math.pi / 8)


def _toward(snap: GameSnapshot, target_xz: Tuple[float, float]) -> Tuple[int, int]:
    """Stick direction toward a world point. The stick is camera-relative; with the camera
    yaw unknown here the player's facing yaw stands in for it (to be replaced by the real
    camera yaw once a ROM runs)."""
    if not snap.player:
        return 0, STICK_MAX
    x, _, z = snap.player["actor.world.pos"]
    world = math.atan2(target_xz[0] - x, target_xz[1] - z)
    yaw = snap.player["actor.shape.rot"][1] * math.pi / 0x8000
    return _stick(world - yaw)


@generator("random_walk")
def gen_random_walk(c: GenContext) -> List[Pad]:
    out: List[Pad] = []
    while len(out) < c.max_len:
        x, y = _rand_dir(c.rng)
        btn = c.rng.choice([0, 0, 0, BTN_A, BTN_B, BTN_Z, BTN_R])
        out += [Pad(btn, x, y)] * c.rng.randint(4, 30)
    return out[:c.max_len]


@generator("held_direction_moves")
def gen_held_direction(c: GenContext) -> List[Pad]:
    """Hold one direction; mix in rolls (A while running), jump-slashes, backflips and sidehops (Z + A)."""
    x, y = _rand_dir(c.rng)
    out: List[Pad] = []
    while len(out) < c.max_len:
        move = c.rng.choice(["run", "roll", "backflip", "sidehop", "jumpslash", "shield"])
        if move == "run":
            out += [Pad(0, x, y)] * c.rng.randint(10, 40)
        elif move == "roll":
            out += [Pad(0, x, y)] * 8 + [Pad(BTN_A, x, y)] + [Pad(0, x, y)] * 14
        elif move == "backflip":
            out += [Pad(BTN_Z, 0, 0)] * 3 + [Pad(BTN_Z | BTN_A, 0, -STICK_MAX)] + [Pad(BTN_Z, 0, -STICK_MAX)] * 16
        elif move == "sidehop":
            side = c.rng.choice([-STICK_MAX, STICK_MAX])
            out += [Pad(BTN_Z, 0, 0)] * 3 + [Pad(BTN_Z | BTN_A, side, 0)] + [Pad(BTN_Z, side, 0)] * 12
        elif move == "jumpslash":
            out += [Pad(BTN_Z, x, y)] * 3 + [Pad(BTN_Z | BTN_A, x, y)] + [Pad(BTN_Z, x, y)] * 20
        else:
            out += [Pad(BTN_R, x, y)] * c.rng.randint(5, 20)
    return out[:c.max_len]


@generator("c_button_items")
def gen_c_items(c: GenContext) -> List[Pad]:
    """Use whatever is on B and every C-button, standing and moving, tapped and held."""
    out: List[Pad] = []
    buttons = [BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_CUP, BTN_B]
    c.rng.shuffle(buttons)
    for b in buttons:
        x, y = _rand_dir(c.rng) if c.rng.random() < 0.5 else (0, 0)
        hold = c.rng.choice([1, 2, 10, 30])
        out += [Pad(b, x, y)] * hold + [Pad(0, x, y)] * c.rng.randint(5, 25)
    return out[:c.max_len]


@generator("pause_buffer")
def gen_pause_buffer(c: GenContext) -> List[Pad]:
    """Pause, then unpause with a button and direction buffered so they land on the first frame out."""
    out: List[Pad] = []
    while len(out) < c.max_len:
        x, y = _rand_dir(c.rng)
        btn = c.rng.choice([BTN_A, BTN_B, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_Z, BTN_R, 0])
        out += [Pad(BTN_START)] + [NEUTRAL] * c.rng.randint(12, 30)
        out += [Pad(BTN_START | btn, x, y)] + [Pad(btn, x, y)] * c.rng.randint(1, 20)
    return out[:c.max_len]


@generator("frame_perfect")
def gen_frame_perfect(c: GenContext) -> List[Pad]:
    """Hold a direction and press one or two buttons for exactly one frame at random frames."""
    x, y = _rand_dir(c.rng)
    out = [Pad(0, x, y)] * c.max_len
    for _ in range(c.rng.randint(1, 4)):
        i = c.rng.randrange(c.max_len)
        btn = c.rng.choice([BTN_A, BTN_B, BTN_Z, BTN_R, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_A | BTN_B,
                            BTN_R | BTN_A, BTN_Z | BTN_B, BTN_L])
        out[i] = Pad(btn, x, y)
        if c.rng.random() < 0.3 and i + 1 < c.max_len:
            out[i + 1] = Pad(c.rng.choice([BTN_A, BTN_B, BTN_CLEFT]), x, y)
    return out


@generator("toward_nearest_actor")
def gen_toward_actor(c: GenContext) -> List[Pad]:
    """Walk into the nearest other actor, then try A, B, Z-target and items against it."""
    s = c.snap
    if not s.player:
        return gen_random_walk(c)
    px, _, pz = s.player["actor.world.pos"]
    others = [a for a in s.actors if a.category != 2]
    if not others:
        return gen_random_walk(c)
    others.sort(key=lambda a: (a.pos[0] - px) ** 2 + (a.pos[2] - pz) ** 2)
    target = c.rng.choice(others[:3])
    x, y = _toward(s, (target.pos[0], target.pos[2]))
    out = [Pad(0, x, y)] * c.rng.randint(20, 60)
    for _ in range(4):
        btn = c.rng.choice([BTN_A, BTN_B, BTN_Z, BTN_Z | BTN_A, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_R])
        out += [Pad(btn, x, y)] * c.rng.choice([1, 1, 5]) + [Pad(0, x, y)] * c.rng.randint(3, 12)
    return out[:c.max_len]


@generator("toward_nearest_wall")
def gen_toward_wall(c: GenContext) -> List[Pad]:
    """Run at the nearest edge of the collision bounds and push into it with rolls, hops and items."""
    s = c.snap
    if not s.player or not s.play:
        return gen_random_walk(c)
    px, _, pz = s.player["actor.world.pos"]
    lo, hi = s.play["colCtx.minBounds"], s.play["colCtx.maxBounds"]
    edges = [((lo[0], pz), abs(px - lo[0])), ((hi[0], pz), abs(hi[0] - px)),
             ((px, lo[2]), abs(pz - lo[2])), ((px, hi[2]), abs(hi[2] - pz))]
    edges.sort(key=lambda e: e[1])
    x, y = _toward(s, c.rng.choice(edges[:2])[0])
    out = [Pad(0, x, y)] * c.rng.randint(30, 70)
    while len(out) < c.max_len:
        btn = c.rng.choice([BTN_A, BTN_B, BTN_Z | BTN_A, BTN_R, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT])
        out += [Pad(btn, x, y)] + [Pad(0, x, y)] * c.rng.randint(2, 15)
    return out[:c.max_len]


# ---------------------------------------------------------------------------------------
# cells and archive
# ---------------------------------------------------------------------------------------

def inventory_hash(save: Dict[str, Any]) -> str:
    h = hashlib.blake2s(digest_size=6)
    h.update(bytes(save["items"]) + bytes(save["masks"]))
    h.update(save["questItems"].to_bytes(4, "big") + save["upgrades"].to_bytes(4, "big"))
    h.update(int(save["healthCapacity"]).to_bytes(2, "big", signed=True))
    return h.hexdigest()


def cell_key(s: GameSnapshot, ramap: RamMap, cell_size: float = 100.0, state_mask: Optional[int] = None) -> Tuple:
    if not s.play or not s.player:
        return ("no-play", s.save["gameMode"], s.save["entrance"])
    if state_mask is None:
        f = ramap.flag
        state_mask = (f("PLAYER_STATE1_4") | f("PLAYER_STATE1_DEAD") | f("PLAYER_STATE1_CARRYING_ACTOR")
                      | f("PLAYER_STATE1_2000") | f("PLAYER_STATE1_200000") | f("PLAYER_STATE1_400000")
                      | f("PLAYER_STATE1_800000") | f("PLAYER_STATE1_8000000") | f("PLAYER_STATE1_TALKING"))
    x, y, z = s.player["actor.world.pos"]
    q = lambda v, sz: int(math.floor(v / sz)) if math.isfinite(v) else 0x7FFFFFFF
    return (s.play["sceneId"], s.play["roomCtx.curRoom.num"], q(x, cell_size), q(y, cell_size), q(z, cell_size),
            s.player["stateFlags1"] & state_mask, s.player["transformation"], s.save["day"], inventory_hash(s.save))


@dataclass
class Cell:
    key: Tuple
    state: Any
    snap: GameSnapshot
    inputs: List[Pad]            # full input path from the root state
    visits: int = 0
    found_at_iter: int = 0


@dataclass
class Finding:
    hit: orc.Hit
    inputs: List[Pad]            # inputs from the root state up to the hit's trajectory end
    generator: str
    cell: Tuple

    def to_jsonable(self) -> Dict[str, Any]:
        return {"hit": self.hit.to_jsonable(), "generator": self.generator, "cell": list(map(str, self.cell)),
                "inputs_rle": rle(self.inputs)}


def rle(pads: Sequence[Pad]) -> List[List[Any]]:
    """Run-length encoded input script: [buttons, stick_x, stick_y, frames]."""
    out: List[List[Any]] = []
    for p in pads:
        j = p.to_json()
        if out and out[-1][:3] == j:
            out[-1][3] += 1
        else:
            out.append(j + [1])
    return out


def unrle(script: Sequence[Sequence[Any]]) -> List[Pad]:
    out: List[Pad] = []
    for row in script:
        frames = row[3] if len(row) > 3 else 1
        out += [Pad.from_json(row[:3])] * frames
    return out


class Explorer:
    def __init__(self, ram, ramap: Optional[RamMap] = None, seed: int = 0,
                 generators: Optional[Dict[str, Generator]] = None, oracle_ctx: Optional[orc.OracleContext] = None,
                 cell_size: float = 100.0, seq_len: int = 120, cell_check_every: int = 10, arena_every: int = 1):
        self.ram = ram
        self.m = ramap or default_map()
        self.rng = random.Random(seed)
        self.generators = dict(generators or GENERATORS)
        self.ctx = oracle_ctx or orc.OracleContext(self.m)
        self.snapper = Snapshotter(ram, self.m)
        self.cell_size, self.seq_len, self.cell_check_every, self.arena_every = cell_size, seq_len, cell_check_every, arena_every
        self.archive: Dict[Tuple, Cell] = {}
        self.findings: List[Finding] = []
        self._seen_hits: set = set()
        self.iterations = 0
        self.frames_run = 0
        self.gen_stats: Dict[str, Dict[str, int]] = {g: {"runs": 0, "new_cells": 0, "hits": 0} for g in self.generators}

    def key(self, s: GameSnapshot) -> Tuple:
        return cell_key(s, self.m, self.cell_size)

    def seed_current(self) -> Cell:
        """Use the emulator's current state as the root cell."""
        snap = self.snapper.take(0)
        cell = Cell(self.key(snap), self.ram.save_state(), snap, [])
        self.archive.setdefault(cell.key, cell)
        return cell

    def pick_cell(self) -> Cell:
        cells = list(self.archive.values())
        weights = [1.0 / math.sqrt(c.visits + 1) for c in cells]
        return self.rng.choices(cells, weights)[0]

    def run_inputs(self, start: Cell, pads: Sequence[Pad], gen_name: str = "script") -> Tuple[List[GameSnapshot], List[orc.Hit]]:
        """Restore `start`, play `pads`, snapshot every frame, archive new cells, run all oracles."""
        self.ram.load_state(start.state)
        seq: List[GameSnapshot] = [start.snap]
        f0 = start.snap.frame
        new_cells = 0
        for i, pad in enumerate(pads):
            self.ram.step(pad)
            self.frames_run += 1
            snap = self.snapper.take(f0 + i + 1, arenas=(i % self.arena_every == 0))
            seq.append(snap)
            if snap.crashed:
                break
            if (i + 1) % self.cell_check_every == 0 or i == len(pads) - 1:
                k = self.key(snap)
                if k not in self.archive:
                    self.archive[k] = Cell(k, self.ram.save_state(), snap, start.inputs + list(pads[:i + 1]),
                                           found_at_iter=self.iterations)
                    new_cells += 1
        hits = orc.run_all(seq, self.ctx)
        fresh = 0
        for h in hits:
            hk = (h.oracle, h.summary)
            if hk in self._seen_hits:
                continue
            self._seen_hits.add(hk)
            fresh += 1
            upto = max(0, min(len(pads), h.frame - f0 + 30))
            self.findings.append(Finding(h, start.inputs + list(pads[:upto]), gen_name, start.key))
        st = self.gen_stats.setdefault(gen_name, {"runs": 0, "new_cells": 0, "hits": 0})
        st["runs"] += 1
        st["new_cells"] += new_cells
        st["hits"] += fresh
        return seq, hits

    def step(self) -> Tuple[str, List[orc.Hit]]:
        if not self.archive:
            self.seed_current()
        cell = self.pick_cell()
        cell.visits += 1
        name = self.rng.choice(sorted(self.generators))
        pads = self.generators[name](GenContext(self.rng, cell.snap, self.m, self.seq_len))
        _, hits = self.run_inputs(cell, pads, name)
        self.iterations += 1
        return name, hits

    def run(self, iterations: int, stop: Optional[Callable[["Explorer"], bool]] = None) -> Dict[str, Any]:
        for _ in range(iterations):
            self.step()
            if stop and stop(self):
                break
        return self.report()

    def report(self) -> Dict[str, Any]:
        return {"iterations": self.iterations, "frames_run": self.frames_run, "cells": len(self.archive),
                "findings": [f.to_jsonable() for f in self.findings], "generators": self.gen_stats}


# ---------------------------------------------------------------------------------------
# lead confirmation
# ---------------------------------------------------------------------------------------

_OPS: Dict[str, Callable[[Any, Any], bool]] = {
    "==": lambda a, b: a == b, "!=": lambda a, b: a != b, "<": lambda a, b: a < b, "<=": lambda a, b: a <= b,
    ">": lambda a, b: a > b, ">=": lambda a, b: a >= b, "&": lambda a, b: bool(a & b),
    "!&": lambda a, b: not (a & b), "changed": lambda a, b: a != b,
}


def read_field(snapper: Snapshotter, key: str, index: Optional[int] = None) -> Any:
    """Read a ramap field by key for the bases a lead can name: save.*, play.*, player.*, zelda_arena.*, fault.*"""
    m = snapper.m
    base = m.fields[key]["base"]
    addr = None
    if base == "play":
        addr = snapper.find_play()
    elif base == "player":
        p = snapper.find_play()
        if p is not None:
            esz = m.size("ActorListEntry")
            raw = snapper.ram.read(p + m.off("play.actorCtx.actorLists") + 2 * esz + m.off("list_entry.first"), 4)
            addr = int.from_bytes(raw, "big") or None
    elif m.bases[base]["kind"] != "static":
        raise ValueError(f"lead condition cannot use template base {base!r}")
    if base in ("play", "player") and addr is None:
        return None
    v = m.read(snapper.ram, key, addr)
    return v[index] if index is not None else v


def check_conditions(snapper: Snapshotter, conds: Sequence[Dict[str, Any]], hits: Sequence[orc.Hit],
                     baseline: Optional[Dict[str, Any]] = None) -> List[Dict[str, Any]]:
    out = []
    for c in conds:
        if "oracle" in c:
            match = [h for h in hits if h.oracle == c["oracle"] and c.get("contains", "") in h.summary]
            out.append({"condition": c, "met": bool(match), "value": match[0].summary if match else None})
            continue
        v = read_field(snapper, c["field"], c.get("index"))
        op = c.get("op", "==")
        ref = (baseline or {}).get(json.dumps([c["field"], c.get("index")])) if op == "changed" else c.get("value")
        met = v is not None and _OPS[op](v, ref)
        out.append({"condition": c, "met": bool(met), "value": v if not isinstance(v, bytes) else v.hex()})
    return out


def confirm_lead(ram, lead: Dict[str, Any], ramap: Optional[RamMap] = None,
                 state_loader: Optional[Callable[[str], Any]] = None, seed: int = 0) -> Dict[str, Any]:
    """Try to confirm a written lead.

    lead = {
      "name": "...",
      "start_state": "path/to/savestate" | null (null = the emulator's current state),
      "inputs": [[buttons, stick_x, stick_y, frames], ...]        # exact script, or
      "goal": {"budget": 200, "generators": ["random_walk", ...]}, # let the explorer search
      "confirm": [{"field": "save.save.day", "op": ">", "value": 3},
                  {"field": "save.save.saveInfo.inventory.items", "index": 5, "op": "!=", "value": 255},
                  {"oracle": "out_of_bounds"}],
      "confirm_mode": "all" | "any"
    }
    """
    m = ramap or default_map()
    if lead.get("start_state"):
        if state_loader is None:
            return {"name": lead.get("name"), "confirmed": False, "error": "start_state given but no state_loader"}
        ram.load_state(state_loader(lead["start_state"]))
    conds = lead.get("confirm", [])
    mode = all if lead.get("confirm_mode", "all") == "all" else any
    gens = {k: GENERATORS[k] for k in lead.get("goal", {}).get("generators", [])} or None
    ex = Explorer(ram, m, seed=seed, generators=gens, seq_len=lead.get("goal", {}).get("seq_len", 120))
    root = ex.seed_current()
    baseline = {json.dumps([c["field"], c.get("index")]): read_field(ex.snapper, c["field"], c.get("index"))
                for c in conds if "field" in c}
    result: Dict[str, Any] = {"name": lead.get("name"), "confirmed": False, "mode": "script" if "inputs" in lead else "search"}

    def judge(hits: Sequence[orc.Hit]) -> Tuple[bool, List[Dict[str, Any]]]:
        checks = check_conditions(ex.snapper, conds, hits, baseline)
        return bool(checks) and mode(c["met"] for c in checks), checks

    if "inputs" in lead:
        pads = unrle(lead["inputs"])
        seq, hits = ex.run_inputs(root, pads, "lead_script")
        ok, checks = judge(hits)
        result.update(confirmed=ok, conditions=checks, frames=len(seq) - 1,
                      hits=[h.to_jsonable() for h in hits])
        return result
    budget = lead.get("goal", {}).get("budget", 100)
    for it in range(budget):
        cell = ex.pick_cell()
        cell.visits += 1
        name = ex.rng.choice(sorted(ex.generators))
        pads = ex.generators[name](GenContext(ex.rng, cell.snap, m, ex.seq_len))
        seq, hits = ex.run_inputs(cell, pads, name)
        ex.iterations += 1
        ok, checks = judge(hits)      # judged on the emulator state at the end of this trajectory
        if ok:
            result.update(confirmed=True, conditions=checks, iterations=it + 1, generator=name,
                          inputs_rle=rle(cell.inputs + list(pads)), hits=[h.to_jsonable() for h in hits])
            return result
    result.update(conditions=judge([])[1], iterations=budget, cells=len(ex.archive),
                  findings=[f.to_jsonable() for f in ex.findings])
    return result


if __name__ == "__main__":
    import sys
    if len(sys.argv) > 1 and sys.argv[1] == "--demo":
        from fakegame import FakeGame
        g = FakeGame()
        rep = Explorer(g.ram, seed=1).run(60)
        print("FAKE RAM DEMO (test plumbing, not the game):")
        print(json.dumps({k: rep[k] for k in ("iterations", "frames_run", "cells", "generators")}, indent=1))
        for f in rep["findings"]:
            print(" finding:", f["hit"]["summary"])
    else:
        print("usage: python3 explore.py --demo   (real runs need the emulator adapter; see README.md)")
