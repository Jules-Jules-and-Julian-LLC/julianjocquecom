"""The only interface the search code needs from an emulator.

    read(addr, n) -> bytes        big-endian RAM by N64 virtual address (0x80000000..0x807FFFFF)
    write(addr, data)
    step(pad=None, frames=1)      advance emulated frames holding one controller state
    save_state() -> object        opaque savestate
    load_state(state)
    crashed() -> str | None       optional: emulator-level crash/hang report (CPU exception, etc.)

Everything in this folder is written against `RamIO`. To plug in the real emulator wrapper
(../emu/emu.py) use emu_adapter.MupenAdapter, which implements exactly these methods.

`FakeRam` is a sparse in-memory stand-in used by the unit tests. It emulates nothing: it
is test plumbing only.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass
from typing import Any, Callable, Dict, Optional, Protocol, runtime_checkable

KSEG0 = 0x80000000
RAM_SIZE = 0x800000  # 8 MB (Majora's Mask needs the Expansion Pak)

# N64 controller button bits (OSContPad.button)
BTN_A, BTN_B, BTN_Z, BTN_START = 0x8000, 0x4000, 0x2000, 0x1000
BTN_DUP, BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT = 0x0800, 0x0400, 0x0200, 0x0100
BTN_L, BTN_R = 0x0020, 0x0010
BTN_CUP, BTN_CDOWN, BTN_CLEFT, BTN_CRIGHT = 0x0008, 0x0004, 0x0002, 0x0001
BUTTON_NAMES = {
    "A": BTN_A, "B": BTN_B, "Z": BTN_Z, "START": BTN_START, "DU": BTN_DUP, "DD": BTN_DDOWN,
    "DL": BTN_DLEFT, "DR": BTN_DRIGHT, "L": BTN_L, "R": BTN_R, "CU": BTN_CUP, "CD": BTN_CDOWN,
    "CL": BTN_CLEFT, "CR": BTN_CRIGHT,
}
STICK_MAX = 80  # practical range of a real N64 stick


@dataclass(frozen=True)
class Pad:
    """One frame of controller-1 input."""
    buttons: int = 0
    stick_x: int = 0   # -80..80, right positive
    stick_y: int = 0   # -80..80, up positive

    @staticmethod
    def of(names: str = "", x: int = 0, y: int = 0) -> "Pad":
        b = 0
        for n in names.replace("+", " ").replace(",", " ").split():
            b |= BUTTON_NAMES[n.upper()]
        return Pad(b, x, y)

    def to_json(self):
        names = "+".join(n for n, v in BUTTON_NAMES.items() if self.buttons & v)
        return [names, self.stick_x, self.stick_y]

    @staticmethod
    def from_json(j) -> "Pad":
        if isinstance(j, dict):
            return Pad.of(j.get("buttons", ""), j.get("x", 0), j.get("y", 0))
        return Pad.of(j[0], j[1] if len(j) > 1 else 0, j[2] if len(j) > 2 else 0)


NEUTRAL = Pad()


@runtime_checkable
class RamIO(Protocol):
    def read(self, addr: int, n: int) -> bytes: ...
    def write(self, addr: int, data: bytes) -> None: ...
    def step(self, pad: Optional[Pad] = None, frames: int = 1) -> None: ...
    def save_state(self) -> Any: ...
    def load_state(self, state: Any) -> None: ...


# ---- typed helpers usable with any RamIO ------------------------------------------------

def is_ram_ptr(v: int) -> bool:
    return KSEG0 <= v < KSEG0 + RAM_SIZE


def u8(ram, a): return ram.read(a, 1)[0]
def s8(ram, a): return struct.unpack(">b", ram.read(a, 1))[0]
def u16(ram, a): return struct.unpack(">H", ram.read(a, 2))[0]
def s16(ram, a): return struct.unpack(">h", ram.read(a, 2))[0]
def u32(ram, a): return struct.unpack(">I", ram.read(a, 4))[0]
def s32(ram, a): return struct.unpack(">i", ram.read(a, 4))[0]
def f32(ram, a): return struct.unpack(">f", ram.read(a, 4))[0]
def w8(ram, a, v): ram.write(a, struct.pack(">B", v & 0xFF))
def w16(ram, a, v): ram.write(a, struct.pack(">H", v & 0xFFFF))
def w32(ram, a, v): ram.write(a, struct.pack(">I", v & 0xFFFFFFFF))
def wf32(ram, a, v): ram.write(a, struct.pack(">f", v))


def emu_crashed(ram) -> Optional[str]:
    fn = getattr(ram, "crashed", None)
    return fn() if callable(fn) else None


# ---- fake implementation for tests ------------------------------------------------------

class FakeRam:
    """Sparse 8 MB big-endian RAM with savestates and an optional per-frame callback.

    `on_step(ram, pad, frame)` lets a test script a tiny pretend world (see fakegame.py).
    """
    PAGE = 0x1000

    def __init__(self, on_step: Optional[Callable[["FakeRam", Pad, int], None]] = None):
        self.pages: Dict[int, bytearray] = {}
        self.frame = 0
        self.on_step = on_step
        self.crash_reason: Optional[str] = None
        self.reads = 0

    def _check(self, addr: int, n: int) -> int:
        off = addr - KSEG0
        if off < 0 or off + n > RAM_SIZE:
            raise ValueError(f"address out of RAM: {addr:#x}+{n:#x}")
        return off

    def read(self, addr: int, n: int) -> bytes:
        off = self._check(addr, n)
        self.reads += 1
        out = bytearray()
        while n > 0:
            pi, po = divmod(off, self.PAGE)
            take = min(n, self.PAGE - po)
            page = self.pages.get(pi)
            out += page[po:po + take] if page is not None else bytes(take)
            off += take
            n -= take
        return bytes(out)

    def write(self, addr: int, data: bytes) -> None:
        off = self._check(addr, len(data))
        pos = 0
        while pos < len(data):
            pi, po = divmod(off + pos, self.PAGE)
            take = min(len(data) - pos, self.PAGE - po)
            page = self.pages.get(pi)
            if page is None:
                page = self.pages[pi] = bytearray(self.PAGE)
            page[po:po + take] = data[pos:pos + take]
            pos += take

    def step(self, pad: Optional[Pad] = None, frames: int = 1) -> None:
        pad = pad or NEUTRAL
        for _ in range(frames):
            self.frame += 1
            if self.on_step is not None and self.crash_reason is None:
                self.on_step(self, pad, self.frame)

    def save_state(self) -> Any:
        return ({k: bytes(v) for k, v in self.pages.items()}, self.frame, self.crash_reason)

    def load_state(self, state: Any) -> None:
        pages, self.frame, self.crash_reason = state
        self.pages = {k: bytearray(v) for k, v in pages.items()}

    def crashed(self) -> Optional[str]:
        return self.crash_reason
