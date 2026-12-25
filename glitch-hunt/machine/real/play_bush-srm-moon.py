"""The moon does not fall: the held deleted flowerpot (play_bush-srm.py) changes the game's own day and night clock. Buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_bush-srm-moon.py          the last day starts again, with control; under a minute
    ... play_bush-srm-moon.py fourth                                a fourth day dawns; under a minute

Last day, Mountain Village in spring. The memory is brought into order first (four trips to the next area, one red rupee, one bush), then the
glitch at 18:00 and one more trip. Now the owl statue's program lies under Link's hands and writes the number 0x0C01 to the place he picks by
the way he faces. The program of the day and night clock (EN_TEST4) is within reach.
again:   the clock keeps two hours in a table: night ends at 6:00 (0x4000), day ends at 18:00 (0xC000). 6:00 becomes 1:07 (0x0C01). The game
         only drops the moon when the night ends at 6:00 sharp, so it never does. The last day starts again, and Link walks to Twin Islands.
fourth:  the clock asks "is it day 3?" before it drops the moon. The 3 becomes 0x0C01, so the answer is no, and the normal dawn comes: day 4.
control: the same without R at the pot, so nothing is held. The moon falls at 6:00.
The exact direction comes from a small search over stick positions with savestates (aim in play_bush-srm.py). Nobody hits it by hand."""
import importlib
import sys

from more import OVERLAYS
from lab import STATE
m = importlib.import_module("play_bush-srm")

HOURS, IS_IT_DAY_3, NEXT_PLACE = 0x15F4, 0xE76, 0xF2E             # places in the clock's program: the two hours, and two numbers inside instructions
ROAD = [(1320, 190), (320, 195), (0, 200), (-120, 215), (-250, 258), (-340, 305), (-400, 345), (-470, 385), (-560, 378), (-592, 325), (-592, 220),
        (-600, 120), (-560, -20)]                                 # over the bridge to the statue
TWIN = [(-250, 280), (-180, 280), (60, 280), (460, 280), (860, 280), (1420, 280), (1580, 420), (1740, 580), (1900, 740), (2020, 840)]


def clock(L):
    i = [k for k, n in L.map._names["actor"].items() if n == "ACTOR_EN_TEST4"][0]; return L.u32(OVERLAYS + 0x20 * i + 0x10)


def trip(L): L.off_platform(); L.walk(m.TO_PLANE); L.walk(m.ACROSS); L.walk(m.BACK)


def change(L, pot, place, old):
    """The glitch from the pot on: hold it, one more trip, face the one direction, walk past the statue and back, put the "pot" down."""
    L.pick_up(); ok = L.held() == pot and not L.alive(pot); trip(L); o = L.statue(); a = clock(L) + place
    print("  holds the deleted pot:", ok and L.held() == pot, " statue's program", hex(pot - L.program()), "below it")
    if L.held() != pot or pot - L.program() != 0x200 or L.u16(a) != old: print("  the memory order did not come out"); return False
    n = L.aim((a - o + 0x8000) % 0x10000 - 0x8000, lambda: L.held() == pot, 1); print("  direction needed", (a - o) % 0x10000, "of 65536, directions tried", n)
    L.walk(ROAD, near=10, buttons="Z"); L.line("beside the statue"); print("  the clock's number: %04X -> %04X" % (old, L.u16(a)))
    good = L.u16(a) == 0x0C01
    L.walk(ROAD[-2:4:-1], near=10, buttons="Z"); L.wait(10); L.play("A", 1); L.wait(30); print("  put down, Link holds", hex(L.held())); return good


def night(L):
    """Stand still until a little after 6:00, whatever happens then."""
    seen = 0
    for _ in range(12000):
        L.wait(1); t = L.time()[6:]; seen = seen or t < "06:00"
        if L.crashed() or seen and "06:00" < t < "12:00" or seen and L.scene() == "SCENE_00KEIKOKU": break
    L.wait(60); return L.time()


def main():
    fourth = sys.argv[1:] == ["fourth"]; name = "bush-srm-fourth" if fourth else "bush-srm-moon"
    L = m.Pot(); L.ram.load_state_file(STATE); L.arrive("15:30", day=3); L.mark(name); L.line("start, last day")
    pot = L.order(trips=4); before = L.keep(); L.line("at the pot")
    good = change(L, pot, IS_IT_DAY_3 if fourth else HOURS, 3 if fourth else 0x4000); t = night(L); L.line("after the last night")
    good = good and t[:5] == "day " + str(3 + fourth); L.walk(TWIN); here = L.scene()
    for _ in range(200):
        if L.scene() != here: break
        L.go(L.yaw_to(2250, 1200), 1)
    L.until(lambda: L.g("play.transitionTrigger") == 0 and L.g("play.gameplayFrames") > 30, 300); L.wait(20); L.line("walked on")
    good = good and L.scene() == "SCENE_17SETUGEN2" and L.time()[:5] == "day " + str(3 + fourth)
    rows = L.export(name); print("  rows", len(rows), "updates", sum(r[3] for r in rows))
    if not fourth:
        L.back(before); L.pick_up(r=""); trip(L); L.walk(ROAD[:7], near=20); L.line("control, no R"); c = night(L); L.line("control, 6:00")
        good = good and c[:5] == "day 4" and L.scene() == "SCENE_00KEIKOKU"
    print("VERDICT:", "works." if good else "NOT as expected:", "after the last night " + ("day 4 dawns" if fourth else "the last day starts again; without the trick the moon falls at 6:00")); return good


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
