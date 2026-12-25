#!/usr/bin/env python3
"""leads/reward-before-record.md in the real game: Koume's heart pieces, Madame Aroma's bottles, the bank's wallet.

    MM_ROM=/path/to/your/game.z64 python3 play_reward-before-record.py [koume|aroma|bank] [--save DIR]

Setting up writes memory (items, flags, time, place). From then on there are only buttons: talking, the whole boat ride with its
shooting, the ocarina songs and the walk back. --save DIR keeps the start savestates and the button rows, outside this repository."""
import json
import math
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lab import EQUIPS, INFO, INV, SAVE, Lab    # noqa: E402

SCORE = SAVE + 0x3F3A                    # the ride's points
NOTES = {"D": "CD", "L": "CL", "U": "CU", "R": "CR", "A": "A"}
SOARING, TIME = "DLUDLU", "RADRAD"


class Game(Lab):
    def by_id(self, ident):
        """First live actor with this id (0x168 Koume at the desk, 0x22F her target, 0x262 Aroma)."""
        base = self.play_ptr + self.map.off("play.actorCtx.actorLists")
        for c in range(12):
            a = self.u32(base + 12 * c + 4)
            while a:
                if self.u16(a) == ident: return a
                a = self.u32(a + 0x12C)
    def vec(self, a): return [self.f32(a + 4 * k) for k in range(3)]
    def text(self): return self.g("play.msgCtx.currentTextId") if self.g("play.msgCtx.msgMode") else 0
    def mode(self): return self.g("play.msgCtx.msgMode")
    def hearts(self): return self.u16(INFO + 0x10) // 16 * 4 + (self.u32(INV + 0x4C) >> 28)      # in quarters
    def rupees(self): return self.u16(INFO + 0x16) + self.s16(SAVE + 0x1018)
    def bottles(self): return sum(self.u8(INV + k) != 0xFF for k in range(18, 24))
    def until(self, test, limit=600, buttons=""):
        """Wait, tapping `buttons` every sixth update, until test() is true."""
        for i in range(limit):
            if test(): return True
            self.play(buttons if i % 6 == 0 else "", 1)
        return False
    def close_text(self): return self.until(lambda: not self.mode(), 400, "A")
    def far(self, x, z):
        p = self.g("player.actor.world.pos"); return math.hypot(p[0] - x, p[2] - z)
    def run_to(self, x, z, near=25, limit=500):
        """walk_to that also taps away what Tatl says on the way."""
        for _ in range(limit):
            if self.far(x, z) < near: return True
            if self.mode(): self.close_text()
            self.go(self.yaw_to(x, z), 1)
        return False
    def song(self, notes):
        for n in notes: self.play(NOTES[n], 2); self.wait(3)


# ------------------------------------------------------------------------------------------------------------------ Koume

def shoot(L, points):
    """The boat ride: B draws the bow, the stick aims at the target under Koume's broom. Stops shooting at `points`."""
    P, hold, pause, last = L.player, 0, 0, None
    def tilt(d, flip):                    # stick position that turns Link's view by about d
        s = int(math.acos(1 - min(abs(d), 1499) / 1500) * 0x8000 / math.pi / 200)
        return 0 if s == 0 else (min(s, 60) + 7) * (1 if (d > 0) != flip else -1)
    while L.scene() == "SCENE_20SICHITAI2" and L.g("play.transitionTrigger") == 0:
        m = L.by_id(0x22F)
        if not m or L.u16(SCORE) >= points: L.play("", 1); last = None; continue
        at, eye = L.vec(m + 0x1A4), L.vec(P + 0x3C)
        v = [a - b for a, b in zip(at, last)] if last else [0, 0, 0]; last = at
        t = math.dist(at, eye) / 150 + 1.5
        dx, dy, dz = (at[k] + v[k] * t - eye[k] for k in range(3))
        down = int(-math.atan2(dy, math.hypot(dx, dz)) * 0x8000 / math.pi) - L.s16(P + 0x48)
        side = (int(math.atan2(dx, dz) * 0x8000 / math.pi) - L.s16(P + 0x4A) + 0x8000) % 0x10000 - 0x8000
        if pause: pause -= 1; b = ""
        elif hold < 9: hold += 1; b = "B"
        elif abs(down) < 120 and abs(side) < 120 and not L.s16(m + 0x1A2): hold, pause, b = 0, 2, ""     # let go
        else: b = "B"
        L.play(b, 1, tilt(side, True), tilt(down, False))
    return L.u16(SCORE)


def ride(L, points):
    """Ask at the desk, take the ride, score, come back, and take the prize up to its last text."""
    L.run_to(100, -60); L.run_to(140, -147, near=44, limit=60); L.wait(3)
    L.until(lambda: L.g("play.transitionTrigger") != 0, 600, "A")
    L.until(lambda: L.scene() == "SCENE_20SICHITAI2" and L.g("play.transitionTrigger") == 0 and L.g("play.gameplayFrames") > 25)
    got = shoot(L, points)
    L.until(lambda: L.scene() == "SCENE_MAP_SHOP" and L.text() in (0x87C, 0x87D, 0x878, 0x87A))
    before = L.hearts(), L.rupees()
    L.until(lambda: L.text() and L.text() < 0x850, 300, "A")          # the text of the prize itself
    L.until(lambda: L.mode() == 66, 200, "A"); L.wait(6)
    return got, L.hearts() - before[0], L.rupees() - before[1]


def soar_and_return(L, at=4):
    """Close the prize text, take the ocarina out `at` updates later, fly to the swamp owl and walk back into the hut."""
    L.play("A", 1); L.wait(at - 1); L.play("CL", 1); L.wait(30)
    silent = L.text() not in (0x87E, 0x879)
    if not silent: return False
    L.song(SOARING)
    L.until(lambda: L.g("play.pauseCtx.state") == 23, 200)
    cursor = L.play_ptr + 0x16F70
    for _ in range(9):
        if L.u16(cursor) == 7: break                 # Southern Swamp
        L.play("", 2, 80, 0); L.wait(8)
    L.play("A", 2); L.wait(15); L.play("A", 2)
    L.until(lambda: L.scene() == "SCENE_20SICHITAI2" and L.g("play.gameplayFrames") > 40)
    L.close_text()
    L.run_to(-600, -300); L.run_to(-48, -230); L.run_to(-48, -120)
    for _ in range(300):                             # up the ladder
        p = L.g("player.actor.world.pos")
        if p[1] > 165: break
        if p[1] > 25: L.play("", 1, 0, 80)
        else: L.go(L.yaw_to(-48, -30), 1, mag=60)
    L.wait(15); L.run_to(-50, 45, near=15); L.go(0, 6, mag=40); L.wait(3); L.play("A", 1)
    L.until(lambda: L.scene() == "SCENE_MAP_SHOP" and L.g("play.gameplayFrames") > 40)
    L.close_text()
    return True


def koume(save=None):
    L = Game()
    L.setup(day=2, clock="10:00", hearts=3, rupees=50, c=("OCARINA_OF_TIME", "BOMB", "BOW"), flags={"12_08": 1, "20_02": 1, "26_40": 0})
    L.warp("TOURIST_INFORMATION", 0)
    if save: L.save_file(os.path.join(save, "reward-before-record.ghs"))
    start = L.save()
    out = {}
    for trick in (True, False):
        L.load(start); rows = []
        for points in (20, 21, 22) if trick else (20, 21):
            got = ride(L, points)
            if trick and points < 22: left = soar_and_return(L)
            else: left = False; L.play("A", 1); L.wait(10); L.close_text(); L.wait(5)      # let her talk
            rows.append({"points": got[0], "heart_pieces": got[1], "rupees": got[2], "marked_as_given": L.flag("26_40"), "left_by_song": left})
            print("  koume", "trick  " if trick else "control", rows[-1], "hearts now %.2f" % (L.hearts() / 4), L.time(), flush=True)
        out["trick" if trick else "control"] = rows
        if trick: log = L.log
    if save: json.dump(log, open(os.path.join(save, "reward-before-record.buttons.json"), "w"))
    a, b = out["trick"], out["control"]
    works = all(r["heart_pieces"] == 1 for r in a) and b[0]["heart_pieces"] == 1 and b[1]["heart_pieces"] == 0
    print("KOUME:", "WORKS" if works else "does not work", "- heart pieces with the trick %d in %d rides, without %d in %d" % (
        sum(r["heart_pieces"] for r in a), len(a), sum(r["heart_pieces"] for r in b), len(b)))
    return works, out


# ------------------------------------------------------------------------------------------------------------------ Aroma

def letter_in_hand(L):
    """Written by memory at the start of each of the two cycles: the Letter to Mama on C-Right, and the third evening."""
    L.w8(INV + 11, L.items["LETTER_MAMA"])
    for form in range(4): L.w8(EQUIPS + 4 * form + 3, L.items["LETTER_MAMA"]); L.w8(EQUIPS + 0x10 + 4 * form + 3, 11)
    L.clock(3, "19:00")
    L.warp("MILK_BAR", 0)


def deliver(L):
    """Down the stairs to Madame Aroma, mask on, give the letter, up to the last text of her reward."""
    L.close_text()
    for p in ((-220, 190), (-220, -110), (-100, -110), (-20, 0), (35, 35)): L.run_to(*p, near=20)
    if L.g("player.currentMask") != 2: L.play("CD", 1); L.wait(20)                       # Kafei's Mask
    L.go(L.yaw_to(61, 35), 6, mag=40)
    L.until(lambda: L.text() == 0xFF, 200, "A"); L.wait(10)
    before = L.bottles(), L.rupees()
    L.play("CR", 1)
    L.until(lambda: L.text() == 0x2B1F, 200, "A")
    L.until(lambda: L.text() and L.text() != 0x2B1F, 200, "A")
    L.until(lambda: L.mode() == 66, 200, "A"); L.wait(6)
    extra = False
    L.play("A", 1); L.wait(12)
    if L.text() == 0x2161:                                                               # "noted in the Bombers' Notebook"
        L.until(lambda: L.mode() == 66, 200, "A"); L.wait(6); extra = True
    return L.bottles() - before[0], L.rupees() - before[1], extra


def song_of_time(L):
    L.wait(30); L.song(TIME)
    L.wait(40); L.until(lambda: L.u32(SAVE + 0x18) == 1 and L.scene() == "SCENE_CLOCKTOWER" and L.g("play.gameplayFrames") > 20, 1600, "A")
    L.until(lambda: L.action() == "Player_Action_Idle" and not L.mode(), 1000, "A"); L.wait(20)


def aroma(save=None):
    L = Game()
    L.setup(day=3, clock="19:00", rupees=50, c=("OCARINA_OF_TIME", "MASK_KAFEIS_MASK", "BOMB"),
            items={18: "BOTTLE", 19: "NONE", 20: "NONE", 21: "NONE", 22: "NONE", 23: "NONE"}, flags={"57_08": 0, "57_04": 0})
    L.w16(INFO + 6, 3)                       # not Link's very first Song of Time (that one has its own long scene, as a Deku)
    letter_in_hand(L)
    if save: L.save_file(os.path.join(save, "reward-before-record-aroma.ghs"))
    start = L.save(); out = {}
    for trick in (True, False):
        L.load(start); rows = []
        for cycle in (1, 2):
            if cycle == 2:
                if trick and save:
                    json.dump(L.log, open(os.path.join(save, "reward-before-record-aroma.buttons.json"), "w"))
                letter_in_hand(L)
                if trick and save: L.save_file(os.path.join(save, "reward-before-record-aroma-cycle2.ghs"))
                L.log = []
            bottles, rupees, extra = deliver(L)
            if trick: L.play("A", 1); L.wait(3); L.play("CL", 1)
            else: L.close_text(); L.wait(5); L.close_text(); L.play("CL", 1)
            rows.append({"cycle": cycle, "bottles": bottles, "rupees": rupees, "notebook_text_after_it": extra, "marked_as_given": L.flag("57_08")})
            if cycle == 1: song_of_time(L)
            rows[-1]["bottles_owned_now"] = L.bottles(); rows[-1]["place"] = L.scene()[6:]
            print("  aroma", "trick  " if trick else "control", rows[-1], L.time(), flush=True)
        if trick and save: json.dump(L.log, open(os.path.join(save, "reward-before-record-aroma-cycle2.buttons.json"), "w"))
        out["trick" if trick else "control"] = rows
    a, b = out["trick"], out["control"]
    works = [r["bottles"] for r in a] == [1, 1] and [r["bottles"] for r in b] == [1, 0]
    print("AROMA:", "WORKS" if works else "does not work", "- bottles in two cycles: with the trick %d, without %d" % (
        sum(r["bottles"] for r in a), sum(r["bottles"] for r in b)))
    return works, out


# ------------------------------------------------------------------------------------------------------------------ the bank

BANKER, POSTMAN, WALLET_MARK = 0x177, 0x1D5, "10_08"
WALLETS = ("Child's Wallet", "Adult's Wallet", "Giant's Wallet")


def apart(L, ident):
    a, b = L.vec(L.player + 0x24), L.vec(L.by_id(ident) + 0x24)
    return math.hypot(a[0] - b[0], a[2] - b[2])


def to_the_bank(L):
    """From the gate to Termina Field down to the banker's window."""
    L.close_text()
    for p in ((-1800, -1000), (-1750, -690), (-1700, -575), (-1640, -460), (-1606, -400)): L.run_to(*p, near=20)
    L.go(L.yaw_to(-1559, -438), 4, mag=30); L.wait(5)


def enter_amount(L):
    L.wait(12)
    for _ in range(6): L.play("", 1, 0, 80); L.wait(4)          # stick up: 1, 2, 3 ...


def withdraw(L):
    """At the window, nobody else near: take a few rupees out."""
    L.play("A", 1); L.until(lambda: L.text() == 0x468 and L.mode() == 66, 200, "A"); L.wait(3)
    L.play("", 3, 0, -80); L.wait(4); L.until(lambda: L.text() == 0x46E, 300, "A"); enter_amount(L)
    L.until(lambda: L.text() == 0x468, 300, "A"); L.wait(20)
    L.until(lambda: not L.mode(), 300, "B"); L.wait(10)


def deposit_past_200(L):
    """The banker is talking: pay a few rupees in, up to the text of the reward."""
    L.until(lambda: L.text() == 0x450, 500, "A"); enter_amount(L)
    L.until(lambda: L.text() and L.text() < 0x100, 400, "A"); L.until(lambda: L.mode() == 66, 200, "A"); L.wait(6)
    return L.text()


def bank(save=None):
    L = Game()
    L.setup(day=1, clock="11:30", rupees=100, bank=195, wallet=0, flags={WALLET_MARK: 0, "59_40": 0}, c=("OCARINA_OF_TIME", "BOMB", "BOW"))
    L.w16(INFO + 6, 3)
    L.warp("WEST_CLOCK_TOWN", 0, settle=10)
    if save: L.save_file(os.path.join(save, "reward-before-record-bank.ghs"))
    start = L.save(); out = {}
    for trick in (True, False):
        L.load(start); rows = []
        for cycle in (1, 2):
            if cycle == 2:                                        # written: the walk from the Clock Tower, and the hours until 11:30
                L.clock(1, "11:30"); L.warp("WEST_CLOCK_TOWN", 0, settle=10); L.log = []
                if trick and save: L.save_file(os.path.join(save, "reward-before-record-bank-cycle2.ghs"))
            to_the_bank(L)
            if cycle == 2: withdraw(L); to_the_bank(L) if apart(L, BANKER) > 62 else None
            before = L.u32(INFO + 0xEB8)
            if trick and cycle == 1:
                L.until(lambda: apart(L, POSTMAN) < 150, 900)     # he comes running up from the south at 11:48
                L.play("Z", 3)
                while apart(L, POSTMAN) >= 38: L.play("Z", 1)
                row = {"postman_away": round(apart(L, POSTMAN)), "banker_away": round(apart(L, BANKER))}
                L.play("Z A", 1); L.play("Z", 3)
            else: row = {}; L.play("A", 1)
            text = deposit_past_200(L)
            wallet = L.u32(INV + 0x48) >> 12 & 3
            row = dict(cycle=cycle, bank_before=before, bank_after=L.u32(INFO + 0xEB8), got={8: "Adult's Wallet", 9: "Giant's Wallet"}.get(text, "rupees"),
                       wallet_now=WALLETS[wallet], **row)
            L.play("A", 1); L.wait(10)
            if cycle == 1:
                L.close_text(); row["marked_as_given"] = L.flag(WALLET_MARK)
                for p in ((-1700, -575), (-1750, -690), (-1800, -900)): L.run_to(*p, near=30)
                row["mark_after_walking_off"] = L.flag(WALLET_MARK); row["time"] = L.time()
                L.play("CL", 1); song_of_time(L)
                if trick and save: json.dump(L.log, open(os.path.join(save, "reward-before-record-bank.buttons.json"), "w"))
            rows.append(row); print("  bank ", "trick  " if trick else "control", row, flush=True)
        if trick and save: json.dump(L.log, open(os.path.join(save, "reward-before-record-bank-cycle2.buttons.json"), "w"))
        out["trick" if trick else "control"] = rows
    works = out["trick"][1]["got"] == "Giant's Wallet" and out["control"][1]["got"] != "Giant's Wallet"
    print("BANK:", "WORKS" if works else "does not work", "- second cycle: with the trick %s, without %s" % (out["trick"][1]["got"], out["control"][1]["got"]))
    return works, out


if __name__ == "__main__":
    save = sys.argv[sys.argv.index("--save") + 1] if "--save" in sys.argv else None
    parts = {"koume": koume, "aroma": aroma, "bank": bank}
    chosen = [p for p in parts if p in sys.argv[1:2]]
    if chosen: parts[chosen[0]](save)
    else:                                            # one emulator per process
        for which in parts: subprocess.run([sys.executable, __file__, which] + sys.argv[1:], check=True)
