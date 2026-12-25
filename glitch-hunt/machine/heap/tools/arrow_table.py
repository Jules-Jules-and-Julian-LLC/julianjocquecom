#!/usr/bin/env python3
"""Run build/holes over every room change of every scene file and write results/arrow_deletes.md:
which actor lands exactly on the address of a freed Fire/Ice Arrow flame, how often, and why deleting it would matter.
usage: arrow_table.py [scene.txt ...]   (run ./build.sh first)"""
import glob, os, re, subprocess, sys
H = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# id -> (value 0-100, why deleting it matters). From the source; "?" = the consequence in play was not checked.
WHY = {
 0x05: (80, "door: its collision goes with it, so a locked, timed or one-way doorway is no longer blocked"),
 0x1E: (85, "shutter door (barred, locked or boss door): its collision goes with it"),
 0x18: (70, "loading plane: walking through no longer loads the other room"),
 0x15A: (75, "clock actor: it is the one that runs the 6 o'clock day/night change, so none happens until another room or scene brings it back (?)"),
 0x1A0: (75, "Deku Palace gate guard: the way in is no longer blocked for human Link (?)"),
 0x17A: (55, "patrolling palace guard: one less guard that can throw Link out"),
 0x0FC: (60, "bronze boulder: path opens without Goron punches"),
 0x092: (50, "bombable rock: path opens without a bomb"),
 0x28D: (55, "bombable wall: opens without a bomb"),
 0x1A8: (60, "Big Octo: path opens without the boat cruise shots"),
 0x1E3: (45, "gravestone: moves out of the way without its puzzle (?)"),
 0x212: (45, "ring of Stalchildren around a grave: gone without the Captain's Hat (?)"),
 0x1F0: (35, "post on the Captain Keeta race course: gone"),
 0x28F: (30, "Captain Keeta: gone, no fight (and no chest?)"),
 0x162: (40, "ring of flames: gone (?)"),
 0x11B: (30, "flame/Stalchild spawner: gone"),
 0x15B: (55, "Bad Bat, an enemy: deleting the last enemy of a room counts as clearing it"),
 0x0ED: (50, "Stalchild, an enemy: deleting the last enemy of a room counts as clearing it"),
 0x03B: (45, "Mad Scrub, an enemy: deleting the last enemy of a room counts as clearing it"),
 0x024: (45, "Skulltula, an enemy: deleting the last enemy of a room counts as clearing it"),
 0x006: (5, "chest: gone (a loss)"), 0x055: (10, "grotto hole: gone"), 0x124: (10, "the astronomer: gone, no moon scene"),
 0x283: (5, "Moon's Tear: gone"), 0x0CA: (5, "scarecrow: gone"), 0x13C: (10, "platform/elevator: gone"), 0x186: (10, "water surface effect: gone"),
}
WATER = {"Deku Palace (English)": "yes (moat and garden pools)", "Observatory (English)": "yes (Bombers' hideout sewer)", "BtG": "not known from the lists", "Graveyard Night 1": "not known from the lists"}
def run(scene, room, size, ev, mx):
    out = subprocess.run([f"{H}/build/holes", scene, str(room), "--size", size, "--max", str(mx), "--tsv", *ev], capture_output=True, text=True, cwd=H).stdout
    return [l.split("\t") for l in out.splitlines()]
def main():
    files = sys.argv[1:] or sorted(glob.glob(f"{H}/data/scenes/*.txt"))
    rows, drops = {}, []
    for f in files:
        t = open(f).read(); links = {tuple(map(int, m)) for m in re.findall(r"^trans \w+ (\d+) (\d+) ", t, re.M)}
        nroom = sorted({int(x) for x in re.findall(r"^room (\d+)", t, re.M)}); mx = 3 if "Palace" in t else 4
        for size in ("264", "164"):
            for a, b in sorted({(a, b) for a, b in links} | {(b, a) for a, b in links}):
                spawner = bool(re.search(r"^room %d$(?:\n(?!room).*)*?^act \w+ \S+ [1-9]" % b, t, re.M))
                for ev in [["--to", str(b)]] + ([["--to", str(b), "--spawners"]] if spawner else []):
                    for r in run(f, a, size, ev, mx):
                        if r[3] != str(len(ev) - 1 if len(ev) > 2 else 1) and len(ev) > 2 and r[3] != "2": continue
                        if len(ev) > 2 and r[3] != "2": continue
                        k = (r[0], a, b, size, len(ev) > 2, r[5], r[6], r[7], r[8] == "0", r[10])
                        rows[k] = rows.get(k, 0) + float(r[4])
            for a in nroom:
                for ev, nm in ((["--drop"], "item drop"), (["--bomb"], "bomb placed"), (["--bomb", "--explode"], "bomb placed, then its explosion cloud"), (["--hook"], "hookshot drawn")):
                    for r in run(f, a, size, ev, mx):
                        if r[3] == str(len(ev)) and r[8] == "0" and r[7] == "2": drops.append((r[0], a, size, nm, r[6], float(r[4])))
    return rows, drops
if __name__ == "__main__":
    rows, drops = main()
    best = []
    for (sc, a, b, size, sp, id_, nm, kind, exact, tag), pc in rows.items():
        if not exact or kind != "2" or id_ == "FFF" or pc < 0.3: continue
        v, why = WHY.get(int(id_, 16), (0, ""))
        best.append((v, pc, sc, a, b, size, sp, id_, nm, tag, why))
    best.sort(key=lambda r: (-r[0], -r[1]))
    import json
    json.dump([dict(value=v, percent=round(p, 1), scene=sc, from_room=a, to_room=b, freed_size="0x" + s, spawners_fired=sp, actor_id=i, actor=n, note=t, why=w) for v, p, sc, a, b, s, sp, i, n, t, w in best],
              open(f"{H}/results/arrow_deletes.json", "w"), indent=0)
    for r in best[:60]: print("%3d %5.1f%% %-24s %d>%d 0x%s %s %s %s %s" % (r[0], r[1], r[2], r[3], r[4], r[5], "spawners" if r[6] else "", r[7], r[8], r[9]))
    print("rows", len(best)); print(*sorted(drops)[:80], sep="\n")
