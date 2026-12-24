#!/usr/bin/env python3
"""From power-on to the moment the player can walk, without anyone at the controller.

    from gameplay import reach_gameplay
    ok, info = reach_gameplay(ram, say=print)       # ram: ../search's adapter around emu.Emu

Works by looking, not by a fixed button list: every step reads from RAM where the game is (title screen, file
menu, name entry, cutscene, text box, playing) and presses what that place needs. It makes a new file named "A"
in the empty save memory, taps through text, and is done when pushing the stick in opposite directions leads to
different places; that trial is undone by reloading the state from before it. Where the facts come from: the decompilation
(z_en_mag.c for the title screen, z_file_choose_NES.c and z_file_nameset_NES.c for the menu, the offset
comments of struct FileSelectState in z_file_select.h).

NOT YET RUN ON THE GAME (no ROM). Tested against a scripted copy of the menu flow, test_gameplay.py.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SEARCH = os.path.join(os.path.dirname(HERE), "search")
if SEARCH not in sys.path:
    sys.path.insert(1, SEARCH)
from ramap import default_map                                                          # noqa: E402
from ramio import BTN_A, BTN_B, BTN_START, NEUTRAL, Pad, is_ram_ptr, u32               # noqa: E402
from snapshot import Snapshotter                                                       # noqa: E402

# struct FileSelectState (z_file_select.h), all s16
FS = {"buttonIndex": 0x24480, "menuMode": 0x24484, "configMode": 0x24486, "selectMode": 0x2448C,
      "kbdButton": 0x24510, "kbdX": 0x24518, "kbdY": 0x2451A, "newFileNameCharCount": 0x2451C}
MENU_CONFIG, MENU_SELECT = 1, 2                   # menuMode
CM_MAIN_MENU, CM_NAME_ENTRY = 0x02, 0x24          # configMode
SM_CONFIRM_FILE = 3                               # selectMode
KBD_END = 4
GAMEMODE_NORMAL, GAMEMODE_TITLE = 0, 1

PLACES = {"starting": "the console logo", "title": "the title screen", "file menu": "the file menu",
          "loading": "loading an area", "cutscene": "a cutscene", "text": "a text box", "paused": "the pause menu",
          "ready?": "an area where the player may be able to move"}


class Navigator:
    def __init__(self, ram, say=print, ramap=None):
        self.ram, self.say = ram, say
        self.m = ramap or default_map()
        self.sn = Snapshotter(ram, self.m)
        self.frames = 0
        self.menu_taps = 0

    # -- moving time -------------------------------------------------------------------------
    def wait(self, n, pad=NEUTRAL):
        self.ram.step(pad, frames=n)
        self.frames += n

    def tap(self, button):
        """Hold for 6 frames, let go for 6: the game samples the pad once per 1 to 3 frames."""
        self.wait(6, Pad(button))
        self.wait(6)

    # -- looking -----------------------------------------------------------------------------
    def rd(self, key, base=None):
        return self.m.read(self.ram, key, base)

    def player(self, play):
        """Address of the Player actor, 0 if there is none (yet)."""
        entry = play + self.m.off("play.actorCtx.actorLists") + 2 * self.m.size("ActorListEntry")
        first = struct.unpack(">iI", self.ram.read(entry, 8))[1]
        return first if is_ram_ptr(first) and first % 4 == 0 else 0

    def where(self):
        """(place, address of the running game state)"""
        play = self.sn.find_play()
        if play is None:
            gs = self.sn.find_game_state()
            return ("file menu" if gs["kind"] == "GAMESTATE_FILE_SELECT" else "starting"), gs["ptr"]
        if self.rd("save.gameMode") == GAMEMODE_TITLE:
            return "title", play
        if self.rd("play.transitionTrigger", play) != 0 or self.rd("play.transitionMode", play) != 0 or not self.player(play):
            return "loading", play
        if self.rd("play.pauseCtx.state", play) != 0:
            return "paused", play
        if self.rd("play.msgCtx.msgMode", play) != 0:
            return "text", play
        if self.rd("play.csCtx.state", play) != 0:
            return "cutscene", play
        return "ready?", play

    def can_walk(self, play):
        """Does the stick move the player? From the same moment, push it one way and then the opposite way: the
        emulator repeats exactly, so if the player ends up in two different places the stick was the cause. (That
        the player moves at all proves nothing: cutscenes move Link too.) Leaves the machine as it was."""
        before = self.ram.save_state()

        def end_of_push(x, y):
            self.ram.load_state(before)
            self.ram.step(Pad(0, x, y), frames=30)
            p = self.player(play) if self.sn.find_play() == play else 0
            return self.rd("player.actor.world.pos", p) if p else None
        moved = False
        for x, y in ((0, 80), (80, 0)):
            p, q = end_of_push(x, y), end_of_push(-x, -y)
            if p and q and ((p[0] - q[0]) ** 2 + (p[2] - q[2]) ** 2) ** 0.5 > 10.0:
                moved = True
                break
        self.ram.load_state(before)
        return moved

    # -- the file menu ------------------------------------------------------------------------
    def menu(self, fs):
        """One decision in the file menu. The first save slot is under the cursor when the menu opens."""
        v = {k: struct.unpack(">h", self.ram.read(fs + off, 2))[0] for k, off in FS.items()}
        if v["menuMode"] == MENU_CONFIG and v["configMode"] == CM_NAME_ENTRY:
            if v["newFileNameCharCount"] == 0:
                # START may already have moved the cursor to END; with an empty name B leads back to the menu
                self.tap(BTN_B if v["kbdButton"] == KBD_END else BTN_A)
            elif v["kbdButton"] != KBD_END:
                self.tap(BTN_START)                          # jumps to END
            else:
                self.tap(BTN_A)                              # confirms the name
        elif v["menuMode"] == MENU_CONFIG and v["configMode"] == CM_MAIN_MENU or \
                v["menuMode"] == MENU_SELECT and v["selectMode"] == SM_CONFIRM_FILE:
            self.tap(BTN_A)
        elif not (0 <= v["menuMode"] <= 2 and 0 <= v["configMode"] <= 0x2C and 0 <= v["selectMode"] <= 7):
            # the fields are not where the header says: fall back to a sequence that works blind
            self.menu_taps += 1
            self.tap((BTN_A, BTN_A, BTN_START, BTN_A, BTN_A, BTN_B)[self.menu_taps % 6])
        else:
            self.wait(10)                                    # an animation is running

    # -- the whole way --------------------------------------------------------------------------
    def go(self, max_frames=72000):
        last, last_said = None, 0
        while self.frames < max_frames:
            crash = getattr(self.ram, "crashed", lambda: None)()
            if crash:
                return False, "the game crashed on the way: %s" % crash
            place, ptr = self.where()
            if place != last or self.frames - last_said >= 3600:
                if place != last and self.frames - last_said < 120 and last is not None and place in ("loading", "text", "cutscene", "ready?"):
                    pass                                     # these alternate quickly; do not chatter
                else:
                    self.say("   %d:%02d game time: at %s" % (self.frames // 3600, self.frames // 60 % 60, PLACES[place]))
                    last_said = self.frames
                last = place
            if place == "title":
                self.tap(BTN_START)
                self.wait(20)
            elif place == "file menu":
                self.menu(ptr)
            elif place in ("text", "cutscene"):
                self.tap(BTN_A)
            elif place == "paused":
                self.tap(BTN_START)
                self.wait(30)
            elif place == "ready?":
                if self.can_walk(ptr):
                    # the trial looked 30 frames ahead and was undone: let that time pass and ask again, so that
                    # the state handed back is one where the player really has control already
                    self.wait(30)
                    place, ptr = self.where()
                    if place == "ready?" and self.can_walk(ptr):
                        return True, "the player can walk after %d:%02d of game time" % (self.frames // 3600, self.frames // 60 % 60)
                    continue
                self.tap(BTN_A)
                self.wait(30)
            else:
                self.wait(20)
        return False, "no control over the player within %d minutes of game time; the last place was %s" % (max_frames // 3600, PLACES[last])


def reach_gameplay(ram, say=print, max_frames=72000):
    """Drive the game from wherever it is to controllable play. Returns (True or False, plain explanation)."""
    return Navigator(ram, say).go(max_frames)
