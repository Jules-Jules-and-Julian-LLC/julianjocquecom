"""Dawn in another place: with the held deleted flowerpot, the night in Mountain Village ends in the healed Southern Swamp. Buttons only after the setup.

    MM_ROM=/path/to/game.z64 python3 play_bush-srm-warp.py          under a minute

As play_bush-srm-moon.py, but on day 1 and with another direction. At dawn the game loads the area again: it takes the number of the place where
Link is, cut to 16 bits (and 0xFFFF). The held "pot" turns that 0xFFFF into 0x0C01. Mountain Village in spring is 0xAE00; cut with 0x0C01 this
becomes 0x0C00, the Southern Swamp as it is after Woodfall Temple, although the temple is not cleared in this save.
Control: the same without R at the pot. Dawn comes in Mountain Village."""
import importlib
import sys

from lab import STATE
m = importlib.import_module("play_bush-srm"); c = importlib.import_module("play_bush-srm-moon")


def main():
    L = m.Pot(); L.ram.load_state_file(STATE); L.arrive("15:30"); L.mark("bush-srm-warp"); L.line("start, day 1")
    pot = L.order(trips=3); before = L.keep(); L.line("at the pot")
    good = c.change(L, pot, c.NEXT_PLACE, 0xFFFF); t = c.night(L); L.line("dawn"); end = L.scene()
    L.go(0x3000, 40); L.line("Link can move"); good = good and t[:5] == "day 2" and end == "SCENE_20SICHITAI2" and not L.crashed()
    rows = L.export("bush-srm-warp"); print("  rows", len(rows), "updates", sum(r[3] for r in rows))
    L.back(before); L.pick_up(r=""); c.trip(L); L.walk(c.ROAD[:7], near=20); L.line("control, no R"); t = c.night(L); L.line("control, dawn")
    good = good and t[:5] == "day 2" and L.scene() == "SCENE_10YUKIYAMANOMURA2"
    print("VERDICT:", "works." if good else "NOT as expected:", "the night in Mountain Village ends in the healed Southern Swamp; without the trick in Mountain Village"); return good


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
