#!/usr/bin/env python3
"""Test of gameplay.py against a scripted copy of the menu flow (python3 test_gameplay.py).

STAND-IN, NOT THE GAME: FakeMenus is ../search's made-up RAM image plus a small state machine that repeats what
the decompilation says the title screen, file menu and name entry do with button presses. It shows that the
navigator finds its way through that flow and out of its dead ends; whether the real game behaves like the
source says is only known once a ROM runs.
"""
import struct
import sys

import gameplay as G                      # puts ../search on the path
from fakegame import HEAP, FakeGame       # noqa: E402
from ramio import BTN_A, BTN_B, BTN_START, w32

FS_SIZE = 0x24540


class FakeMenus(FakeGame):
    """States: logo -> title -> menu -> (name entry) -> menu -> confirm -> cutscene with text -> playing."""

    def __init__(self, lag=0, cutscene=900, garbled=False):
        super().__init__()
        m, ram = self.m, self.ram
        self.place, self.t, self.prev, self.saved, self.name, self.garbled = "logo", 0, 0, False, 0, garbled
        self.cutscene, self.lag, self.trace = cutscene, lag, []
        row = m.symbols["gGameStateOverlayTable"] + m.size("GameStateOverlay") * m.enums["gamestate"]["GAMESTATE_FILE_SELECT"]
        m.write(ram, "gamestate_overlay.destroy", 0x80813C60, row)
        m.write(ram, "gamestate_overlay.instanceSize", FS_SIZE, row)
        self.play_image = ram.read(self.play - 0x10, 0x10 + m.size("PlayState"))
        self.fs = self.play                                # the next game state reuses the same block
        self.leave_play()

    def leave_play(self):
        self.ram.write(self.play - 0x10, bytes(FS_SIZE + 0x40))
        n1, size = self.play - 0x10, (FS_SIZE + 0xF) & ~0xF
        self._write_node(n1, 0, size, n1 + 0x10 + size, HEAP)
        self._write_node(n1 + 0x10 + size, 1, 0x1000, 0, n1)
        self.m.write(self.ram, "play.state.destroy", 0x11111111, self.play)

    def enter_play(self, mode):
        self.ram.write(self.play - 0x10, self.play_image)
        after = self.play - 0x10 + 0x10 + ((self.m.size("PlayState") + 0xF) & ~0xF)
        self._write_node(after, 1, 0x1000, 0, self.play - 0x10)
        self.set("save.gameMode", mode)

    def fsw(self, **kv):
        for k, v in kv.items():
            self.ram.write(self.fs + G.FS[k], struct.pack(">h", v + (0x4000 if self.garbled else 0)))

    def go(self, place):
        self.place, self.t = place, 0
        self.trace.append(place)

    def world(self, ram, pad, frame):
        self.t += 1
        cur = pad.buttons
        if self.t % (1 + self.lag):                        # the game looks at the pad every (1 + lag)-th frame only
            return self._advance(ram, pad, frame, 0)
        press, self.prev = cur & ~self.prev, cur
        self._advance(ram, pad, frame, press)

    def _advance(self, ram, pad, frame, press):
        p, t = self.place, self.t
        a, b, s = press & BTN_A, press & BTN_B, press & BTN_START
        if p == "logo" and t > 200:
            self.enter_play(1); self.go("title")
        elif p == "title" and t > 100 and (a or b or s):
            self.leave_play()
            self.m.write(ram, "play.state.destroy", 0x80813C60, self.play)
            self.fsw(menuMode=1, configMode=0, selectMode=0, buttonIndex=0, kbdButton=99, kbdX=0, kbdY=0, newFileNameCharCount=0)
            self.go("fade in")
        elif p == "fade in" and t > 40:
            self.fsw(menuMode=1, configMode=2); self.go("main menu")
        elif p == "main menu":
            if b:
                self.enter_play(1); self.go("title")
            elif a or s:
                if self.saved:
                    self.fsw(menuMode=2, selectMode=0); self.go("to confirm")
                else:
                    self.name = 0
                    self.fsw(configMode=0x22, kbdButton=99, newFileNameCharCount=0); self.go("to name entry")
        elif p == "to name entry" and t > 30:
            self.fsw(configMode=0x24, kbdX=0, kbdY=0, kbdButton=99); self.end = False; self.go("name entry")
        elif p == "name entry":
            if s:
                self.end = True; self.fsw(kbdY=5, kbdX=4, kbdButton=4)
            elif b:
                self.name -= 1
                if self.name < 0:
                    self.name = 0; self.fsw(configMode=0x26); self.go("back to menu")
                self.fsw(newFileNameCharCount=self.name)
            elif a and not self.end:
                self.name = min(self.name + 1, 7); self.fsw(newFileNameCharCount=self.name)
            elif a and self.name:
                self.saved = True; self.fsw(configMode=0x25); self.go("writing the file")
        elif p in ("writing the file", "back to menu") and t > 60:
            self.fsw(configMode=2); self.go("main menu")
        elif p == "to confirm" and t > 40:
            self.fsw(selectMode=3); self.go("confirm")
        elif p == "confirm" and (a or s):
            self.enter_play(0)
            self.set("play.transitionTrigger", -20); self.set("play.csCtx.state", 3); self.frozen = True
            self.go("opening")
        elif p == "opening":
            if t == 60:
                self.set("play.transitionTrigger", 0)
            if t > self.cutscene:
                self.set("play.csCtx.state", 0); self.set("play.msgCtx.msgMode", 6); self.go("text")
        elif p == "text" and a:
            self.set("play.msgCtx.msgMode", 0); self.go("held still")     # no text, no cutscene, but no control yet
        elif p == "held still" and t > 300:
            self.go("carried")
        elif p == "carried":                               # the game walks Link along: he moves, but not by the stick
            x, y, z = self.get("player.actor.world.pos")
            self.set("player.actor.world.pos", (min(x + 0.5, 300.0), y, z))
            if t > 400:
                self.frozen = False; self.go("playing")
        if p in ("title", "opening", "text", "held still", "carried", "playing"):
            super().world(ram, pad, frame)


class Saves(dict):
    pass


def with_states(g):
    """FakeRam savestates cover RAM only; let them cover the state machine too."""
    ram, keys = g.ram, ("place", "t", "prev", "saved", "name", "frozen")
    save, load = ram.save_state, ram.load_state
    ram.save_state = lambda: (save(), {k: getattr(g, k) for k in keys})
    ram.load_state = lambda s: (load(s[0]), [setattr(g, k, v) for k, v in s[1].items()])
    return ram


def main():
    fails = 0
    for name, kw in (("game looks at the pad every frame", {}), ("every third frame", {"lag": 2}),
                     ("long opening", {"cutscene": 12000}), ("menu fields not where the header says", {"garbled": True})):
        g = FakeMenus(**kw)
        said = []
        ok, info = G.reach_gameplay(with_states(g), say=said.append, max_frames=60000)
        good = ok and g.place == "playing" and g.saved
        print("%s  %s: %s" % ("ok  " if good else "FAIL", name, info if ok else info + " / went " + " > ".join(g.trace[-8:])))
        fails += not good
    print("\n".join(said))
    # dead ends: START pressed first in the name entry (cursor on END, empty name); a game that never gives control
    g = FakeMenus(); ram = with_states(g)
    nav = G.Navigator(ram, say=lambda s: None)
    g.enter_play(1); g.go("title"); g.t = 500
    ram.step(G.Pad(BTN_START)); ram.step(frames=100)
    ram.step(G.Pad(BTN_A)); ram.step(frames=50)
    ram.step(G.Pad(BTN_START)); ram.step(frames=5)
    stuck = g.place == "name entry" and g.end and g.name == 0
    ok, info = nav.go(40000)
    print("%s  gets out of the empty-name dead end: %s" % ("ok  " if ok and stuck else "FAIL", info)); fails += not (ok and stuck)
    g = FakeMenus(cutscene=10 ** 9)
    ok, info = G.reach_gameplay(with_states(g), say=lambda s: None, max_frames=5000)
    print("%s  gives up with an explanation when control never comes: %s" % ("ok  " if not ok else "FAIL", info)); fails += ok
    print("GAMEPLAY NAVIGATION (stand-in):", "ALL PASS" if not fails else "%d FAILED" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
