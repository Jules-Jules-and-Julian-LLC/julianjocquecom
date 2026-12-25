#!/usr/bin/env python3
"""The Milk Bar door trick in the real game, night 3: afterwards A opens the Mayor's Residence from far away. ~10 s.
Set up by memory: date and time, items, standing in East Clock Town. Everything after that is buttons."""
import json, math, os, sys
from lab import Lab
from pathfind import Floor, follow
RUNS = "/home/user/ext/glitch-hunt-emu/runs"
MAYOR = (1100, 200, -2020)


def start(day):
    L = Lab(); L.setup(day=day, clock="22:10", c=("MASK_ROMANI", "BOMB", "DEKU_STICK"), items={11: 0xFF})   # no Room Key
    L.warp("EAST_CLOCK_TOWN", 11); return L


def talk(L, trick):
    L.walk_to(1038, -880); L.play("CL"); L.wait(20)                        # Romani's Mask on
    L.go(L.yaw_to(1038, -931), 12, mag=50)
    if trick:
        L.play("A")                                                        # "you're a member", the text opens
        L.play("R", 70); L.play("A R"); L.play("R", 20)                    # shield up through the end of the text
        x, y = L.stick(0); L.play("R CR", 1, x, y); L.play("R", 1, x, y)   # stick away from the door, Deku Stick, let go of R
    L.go(0, 20); L.play("CL"); L.wait(12)                                  # run off, mask off


def pull(trick, F, spot=(820, 100, 150)):
    """Mask back on far south of the bar: does it pull Link in with no button?"""
    L = start(1); talk(L, trick); ok = follow(L, F.route(L.pos(), spot)); p = L.pos(); L.play("CL"); L.wait(20)
    L.go(-0x8000, 3, mag=40); L.wait(90); w = L.where(); L.emu.close()
    return dict(day=1, trick=trick, mask_back_on_at=p, steps_from_bar=round(math.dist(p, (1038, 100, -931))), then=w["scene"], mask=w["mask"])


def attempt(day, trick, goal, faces, floor, keep=None):
    L = start(day)
    if keep: L.save_file(f"{RUNS}/{keep}.ghs"); L.log = []
    talk(L, trick)
    ok = follow(L, floor.route(L.pos(), goal)); p = L.pos(); s = L.save(); rows = list(L.log); seen = {}
    for face in faces:
        L.load(s); L.go(face, 3, mag=40); L.wait(4); here = L.pos(); d = L.g("player.doorType"); L.play("A"); L.wait(60); w = L.where()
        out = f"in {w['scene']}" if w["scene"] != "SCENE_TOWN" else f"text {w['text']}" if w["text"] != "0x0" else \
              f"carried to {w['pos']}" if math.dist(here, w["pos"]) > 40 else "nothing"
        seen[face] = out
        if keep and w["scene"] == "SCENE_SONCHONOIE":
            json.dump(rows + L.log, open(f"{RUNS}/{keep}.buttons.json", "w")); keep = None
    L.emu.close(); return dict(day=day, trick=trick, arrived=ok, at=p, to_mayor=round(math.dist(p, MAYOR)), results=seen)


if __name__ == "__main__":
    F = Floor("108_Z2_TOWN.json"); A = range(-0x8000, 0x8000, 0x1000)
    far, near = (940, 200, -1300), (940, 125, -1000)
    rows = [attempt(3, True, near, A, F, "milk-bar-door"), attempt(3, False, near, A, F), attempt(3, True, far, (-0x8000, 0), F),
            attempt(1, True, near, A, F)]
    rows += [pull(True, F), pull(False, F)]
    for r in rows: print(json.dumps(r))
