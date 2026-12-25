#!/usr/bin/env python3
"""Great Bay Temple, waterwheel room: the hookshot jump past the yellow pump without the pause in mid-air.

The guide says: sidehop, pause at once, put a cutscene item on C (Zora Mask), unpause, press it. But the half full milk that is already on
C-Down after the hookshot trick does the same job, and so does an ocarina. The pause for Zora Mask and bombs can wait until Link stands
on the upper ledge. Same number of pauses, so no time saved; it only takes a split-second pause out.

    MM_ROM=/path/to/your/game.z64 python3 play_gbt-pump-jump.py [--save]

Setting up writes memory (items). From the milk on there are only buttons. Controls: the empty bottle, Zora Mask (written on to C-Down)."""
import importlib.util, math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("keep", os.path.join(HERE, "play_gbt-keep-ocarina.py")); K = importlib.util.module_from_spec(spec); spec.loader.exec_module(K)
NAME = "nmg-gbt-pump-jump"


def door(L, room):
    for n in range(300):
        if L.g("play.roomCtx.curRoom.num") == room: return
        if L.g("player.doorType"): L.play("A" if n % 4 == 0 else "", 1)
        else: L.go(L.yaw_to(0, 2370), 1)


def walk(L, x, z, near):
    for _ in range(140):
        p = L.pos(); d = math.hypot(p[0] - x, p[2] - z)
        if d < near: return
        L.go(L.yaw_to(x, z), 1, mag=80 if d > 50 else 45)


def to_the_edge(L):
    """Tatl's text first (as the route does), then hookshot trick with the route's items, float over, stop on the edge facing east."""
    L.runner([("HOOKSHOT", 15), ("MILK_BOTTLE", 0), ("BOTTLE", 3)]); door(L, 8); L.clear(300); L.go(-32768, 25); L.clear(200)
    r = K.float_test(L, False); door(L, 8); L.until(lambda: L.action() == "Player_Action_Idle", 100); L.clear(200)
    walk(L, 60, 2175, 30); walk(L, 210, 1560, 25); L.wait(5)
    for spot in ((305, 1535, 14), (312, 1450, 14), (250, 1376, 8)): walk(L, *spot)
    L.go(0x4000, 2, mag=35); L.wait(4)
    for _ in range(30):
        if L.pos()[2] < 1369.5: break
        L.go(-0x8000, 1, mag=30)
    L.wait(4); L.go(0x4000, 2, mag=60); L.wait(3); return r


def jump(L, button, late=0, back=9):
    """Z, tap the hookshot, stick down (aims up), sidehop left, `button` on the next update; lean back for `back` updates, then forward."""
    t0 = L._frames(); L.play("Z", 6); L.play("Z CL", 1); L.play("Z", 3); L.play("Z", 24, 0, -80); L.play("Z A", 1, -80, 0)
    if late: L.play("Z", late, -80, 0)
    L.play("Z " + button, 1); top = -999
    for i in range(90):
        p = L.pos(); top = max(top, p[1])
        if p[1] >= 140 and L.action() in ("Player_Action_Idle", "Player_Action_3", "Player_Action_5", "Player_Action_9", "Player_Action_13"): return True, L._frames() - t0, top, p
        if p[1] < -230: break
        L.go(0 if i < back else -0x8000, 1, "Z")
    return False, L._frames() - t0, top, L.pos()


def main():
    L = K.Game(); to_the_edge(L); print("on the lower platform", L.pos(), "C buttons (item numbers)", L.c())
    s = L.mark(NAME if K.SAVING else None); milk = jump(L, "CD")
    if K.SAVING: L.export(NAME)
    print("half milk on C-Down  :", milk, "milk left on the button:", L.c()[1] == 0x19)
    L.load(s); print("one update later     :", jump(L, "CD", late=1))
    print("lean back 3..21      :", end=" ")
    for back in range(3, 22, 3): L.load(s); print(back, "yes" if jump(L, "CD", back=back)[0] else "no", end=", ")
    L.load(s); bottle = jump(L, "CR"); print("\nempty bottle, C-Right:", bottle)
    L.load(s); L.on_c(1, "MASK_ZORA", 41); zora = jump(L, "CD"); print("Zora Mask (guide)    :", zora)
    L.load(s); L.on_c(2, "OCARINA_OF_TIME", 0); oca = jump(L, "CR"); print("ocarina              :", oca)
    works = milk[0] and zora[0] and not bottle[0]
    print("PUMP JUMP WITHOUT THE MID-AIR PAUSE:", "WORKS" if works else "does not work", "- %d updates, with Zora Mask %d; no time saved, one exact pause less" % (milk[1], zora[1]))
    return works, milk, bottle, zora, oca


if __name__ == "__main__": main()
