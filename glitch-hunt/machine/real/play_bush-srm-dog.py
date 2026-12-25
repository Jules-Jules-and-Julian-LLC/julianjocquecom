"""The same glitch as play_bush-srm.py in another place: Link holds the ranch dog after the game has deleted it at 18:00. Buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_bush-srm-dog.py           a few seconds

Romani Ranch, day 1 and day 2. The dog walks behind the house by day only. Bow in hand, A at the dog, R held until the evening sky scene.
Nothing useful is known to happen here: the memory under his hands stays empty all night (see leads/bush-srm.md). Control: the same without R."""
import importlib
import sys

from lab import STATE
m = importlib.import_module("play_bush-srm")


def dog(L):
    a = L.actors("EN_DG"); return a[0] if a else None


def lift(L, r, name=None):
    near = lambda: L.g("player.interactRangeActor") == d[1]
    L.play("CL", 1); L.wait(20); d = dog(L); z = ("Z " + r).strip(); early = 0
    for _ in range(60):
        for _ in range(150):
            d = dog(L)
            if near() and L.f32(d[1] + 0x98) < 34: break
            L.go(L.yaw_to(d[3][0], d[3][2]), 1, mag=60)
        L.play("Z", 5); L.play(z, 1)
        if near() and L.g("player.stateFlags1") & 0x8000:                # Z has taken hold; without it R only raises the shield
            L.play(z + " A", 1); L.play(z, 2)
            if L.g("player.stateFlags1") & 0x800: break                  # he has begun to lift
        L.wait(6)
    for _ in range(3000):
        if not dog(L): break
        L.play(z, 1); early = early or L.held()
    while L.g("player.stateFlags1") & 0x200: L.play(z, 1)
    L.play(z, 4); L.wait(25); return d[1], early


def main():
    L = m.Pot(); ok = True
    for day in (1, 2):
        L.ram.load_state_file(STATE); L.setup(day=day, clock="16:30", c=("BOW", "MASK_GORON", "BOMB"), flags=m.FLAGS); L.warp("ROMANI_RANCH", 0, settle=40)
        L.until(lambda: L.action() == "Player_Action_Idle", 600); L.clock(day, "16:30")
        x, y, z = dog(L)[3]; L.place(x + 30, y + 3, z + 30, None, settle=4); s = L.mark("bush-srm-dog") if day == 1 else L.mark(); L.line("start, day %d" % day)
        d, early = lift(L, "R"); good = L.held() == d and not dog(L); print("  after 18:00: Link holds", hex(L.held()), " the dog still exists:", bool(dog(L)))
        a = [round(L.f32(d + k)) for k in (0x24, 0x28, 0x2C)]; L.go(0x3000, 15, mag=50); b = [round(L.f32(d + k)) for k in (0x24, 0x28, 0x2C)]
        print("  the freed memory follows his hands:", a, "->", b)
        if day == 1: L.export("bush-srm-dog")
        L.load(s); d, early = lift(L, ""); print("  control, no R: lifted before 18:00:", early == d, " held after 18:00:", hex(L.held()))
        ok = ok and good and a != b and early == d and not L.held()
    print("VERDICT:", "works." if ok else "NOT as expected:", "Link holds the deleted dog, on day 1 and day 2"); return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
