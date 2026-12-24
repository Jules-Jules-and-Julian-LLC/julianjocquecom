"""Adapter from the emulator wrapper in ../emu/emu.py (class Emu) to ramio.RamIO.

    import sys; sys.path.insert(0, "../emu")
    import emu
    from emu_adapter import MupenAdapter
    ram = MupenAdapter(emu.Emu("/path/to/your/majoras_mask_us.z64"))

Checked against that wrapper's own plumbing ROM (a homebrew test image, not a game) by
tests/test_emu_adapter.py: memory read/write, the button and stick mapping, savestate
round trip and crash reporting. Not yet run with Majora's Mask (no ROM available).
"""
from __future__ import annotations

from typing import Any, Optional

from ramio import NEUTRAL, Pad


def to_mupen_buttons(n64: int) -> int:
    """ramio.Pad uses the game's own OSContPad bit layout (A = 0x8000 ...); the wrapper uses
    the mupen64plus/.m64 layout (A = 0x0080 ...). The two halves are simply swapped."""
    return ((n64 >> 8) & 0xFF) | ((n64 & 0x3F) << 8)


def pack_pad(pad: Pad) -> int:
    return (to_mupen_buttons(pad.buttons) & 0xFFFF) | ((pad.stick_x & 0xFF) << 16) | ((pad.stick_y & 0xFF) << 24)


class MupenAdapter:
    def __init__(self, emu: Any):
        self.emu = emu
        self._crash: Optional[str] = None

    def read(self, addr: int, n: int) -> bytes:
        return self.emu.read(addr, n)

    def write(self, addr: int, data: bytes) -> None:
        self.emu.write(addr, bytes(data))

    def step(self, pad: Optional[Pad] = None, frames: int = 1) -> None:
        if self._crash:
            return
        try:
            self.emu.run(frames, [pack_pad(pad or NEUTRAL)])     # the last sample is held for every frame
        except Exception as e:                                   # emu.EmuCrash: the emulator itself died or stalled
            if type(e).__name__ not in ("EmuCrash", "EmuError"):
                raise
            self._crash = f"emulator stopped: {e}"

    def save_state(self) -> Any:
        return bytes(self.emu.save_state())

    def load_state(self, state: Any) -> None:
        self.emu.load_state(state)
        self._crash = None

    def load_state_file(self, path: str) -> Any:
        """For explore.confirm_lead(state_loader=adapter.load_state_file)."""
        return bytes(self.emu.load_state_file(path))

    def crashed(self) -> Optional[str]:
        if self._crash:
            return self._crash
        h = self.emu.health()
        if h.get("crashed"):
            parts = [f"{name} x{v[0]} at pc {v[1]:#010x}, bad address {v[2]:#010x}"
                     for name, v in h["fatal_exceptions"].items()]
            return "fatal CPU exception: " + "; ".join(parts)
        if not h.get("emulator_alive", True):
            return "emulator thread is not alive"
        return None
