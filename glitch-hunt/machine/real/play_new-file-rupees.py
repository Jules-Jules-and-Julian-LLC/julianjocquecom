#!/usr/bin/env python3
"""leads/new-file-rupees.md in the real game: file 2's uncounted rupees are paid into file 1.

    MM_ROM=/path/to/your/game.z64 python3 play_new-file-rupees.py [--save DIR]

The real title screen, file menu, bank, owl statue and saving are used. The save memory starts empty; file 2 is made in the menu.
Written into memory: file 2's items, 600 rupees in the bank, the time and the walk to West Clock Town. Everything after that is buttons.
--save DIR keeps the start savestate and the buttons, outside this repository."""
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
for d in (HERE, os.path.join(HERE, "../emu"), os.path.join(HERE, "../search")): sys.path.insert(0, d)
from gameplay import FS, Navigator      # noqa: E402
from lab import INFO, INV, SAVE, Lab, Pad    # noqa: E402

FILE_NUM = SAVE + 0x3CA0


class Files(Lab):
    """The lab, plus the title screen and the file menu. vlog holds everything pressed, counted in video frames."""
    def __init__(self):
        super().__init__(state=None)
        self.vlog, real = [], self.ram.step
        def step(pad, frames=1):
            real(pad, frames)
            row = [pad.buttons, pad.stick_x, pad.stick_y, frames]
            if self.vlog and self.vlog[-1][:3] == row[:3]: self.vlog[-1][3] += frames
            else: self.vlog.append(row)
        self.ram.step = step
        self.nav = Navigator(self.ram, say=lambda *a: None)
    def vi(self, n): self.ram.step(Pad.of(""), n)
    def tap(self, buttons="", x=0, y=0): self.ram.step(Pad.of(buttons, x, y), 4); self.vi(8)
    def reset(self): self.emu.reset(); self.vlog.append(["RESET", 0, 0, 0]); self.vi(120)
    def counter(self): return self.u16(INFO + 0x16), self.s16(SAVE + 0x1018)        # shown, still to count
    def _menu(self, ptr): return {k: struct.unpack(">h", self.ram.read(ptr + o, 2))[0] for k, o in FS.items()}
    def to_menu(self):
        for _ in range(600):
            place, ptr = self.nav.where()
            if place == "file menu" and self._menu(ptr)["menuMode"] == 1 and self._menu(ptr)["configMode"] == 2: self.vi(20); return
            if place == "title": self.tap("START")
            self.vi(15)
        raise SystemExit("the file menu never came")
    def open_slot(self, slot):
        """Open file slot 0 or 1. An empty one is first given the name A."""
        self.to_menu()
        for _ in range(500):
            place, ptr = self.nav.where()
            if place != "file menu": break
            v = self._menu(ptr)
            if v["menuMode"] == 1 and v["configMode"] == 2:
                if v["buttonIndex"] == slot: self.tap("A")
                else: self.tap("", 0, -80 if v["buttonIndex"] < slot else 80)
            elif v["menuMode"] == 1 and v["configMode"] == 0x24:
                if v["newFileNameCharCount"] == 0: self.tap("B" if v["kbdButton"] == 4 else "A")
                else: self.tap("A" if v["kbdButton"] == 4 else "START")
            elif v["menuMode"] == 2 and v["selectMode"] == 3: self.tap("A")
            else: self.vi(10)
    def let_run(self, frames=1200):
        """Let the opened file play by itself until the rupees stop; return [(shown, left)] at the start and at the end."""
        first = None
        for _ in range(frames // 10):
            self.vi(10)
            if self.nav.where()[0] in ("cutscene", "text", "ready?") and first is None: first = self.counter()
            if first and self.counter()[1] == 0 and _ > 60: break
        return first, self.counter()

    # -- in the game
    def text(self): return self.g("play.msgCtx.currentTextId") if self.g("play.msgCtx.msgMode") else 0
    def mode(self): return self.g("play.msgCtx.msgMode")
    def until(self, test, limit=600, buttons=""):
        for i in range(limit):
            if test(): return True
            self.play(buttons if i % 6 == 0 else "", 1)
        return False
    def run_to(self, x, z, near=25, limit=400):
        for _ in range(limit):
            p = self.g("player.actor.world.pos")
            if math.hypot(p[0] - x, p[2] - z) < near: return True
            if self.mode(): self.until(lambda: not self.mode(), 300, "A")
            self.go(self.yaw_to(x, z), 1)
        return False


def withdraw(L, hundreds):
    L.play("A", 1); L.until(lambda: L.text() == 0x468 and L.mode() == 66, 200, "A"); L.wait(3)
    L.play("", 3, 0, -80); L.wait(4); L.until(lambda: L.text() == 0x46E, 300, "A"); L.wait(12)        # "withdraw"
    for _ in range(3): L.play("", 1, -80, 0); L.wait(4)
    for _ in range(hundreds): L.play("", 1, 0, 80); L.wait(4)
    L.until(lambda: L.counter()[1] > 0, 200, "A")
    L.until(lambda: not L.mode(), 200, "B")


def bank_to_owl_save(L, let_it_finish=False):
    """From the bank's window to the owl statue of South Clock Town, and save there. Returns the counter at the save."""
    for p in ((-1640, -460), (-1700, -575), (-1750, -690), (-1770, -840), (-1690, -1060), (-1300, -1095)): L.run_to(*p, near=45)
    for _ in range(100):
        if L.g("play.transitionTrigger"): break
        L.go(0x4000, 1)
    L.until(lambda: L.scene() == "SCENE_CLOCKTOWER" and L.g("play.gameplayFrames") > 10 and L.action() != "Player_Action_CsAction")
    if let_it_finish: L.until(lambda: L.counter()[1] == 0, 600)
    L.run_to(-575, -1099, near=12); L.go(0x4000, 2, mag=30)
    L.until(lambda: L.text() == 0xC01 and L.mode() == 66, 300, "A"); L.wait(2)
    L.play("", 3, 0, -80); L.wait(2); L.play("A", 1)                                                  # the second answer
    L.wait(2); return L.counter()


def main(save=None):
    L = Files()
    L.open_slot(1)                                                    # a new file in the second slot; the first stays empty
    L.nav.wait(0)
    while L.nav.where()[0] != "cutscene": L.vi(10)
    # written: the second file's belongings and place
    L.setup(day=1, clock="13:30", rupees=0, bank=600, wallet=2, flags={"59_04": 1, "31_04": 1, "15_20": 1})
    L.warp("WEST_CLOCK_TOWN", 0, settle=10); L.until(lambda: not L.mode(), 300, "A")
    for p in ((-1800, -1000), (-1750, -690), (-1700, -575), (-1640, -460), (-1606, -400)): L.run_to(*p)
    L.go(L.yaw_to(-1559, -438), 4, mag=30); L.wait(5)
    if save: L.save_file(os.path.join(save, "new-file-rupees.ghs"))
    start = L.save(); results = []
    for name, finish, reset in (("save while counting, then RESET", False, True), ("save while counting, no reset", False, False),
                                ("control: save after the counting has stopped", True, False)):
        L.load(start); L.vlog.clear()
        withdraw(L, 5); at_save = bank_to_owl_save(L, finish); rows = list(L.log)
        L.vi(400)
        if reset: L.reset()
        L.open_slot(0)
        file, (first, last) = L.u32(FILE_NUM) + 1, L.let_run()
        r = {"run": name, "file 2 at the save": {"rupees": at_save[0], "still to count": at_save[1]},
             "file 1, brand new": {"file": file, "first look": first, "in the end": last[0]}}
        vlog = [list(v) for v in L.vlog]
        L.reset(); L.open_slot(1); first, last = L.let_run()
        r["file 2, opened afterwards"] = last[0]
        results.append(r); print(" ", json.dumps(r), flush=True)
        if save and name.endswith("no reset"):
            json.dump(rows, open(os.path.join(save, "new-file-rupees.buttons.json"), "w"))
            json.dump(vlog, open(os.path.join(save, "new-file-rupees.videoframes.json"), "w"))
    got = [r["file 1, brand new"]["in the end"] for r in results]
    print("NEW FILE RUPEES:", "WORKS" if got[0] == got[1] == 99 and got[2] == 0 else "not as expected", "- rupees in the new file:", got)
    return results


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--save") + 1] if "--save" in sys.argv else None)
