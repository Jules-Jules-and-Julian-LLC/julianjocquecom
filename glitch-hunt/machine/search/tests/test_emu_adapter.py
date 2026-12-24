"""Adapter tests. The first uses a stand-in object; the second drives the real emulator
wrapper with ITS OWN homebrew plumbing ROM (ghtest.z64, not a game) and is skipped when
that wrapper has not been built on this machine."""
import os
import struct
import sys

import pytest

from emu_adapter import MupenAdapter, pack_pad, to_mupen_buttons
from ramio import BTN_A, BTN_B, BTN_CLEFT, BTN_CUP, BTN_DRIGHT, BTN_L, BTN_R, BTN_START, BTN_Z, Pad, RamIO

EMU_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "emu")


def test_button_layout_conversion():
    # mupen64plus layout: DR 1, DL 2, DD 4, DU 8, START 0x10, Z 0x20, B 0x40, A 0x80, CR 0x100, CL 0x200,
    # CD 0x400, CU 0x800, R 0x1000, L 0x2000
    assert to_mupen_buttons(BTN_A) == 0x80 and to_mupen_buttons(BTN_B) == 0x40 and to_mupen_buttons(BTN_Z) == 0x20
    assert to_mupen_buttons(BTN_START) == 0x10 and to_mupen_buttons(BTN_DRIGHT) == 0x01
    assert to_mupen_buttons(BTN_CLEFT) == 0x200 and to_mupen_buttons(BTN_CUP) == 0x800
    assert to_mupen_buttons(BTN_R) == 0x1000 and to_mupen_buttons(BTN_L) == 0x2000
    assert pack_pad(Pad(BTN_A, -80, 80)) == 0x80 | (0xB0 << 16) | (0x50 << 24)


def test_adapter_with_stand_in():
    class EmuCrash(RuntimeError):
        pass

    class Stub:
        def __init__(self):
            self.calls, self.die, self.fatal = [], False, {}
        def read(self, a, n): return bytes(n)
        def write(self, a, d): self.calls.append(("w", a, d))
        def run(self, frames, inputs):
            if self.die:
                raise EmuCrash("core stopped")
            self.calls.append(("run", frames, inputs))
        def save_state(self): return bytearray(b"state")
        def load_state(self, s): self.calls.append(("load", bytes(s)))
        def health(self): return {"crashed": bool(self.fatal), "fatal_exceptions": self.fatal, "emulator_alive": True}
    st = Stub(); ad = MupenAdapter(st)
    assert isinstance(ad, RamIO)
    ad.step(Pad(BTN_A, 1, 2), frames=3); ad.write(0x80000000, b"\x01"); ad.load_state(ad.save_state())
    assert st.calls == [("run", 3, [0x80 | (1 << 16) | (2 << 24)]), ("w", 0x80000000, b"\x01"), ("load", b"state")]
    assert ad.crashed() is None
    st.fatal = {"TLBL": (1, 0x80001234, 0x00000010, 0)}
    assert "TLBL" in ad.crashed() and "0x80001234" in ad.crashed()
    st.fatal, st.die = {}, True
    ad.step()
    assert "emulator stopped" in ad.crashed()


def _real_emu():
    if not os.path.isfile(os.path.join(EMU_DIR, "emu.py")):
        return None
    sys.path.insert(0, EMU_DIR)
    try:
        import emu as E
        rom = os.path.join(E.LIBDIR, "ghtest.z64")
        return (E, rom) if os.path.isfile(rom) else None
    except Exception:
        return None


@pytest.mark.skipif(_real_emu() is None, reason="emulator wrapper or its plumbing ROM not built here")
def test_adapter_on_real_emulator_with_plumbing_rom():
    E, rom = _real_emu()
    with E.Emu(rom) as e:
        ad = MupenAdapter(e)
        ad.step(frames=30)
        OUT = 0x80200000                       # plumbing ROM: frame counter; +4: (buttons << 16 | x << 8 | y)
        ad.step(Pad(BTN_A | BTN_CLEFT | BTN_R, -80, 80), frames=3)
        word = struct.unpack(">I", ad.read(OUT + 4, 4))[0]
        assert word >> 16 == BTN_A | BTN_CLEFT | BTN_R          # the game sees exactly ramio's (N64) button bits
        assert (word >> 8) & 0xFF == (-80) & 0xFF and word & 0xFF == 80
        state = ad.save_state()
        frame = ad.read(OUT, 4)
        ad.write(0x80300000, b"\xDE\xAD\xBE\xEF")
        assert ad.read(0x80300000, 4) == b"\xDE\xAD\xBE\xEF"
        ad.step(Pad(BTN_B), frames=3)
        assert struct.unpack(">I", ad.read(OUT + 4, 4))[0] >> 16 == BTN_B and ad.read(OUT, 4) != frame
        ad.load_state(state)
        assert ad.read(0x80300000, 4) != b"\xDE\xAD\xBE\xEF" and ad.read(OUT, 4) == frame
        assert struct.unpack(">I", ad.read(OUT + 4, 4))[0] == word
        assert ad.crashed() is None
        ad.step(Pad(BTN_L | BTN_R | BTN_Z), frames=10)          # this ROM dereferences a null pointer on L+R+Z
        assert ad.crashed() and "TLBL" in ad.crashed()
        ad.load_state(state)
        assert ad.crashed() is None
