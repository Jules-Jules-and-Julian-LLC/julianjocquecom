#!/usr/bin/env python3
"""Proof on SYNTHETIC scenes. usage: test.py [planted] [brute] [speed] [-q]"""
import json, os, sys, time, tempfile, subprocess
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scene, synth, clipfinder as C
TMP = os.environ.get("CLIP_TMP") or tempfile.mkdtemp(prefix="clipfinder-test-")

def make(m, name):
    p = os.path.join(TMP, name + ".json"); m.dump(p, name); sc = scene.Scene(p); b = os.path.join(TMP, name + ".bin"); sc.write(b); return p, b, sc

def planted(seeds, n=18):
    tot = dict(pos=0, found=0, neg=0, false=0, behind=0, ctl=0, reach=0, extra=0, room=0); bad = []
    def one(seed):
        m, truth = synth.islands(seed, n); p, b, sc = make(m, "islands%d" % seed); return seed, truth, C.run_scene(p, TMP, 400)[1], C.engine(b, "find", 0, 1, "hide")
    with ThreadPoolExecutor(2) as ex:
        for seed, truth, d, hid in ex.map(one, seeds):
            tot["ctl"] += len(hid["raw_hits"]) + sum(s["control_hits"] for s in d["spots"])
            for t in truth:
                hits = [s for s in d["spots"] if s["wall"] in t["wall_polys"]]
                tot["extra"] += len([s for s in d["spots"] if t["polys"][0] <= s["wall"] < t["polys"][1] and s["wall"] not in t["wall_polys"]])
                if t["rolls"]:
                    tot["pos"] += 1; ok = [s for s in hits if s["roll"] in t["rolls"] and (s["kind"] == "level") == (t["kind"] == "ramp")]
                    if ok: tot["found"] += 1
                    else: bad.append((seed, t["island"], t["kind"], t["drop"], t["ramp"], "missed"))
                    if ok and any(s["behind"] == t["behind"] and s["exit"] == t["exit"] for s in ok): tot["behind"] += 1
                    elif ok: bad.append((seed, t["island"], t["kind"], t["behind"], t["exit"], [(s["behind"], s["exit"]) for s in ok]))
                    if ok and not any(s["reach_start"] for s in ok): tot["reach"] += 1
                    if ok and (t["behind"] == "out of bounds" or any(s["room_behind"] == 1 and s["room_start"] == 0 for s in ok)): tot["room"] += 1
                else:
                    tot["neg"] += 1
                    if hits: tot["false"] += 1; bad.append((seed, t["island"], t["kind"], t["drop"], t["wall_dist"], "unexpected", [(s["roll"], s["kind"], s["best_rate"], s["dir_deg"], s["edge"], s["wall_at"]) for s in hits][:2]))
    print("planted spots: %d, found %d; right answer behind the wall %d; far side marked unreachable %d; room change named %d" % (tot["pos"], tot["found"], tot["behind"], tot["reach"], tot["room"]))
    print("spots that must not work: %d, wrongly reported %d" % (tot["neg"], tot["false"]))
    print("hits with the cause switched off: %d" % tot["ctl"])
    for b in bad: print("  CHECK", b)
    return not bad and not tot["ctl"]

def brute(seeds, step=27, dirs=32, frames=70, size=1200, houses=6):
    good = True; nb = nw = 0; miss = []; sims = 0; ctl = 0; found = 0
    def one(seed):
        p, b, sc = make(synth.town(seed, size, houses), "town%d" % seed)
        return seed, C.engine(b, "find", 0, 1, 0), C.engine(b, "brute", 0, 1, step, dirs, frames), C.engine(b, "brute", 0, 1, "hide", step * 2, dirs, frames), C.engine(b, "find", 0, 1, "hide")
    with ThreadPoolExecutor(2) as ex:
        for seed, f, br, h, fh in ex.map(one, seeds):
            sims += br["sims"]; ctl += len(h["hits"]) + len(fh["raw_hits"]); found += len(f["raw_hits"])
            groups = {}
            for x in br["hits"]:
                nb += 1; g = (x["wall_group"], x["roll"]); k = groups.setdefault(g, []); k.append(x)
            for g, xs in groups.items():
                nw += 1; mine = [r for r in f["raw_hits"] if r[0] == g[0] and (r[1] == 1) == (g[1] == "spiked")]
                far = [x for x in xs if not mine or min(abs(r[5] - x["wall_at"][0]) + abs(r[7] - x["wall_at"][2]) for r in mine) > 60]
                if far: miss.append((seed, g, len(far), "of", len(xs), "walls known" if mine else "WALL NOT FOUND", {k: far[0][k] for k in ("kind", "start", "launch", "wall_at", "yaw")}))
            walls = {(r[0], r[1]) for r in f["raw_hits"]}
            print("  town %d: %d polygons; brute force %d rolls, %d go through %d wall/roll pairs; finder %d pairs" % (seed, f["polys"], br["sims"], len(br["hits"]), len(groups), len(walls)), flush=True)
    print("brute force: %d rolls, %d went through a wall (%d wall/roll pairs); pairs with a hit the finder has nothing within 60 units of: %d" % (sims, nb, nw, len(miss)))
    print("hits with the cause switched off (finder + brute force): %d" % ctl)
    for m in miss: print("  MISSED", m)
    return not miss and not ctl

def speed():
    m = synth.town(5, 6000, 110, 40, terrain=1); p, b, sc = make(m, "big"); t = time.time(); d = C.run_scene(p, TMP, 120)[1]
    print("one scene of %d polygons: %.1f s on one core, %d spots, %s" % (len(sc.polys), time.time() - t, d["spots_total"], d["stats"]), d.get("warning", ""))

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("-")] or ["planted", "brute", "speed"]; ok = True
    if "planted" in a: ok &= planted(range(1, 5 if "-q" in sys.argv else 13))
    if "brute" in a: ok &= brute(range(1, 3 if "-q" in sys.argv else 7))
    if "speed" in a: speed()
    print("ALL GOOD" if ok else "DIFFERENCES FOUND"); sys.exit(0 if ok else 1)
