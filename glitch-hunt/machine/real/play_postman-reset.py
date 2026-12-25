#!/usr/bin/env python3
"""The postman part of leads/day-three-retries.md in the real game: owl save + RESET and his hat is ready an hour earlier.

    MM_ROM=/path/to/your/game.z64 python3 play_postman-reset.py [--save DIR]

Written into memory: items (Letter to Mama on C-Down, no Postman's Hat), the third day 18:05, the quest marks at "letter not handed over", and
Link's place inside the post office door. Everything after that is buttons: giving the letter, the way to the owl statue, saving, RESET, the
title screen, opening the file, walking to East Clock Town and talking to the postman."""
import importlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lab import INV, STATE               # noqa: E402
Files = importlib.import_module("play_new-file-rupees").Files        # the lab plus the title screen and the file menu

STEPS = ("86_01", "85_80", "89_08", "89_40", "90_01")       # letter handed over, in the Milk Bar, delivered, hat ready, over
LEFT_AT = 0x801F4E78                                        # the plain variable: when the postman set out
TO_THE_GATE = ((-620, -1240), (-575, -1270), (-60, -1280), (-20, -1240), (-20, -1040), (180, -830), (280, -780))


def postman(L):
    a = L.u32(L.play_ptr + L.map.off("play.actorCtx.actorLists") + 12 * 4 + 4)
    while a:
        if L.u16(a) == 0x1D5: return a
        a = L.u32(a + 0x12C)


def leave(L, x, z, limit=120, buttons=""):
    """Keep running towards a spot until the next area starts to load."""
    for i in range(limit):
        if L.g("play.transitionTrigger"): break
        L.go(L.yaw_to(x, z), 1, buttons if i % 6 == 0 else "")
    old = L.scene()
    L.until(lambda: L.scene() != old and L.g("play.transitionTrigger") == 0 and L.g("play.gameplayFrames") > 10)


def letter_to_owl(L):
    """Hand over the letter, walk to the owl statue in South Clock Town."""
    for p in ((-125, 110), (-125, 0), (0, -70)): L.run_to(*p, near=20, limit=80)
    L.run_to(32, -165, near=50, limit=40)
    L.until(lambda: L.text() == 0xFF, 300, "A"); L.until(lambda: L.mode() == 66, 60); L.wait(10); L.play("CD", 1)
    L.until(lambda: L.flag("86_01"), 400, "A"); L.until(lambda: not L.mode(), 100, "A")
    given = L.time(); L.since = L.frames()
    for p in ((-125, 0), (-125, 110), (-10, 230)): L.run_to(*p, near=25, limit=90)
    leave(L, -10, 340, 60, "A")
    L.run_to(-1500, -1150); L.run_to(-1300, -1095); leave(L, -900, -1095)
    L.run_to(-575, -1099, near=12); L.go(0x4000, 2, mag=30)
    return given


def owl_save(L, reset):
    L.until(lambda: L.text() == 0xC01 and L.mode() == 66, 300, "A"); L.wait(2)
    L.play("", 3, 0, -80); L.wait(2); L.play("A", 1)
    when = L.time()
    L.until(lambda: L.mode() == 79, 100); L.vi(60)           # "saving" is over; now the screen fades to the title by itself
    if reset: L.reset()
    else: L.vi(340)
    return when


def hat(L, out, since):
    """From the owl statue to East Clock Town, wait for the postman, take the hat."""
    for p in TO_THE_GATE: L.run_to(*p, near=30)
    leave(L, 400, -775)
    L.run_to(940, -780); L.run_to(1000, -850)
    L.until(lambda: L.flag("89_40"), 4000)
    out["he is ready at"] = L.time()
    out["seconds since the letter, menus included"] = round((L.frames() - since) / 60)
    out["his hat's owner stands at"] = [round(L.f32(postman(L) + 0x24 + 4 * k)) for k in range(3)] if postman(L) else None
    for _ in range(600):                                     # go to him and talk
        a = postman(L)
        if L.mode() or not a: break
        x, z = L.f32(a + 0x24), L.f32(a + 0x2C); p = L.g("player.actor.world.pos")
        near = abs(p[0] - x) + abs(p[2] - z) < 60
        if near: L.play("A", 1); L.wait(3)
        else: L.go(L.yaw_to(x, z), 1)
    L.until(lambda: L.u8(INV + 24) != 0xFF, 600, "A")
    out["Link has the hat at"] = L.time() if L.u8(INV + 24) != 0xFF else "never"


class Counting(Files):
    def frames(self): return sum(r[3] for r in self.vlog)    # video frames, 60 a second


def main(save=None):
    L = Counting(); L.ram.load_state_file(STATE)
    L.setup(day=3, clock="18:05", c=("OCARINA_OF_TIME", "LETTER_MAMA", "BOMB"), items={11: "LETTER_MAMA", 24: "NONE"},
            flags={**{s: 0 for s in STEPS}, "59_04": 1, "31_04": 1, "15_20": 1})
    L.warp("POST_OFFICE", 0); L.until(lambda: not L.mode(), 300, "A")
    if save: L.save_file(os.path.join(save, "postman-reset.ghs"))
    start, results = L.save(), []
    for name, saving, reset in (("owl save, then RESET", True, True), ("owl save, no RESET", True, False), ("no owl save at all", False, False)):
        L.load(start); L.vlog.clear(); out = {"run": name, "letter handed over at": letter_to_owl(L)}
        if saving:
            out["saved at"] = owl_save(L, reset)
            if save and reset: json.dump(L.log, open(os.path.join(save, "postman-reset.buttons.json"), "w"))
            L.open_slot(0)
            while L.nav.where()[0] not in ("ready?", "text"): L.vi(3)
            L.until(lambda: L.g("play.transitionTrigger") == 0 and L.g("play.gameplayFrames") > 10)
            out["loaded at"], out["the game thinks he left at"] = L.time(), "%02d:%02d" % divmod(L.u16(LEFT_AT) * 1440 // 65536, 60)
        hat(L, out, L.since); results.append(out); print(" ", json.dumps(out), flush=True)
        if save and reset: json.dump(L.vlog, open(os.path.join(save, "postman-reset.videoframes.json"), "w"))
    return results


if __name__ == "__main__":
    r = main(sys.argv[sys.argv.index("--save") + 1] if "--save" in sys.argv else None)
    t = [(lambda s: int(s[6:8]) * 60 + int(s[9:11]))(x["he is ready at"]) for x in r]
    print("POSTMAN:", "WORKS" if t[0] + 60 < min(t[1:]) else "not as expected", "- hat ready at", ", ".join("%s (%s)" % (x["he is ready at"][6:], x["run"]) for x in r))
