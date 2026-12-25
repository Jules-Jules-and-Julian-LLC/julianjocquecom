"""The moon does not fall: the held deleted flowerpot (play_bush-srm.py) rewrites the hour at which the last night ends. Buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_bush-srm-moon.py        about a minute

Last day, Mountain Village in spring. The memory is brought into order first (four trips to the next area, one red rupee, one bush), then the
glitch at 18:00 and one more trip. Now the owl statue's program lies under Link's hands and writes the number 0x0C01 to the place he picks by
the way he faces. The game's day and night clock keeps two hours in a small table: night ends at 6:00 (0x4000), day ends at 18:00 (0xC000).
Facing one exact direction near the statue turns 6:00 into 1:07 (0x0C01). The game only drops the moon when the night ends at 6:00 sharp.
Link puts the "pot" down and waits. The last day starts again. He walks to Twin Islands, where all is normal.
Control: the same without R at the pot, so nothing is held. The moon falls at 6:00.
The exact direction comes from a small search over stick positions with savestates (aim in play_bush-srm.py). Nobody hits it by hand."""
import importlib
import sys

from more import OVERLAYS
from lab import STATE
m = importlib.import_module("play_bush-srm")

CLOCK = 0x15F4                                                    # the two hours in the program of the day and night clock (EN_TEST4)
ROAD = [(1320, 190), (320, 195), (0, 200), (-120, 215), (-250, 258), (-340, 305), (-400, 345), (-470, 385), (-560, 378), (-592, 325), (-592, 220),
        (-600, 120), (-560, -20)]                                 # over the bridge to the statue
TWIN = [(-180, 280), (60, 280), (460, 280), (860, 280), (1420, 280), (1580, 420), (1740, 580), (1900, 740), (2020, 840)]


def table(L):
    i = [k for k, n in L.map._names["actor"].items() if n == "ACTOR_EN_TEST4"][0]; return L.u32(OVERLAYS + 0x20 * i + 0x10) + CLOCK


def night(L, until):
    """Stand still until this hour, or until the moon has fallen (day 4)."""
    seen = 0
    for _ in range(12000):
        L.wait(1); t = L.time(); seen = seen or t[6:] < "06:00"
        if L.crashed() or t[4] != "3" or seen and until <= t[6:] < "12:00": break
    return L.time()


def main():
    L = m.Pot(); L.ram.load_state_file(STATE); L.arrive("15:30", day=3); L.mark("bush-srm-moon"); L.line("start, last day")
    pot = L.order(trips=4); before = L.keep(); L.line("at the pot")
    L.pick_up(); ok = L.held() == pot and not L.alive(pot); L.off_platform(); L.walk(m.TO_PLANE); L.walk(m.ACROSS); L.walk(m.BACK)
    t, o = table(L), L.statue(); print("  holds the deleted pot:", ok and L.held() == pot, " statue's program", hex(pot - L.program()), "below it")
    if L.held() != pot or pot - L.program() != 0x200 or L.u32(t) != 0x4000C000: print("VERDICT: the memory order did not come out"); return False
    n = L.aim(t - o, lambda: L.held() == pot, 1); print("  direction needed", t - o, "of 65536, directions tried", n)
    L.walk(ROAD, near=10, buttons="Z"); L.line("beside the statue"); new = L.u32(t)
    print("  the clock's two hours: 4000 C000 -> %04X %04X" % (new >> 16, new & 0xFFFF))
    L.walk(ROAD[-2:4:-1], near=10, buttons="Z"); L.wait(10); L.play("A", 1); L.wait(30); print("  put down, Link holds", hex(L.held()))
    t1 = night(L, "06:20"); L.line("after the last night"); L.walk([(-250, 280)] + TWIN); here = L.scene()
    for _ in range(200):
        if L.scene() != here: break
        L.go(L.yaw_to(2250, 1200), 1)
    L.until(lambda: L.g("play.transitionTrigger") == 0 and L.g("play.gameplayFrames") > 30, 300); L.wait(20); L.line("walked on"); end = L.scene(), L.time()
    rows = L.export("bush-srm-moon"); print("  rows", len(rows), "updates", sum(r[3] for r in rows))
    L.back(before); L.pick_up(r=""); L.off_platform(); L.walk(m.TO_PLANE); L.walk(m.ACROSS); L.walk(m.BACK); L.walk(ROAD[:7], near=20); L.line("control, no R")
    c = night(L, "06:20"); L.wait(120); L.line("control, 6:00")
    good = new == 0x0C01C000 and t1[:5] == "day 3" and end[0] == "SCENE_17SETUGEN2" and end[1][:5] == "day 3" and c[:5] == "day 4"
    print("VERDICT:", "works." if good else "NOT as expected:", "the last night passes and the last day starts again; without the trick the moon falls at 6:00"); return good


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
