#!/usr/bin/env python3
"""Great Bay Temple: keep the ocarina on C-Right the whole time, so it does not have to be fetched again after Gyorg.

NOT A ROUTE SAVE. It works inside the temple, but the game cannot be finished that way: after the Oath to Order the giants' scene is
played in Termina Field, and that area loads its first-cycle version when inventory slot 0 is not the ocarina. No scene, no moon.

The route puts the empty bottle on the button that holds the only ocarina, and gets a new ocarina from the fairy chest in the first
room (four torches, chest scene, milk, hookshot trick, swim). Here the ocarina stays on C-Right. The empty bottle goes over the milk
button instead, in a pause on the first update after the drink (the route already does that once, in Snowhead).

    MM_ROM=/path/to/your/game.z64 python3 play_gbt-keep-ocarina.py [--save]

1 the compass chest gives the Light Arrow while the ocarina stays on C-Right       control: the same without that pause
2 the double hookshot float of the pump jump is the same with the ocarina kept      control: the route's equips
3 what fetching the ocarina again costs, and what the extra pauses cost
4 Oath to Order on the clock tower with only the ocarina on C-Right              control: the ocarina in its slot as well
Setting up writes memory (items, place). After "start" there are only buttons."""
import json, math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE)); sys.dont_write_bytecode = True
from more import EQUIPS, INFO, INV, SAVE, Lab2

DEBUG = "--debug" in sys.argv
SAVING = "--save" in sys.argv
if not SAVING: sys.argv = sys.argv[:1]
NAME, HOOK, OCARINA, LIGHT, BOTTLE = "nmg-gbt-keep-ocarina", 0x3D, 0, 4, 0x12


def tilt(d, flip):
    s = int(math.acos(1 - min(abs(d), 1499) / 1500) * 0x8000 / math.pi / 200)
    return 0 if s == 0 else (min(s, 60) + 7) * (1 if (d > 0) != flip else -1)


class Game(Lab2):
    def __init__(self): super().__init__(); self.pc = self.play_ptr + self.map.off("play.pauseCtx.state") - 0x1EC
    def slot(self, k): return self.u8(INV + k)
    def c(self): return [self.u8(EQUIPS + 1 + k) for k in range(3)]
    def hooks(self): return sum(self.u16(a[1]) == HOOK for a in self.actors())
    def on_c(self, k, item, slot): self.w8(EQUIPS + 1 + k, self.item(item)); self.w8(EQUIPS + 0x11 + k, slot)
    def busy(self): return self.g("play.msgCtx.msgMode") or self.g("player.csAction") or self.action() in ("Player_Action_Talk", "Player_Action_35")
    def clear(self, limit=500):
        quiet = 0
        for i in range(limit):
            if self.busy(): self.play("A" if i % 4 == 0 else "", 1); quiet = 0
            else: self.wait(1); quiet += 1
            if quiet > 10: return

    # -- the runner's things at this point of the route (memory)
    def runner(self, c):
        self.setup(day=2, clock="12:00", form="human", hearts=6, c=("HOOKSHOT", "BOMB", "BOW"), ammo=10)
        self.w8(INFO + 0x1C, 0); self.w8(INFO + 0x15, 0x30); self.w8(INFO + 0x14, 1)                   # no magic bar, a full 0x30 written behind it
        self.warp("GREAT_BAY_TEMPLE", 0); self.clear()
        bag = {0: "MILK_BOTTLE", 1: "BOW", 3: "BOTTLE", 6: "BOMB", 7: "BOMBCHU", 8: "DEKU_STICK", 15: "HOOKSHOT", 18: "MILK_BOTTLE"}
        for k in range(24): self.w8(INV + k, self.item(bag[k]) if k in bag else 0xFF)
        for k, (item, slot) in enumerate(c): self.on_c(k, item, slot)
        self.wait(2)
    def compass_room(self):
        """Respawn in front of the compass chest (memory: stands in for the way there)."""
        e, r = self.entr["GREAT_BAY_TEMPLE"] << 9, SAVE + 0x3CB4
        for j, v in enumerate((855, -690, -1160)): self.wf(r + 4 * j, float(v))
        self.w16(r + 0xC, 0x8000); self.w16(r + 0xE, 0xDFF); self.w16(r + 0x10, e); self.w8(r + 0x12, 4); self.w8(r + 0x13, 0)
        for j in (0x14, 0x18, 0x1C): self.w32(r + j, 0)
        self.s("play.nextEntrance", e); self.w16(SAVE + 0x3F4A, 0xFFEF); self.w32(SAVE + 8, 0); self.w32(SAVE + 0x3CB0, 1)
        self.s("play.transitionType", 2); self.s("play.transitionTrigger", 20); old = self.g("play.gameplayFrames")
        for _ in range(400):
            self.wait(1)
            if self.u32(SAVE) == e and self.g("play.gameplayFrames") < old and self.g("play.transitionMode") == 0: break
        self.wait(40); self.clear(200)

    # -- the pause menu
    def ready(self): return self.u16(self.pc + 0x1EC) == 6 and self.u16(self.pc + 0x200) == 0
    def open(self): self.play("START", 1); self.until(self.ready, 100)
    def close(self): self.wait(1); self.until(self.ready, 60); self.play("START", 1); self.until(lambda: self.u16(self.pc + 0x1EC) == 0, 100)
    def cursor(self, slot):
        for _ in range(20):
            at, side = self.s16(self.pc + 0x238), self.s16(self.pc + 0x258)
            if side == 0 and at == slot: return
            dx, dy = slot % 6 - at % 6, slot // 6 - at // 6
            if side: x, y = (-80 if side == 11 else 80), 0
            else: x, y = ((80 if dx > 0 else -80), 0) if dx else (0, (-80 if dy > 0 else 80))
            self.play("", 1, x, y); self.wait(2)
    def bottle_over_milk(self):
        """Pause on the first update, cursor to the empty bottle (ice arrow slot), page left, page back, and as the page arrives
        stick up-right together with C-Down: an equip swap of the bottle on to the button of slot 0."""
        self.open()
        while self.s16(self.pc + 0x238) != 3: self.play("", 1, 80, 0); self.wait(1)
        self.play("Z", 1); self.until(lambda: self.u16(self.pc + 0x204) != 0 and self.ready(), 60)
        self.play("R", 1); self.wait(7); self.play("CD", 1, 80, 80); self.close()

    # -- hookshot and bow
    def drink(self):
        self.play("Z CD", 1); self.play("Z", 3); self.until(lambda: self.action() != "Player_Action_67", 200)
    def off_target(self, t):
        P = self.player; dx, dy, dz = (t[k] - self.f32(P + 0x3C + 4 * k) for k in range(3))
        return (int(-math.atan2(dy, math.hypot(dx, dz)) * 0x8000 / math.pi) - self.s16(P + 0x48),
                (int(math.atan2(dx, dz) * 0x8000 / math.pi) - self.s16(P + 0x4A) + 0x8000) % 0x10000 - 0x8000)
    def aim(self, t, b, least=0, near=150, limit=80):
        for n in range(limit):
            d, s = self.off_target(t)
            if n >= least and abs(d) < near and abs(s) < near: return
            self.play(b, 1, tilt(s, True), tilt(d, False))
    def gim(self):
        """Z, C-Left, and A three updates later: the chest opens but Link never lifts the item. True if it is pending."""
        self.play("Z", 5); self.play("Z CL", 1); self.play("Z", 3); self.play("Z A", 1); self.wait(6)
        return self.pending()
    def pending(self):                                                 # 0x20000000: Link is busy with an ordinary chest opening
        return self.g("player.stateFlags1") & 0x20000C00 == 0xC00 and self.g("player.getItemId") < 0


def compass(L, pause, export=False):
    L.load(L.start); L.log = []; t0 = L._frames()
    for _ in range(12): L.go(-32768, 1)
    L.wait(4); L.play("Z", 8); L.play("Z CL", 3); L.play("Z", 9); L.drink()
    if pause: L.bottle_over_milk(); L.wait(3)
    else: L.wait(60)
    pending = L.gim()
    for i in range(300):
        if L.g("play.msgCtx.msgMode"): L.play("A" if i % 4 == 0 else "", 1)
        elif L.slot(LIGHT) != 0xFF and L.action() != "Player_Action_60": break
        else: L.go(0x4000, 1)
    if export: L.export(NAME)
    return {"pending": pending, "light_arrow": L.slot(LIGHT) == LIGHT, "c": L.c(), "updates": L._frames() - t0}


def float_test(L, keep):
    L.runner([("HOOKSHOT", 15), ("MILK_BOTTLE", 0), ("OCARINA_OF_TIME", 3) if keep else ("BOTTLE", 3)])
    L.open(); L.cursor(0); L.close(); L.wait(5)
    for _ in range(60):
        if L.pos()[0] > 110: break
        L.go(L.yaw_to(200, 2560), 1)
    L.wait(4); L.play("CL", 12); L.aim((660, -160, 2640), "CL"); L.play("CL", 2); L.play("Z CL", 1); L.drink()
    if keep: L.bottle_over_milk()
    L.go(L.yaw_to(-105, 2685), 3, mag=40); L.wait(2); L.play("CL", 10); L.aim((-105, -160, 2685), "CL", limit=40); L.play("", 1); L.wait(70)
    return {"hooks": L.hooks(), "fall_speed": round(L.f32(L.player + 0x68), 2), "pos": L.pos(), "ocarina_on_c": OCARINA in L.c()[1:]}


def fetch_again(L):
    """From control at the entrance (where the deathwarp ends) to the water at the barrels, the route's way and straight."""
    L.runner([("HOOKSHOT", 15), ("BOMB", 6), ("BOW", 1)]); L.w8(INV, 0x19); L.w8(INV + LIGHT, LIGHT); L.wait(1); s, t0 = L.save(), L._frames()
    T = lambda: L._frames() - t0
    def spot(x):
        if L.action() == "Player_Action_43": L.play("A", 1); L.wait(1)
        for _ in range(100):
            p = L.pos()
            if abs(p[0] - x) < 9 and abs(p[2] - 2985) < 18: return
            L.go(L.yaw_to(x, 2985), 1, mag=80 if abs(p[0] - x) + abs(p[2] - 2985) > 40 else 45)
    for x, t in ((-95, (-105, 2685)), (-95, (660, 2640)), (95, (105, 2685)), (95, (-660, 2640))):
        if abs(L.pos()[0] - x) > 30: spot(x)
        L.aim((t[0], -155, t[1]), "CR", 7, 200); L.play("", 3)
    L.until(lambda: L.g("player.csAction") != 0, 60); part = {"torches": T()}
    L.until(lambda: L.g("player.csAction") == 0, 300); part["chest scene"] = T()
    L.open(); L.cursor(18); L.play("CD", 1); L.wait(1); L.until(L.ready, 60); L.cursor(3); L.play("CR", 1); L.close(); part["pause"] = T()
    for _ in range(60):
        p = L.pos(); d = abs(p[0]) + abs(p[2] - 2990)
        if d < 9: break
        L.go(L.yaw_to(0, 2990), 1, mag=80 if d > 45 else 40)
    for _ in range(20): L.go(0, 1)
    L.wait(3); L.play("Z", 8); L.play("Z CL", 3); L.play("Z", 9); L.drink(); part["milk"] = T()
    ready, got = L.save(), False
    for z, w in (("", 3), ("Z", 3), ("Z", 4), ("", 4)):                       # one of these is right, depending on where Link stands
        L.load(ready); L.play("CL", 1) if not z else (L.play("Z", 3), L.play("Z CL", 1)); L.play(z, w); L.play((z + " A").strip(), 1); L.wait(6)
        if DEBUG: print(z, w, "%08X" % L.g("player.stateFlags1"), L.g("player.getItemId"), L.action(), L.pos(), L.hooks(), L.c())
        if L.pending(): got = True; break
    part["hookshot trick"] = T() if got else None
    for i in range(400):
        p = L.pos()
        if L.g("play.msgCtx.msgMode"): L.play("A" if i % 4 == 0 else "", 1); continue
        if L.slot(0) == OCARINA and L.action() != "Player_Action_60": break
        L.go(L.yaw_to(150, 3040) if p[0] < 60 else L.yaw_to(200, 3200) if p[2] < 3110 else L.yaw_to(510, 3480), 1)
    part["ocarina"] = T() if L.slot(0) == OCARINA else None; end = L.pos()
    L.load(s); t0 = L._frames()
    for _ in range(400):
        p = L.pos()
        if math.hypot(p[0] - 510, p[2] - 3480) <= math.hypot(end[0] - 510, end[2] - 3480): break
        L.go(L.yaw_to(200, 3200) if p[2] < 3110 else L.yaw_to(510, 3480), 1)
    part["straight to the same place"] = T(); return part


def oath(L, slot0):
    """Clock tower roof, all remains; ocarina on C-Right, `slot0` in the ocarina's place in the inventory. Does the giants' scene start?"""
    L.setup(day=3, clock="01:00", c=("BOW", "BOMB", "OCARINA_OF_TIME"), remains=0xF, songs=0x3FFFFF); L.warp("CLOCK_TOWER_ROOFTOP", 0)
    L.w8(INV, L.item(slot0)); L.on_c(2, "OCARINA_OF_TIME", 3)
    for i in range(1500):
        L.play("A" if i % 8 == 0 else "", 1)
        if i > 200 and L.g("play.csCtx.state") == 0 and "Idle" in L.action(): break
    L.wait(10); L.play("CR", 1); L.wait(30)
    for b in ("CR", "CD", "A", "CD", "CR", "CU"): L.play(b, 3); L.play("", 4)
    for i in range(2500):
        if L.scene() == "SCENE_00KEIKOKU": break
        L.play("A" if i % 8 == 0 else "", 1)
    L.wait(200); return {"scene": L.scene(), "giants_scene_running": L.g("play.csCtx.state") > 0, "link": L.action(), "pos": L.pos()}


def pause_prices(L):
    L.load(L.start); t0 = L._frames(); L.bottle_over_milk(); first = L._frames() - t0                    # cursor starts on slot 0, as after the milk swap
    L.load(L.start); L.open(); L.cursor(7); L.close(); L.wait(5); t0 = L._frames(); L.open(); L.cursor(6); L.play("CD", 1); L.close()
    return first, L._frames() - t0


def main():
    L = Game(); L.runner([("HOOKSHOT", 15), ("MILK_BOTTLE", 0), ("OCARINA_OF_TIME", 3)]); L.compass_room()
    L.open(); L.cursor(0); L.close(); L.wait(5); L.start = L.mark(NAME if SAVING else None)
    a, b = compass(L, True, SAVING), compass(L, False)
    print("1 with the pause    :", a); print("  without the pause :", b)
    first, swap = pause_prices(L)
    f, g = float_test(L, True), float_test(L, False)
    print("2 float, ocarina kept:", f); print("  float, route equips:", g)
    p = fetch_again(L); print("3 fetching it again, updates since control at the entrance:", p)
    print("  first-update pause %d updates, plain one-item pause %d updates" % (first, swap))
    works = a["light_arrow"] and a["c"][2] == OCARINA and not b["light_arrow"] and f["hooks"] == g["hooks"] == 2 and f["fall_speed"] == g["fall_speed"]
    o, q = oath(L, "OCARINA_OF_TIME"), oath(L, "MILK_HALF")
    print("4 Oath, ocarina in slot 0       :", o); print("  Oath, only on C (half milk there):", q)
    ends = q["giants_scene_running"]; cost = p["ocarina"] - p["straight to the same place"] if p["ocarina"] else None
    print("KEEP THE OCARINA: %s in Great Bay Temple; the run %s finished after it. Route save: %s (fetching costs %s updates)"
          % ("works" if works else "does not work", "can be" if ends else "CANNOT be", "yes" if works and ends else "NO", cost))
    return works, ends, a, b, f, g, p, first, swap, o, q


if __name__ == "__main__": main()
