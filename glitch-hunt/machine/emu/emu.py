#!/usr/bin/env python3
"""Headless, frame-stepped N64 emulator: one process = one emulator.

Drives a patched libmupen64plus through its C API with ctypes. There is no window, no sound,
no speed limiter; the emulation thread parks after a requested number of vertical interrupts
(VIs, "frames") at a point where a savestate is safe, and this module then reads / writes RAM,
saves or loads states, and hands over the next block of controller input.

    from emu import Emu, Buttons, pad
    e = Emu("/path/to/rom.z64")
    e.run(600)                                   # 600 frames, neutral controller
    e.run(60, [pad(Buttons.A, x=80, y=0)] * 60)  # 60 frames holding A + stick right
    hp = e.read_u16(0x801EF6A6)
    st = e.save_state()                          # bytes-like, in memory
    e.load_state(st)
    e.close()

Build the native parts first with ./build.sh. Library directory: $GH_EMU_LIBDIR or
/home/user/ext/glitch-hunt-emu.
"""
import ctypes
import hashlib
import os
import shutil
import struct
import tempfile
import threading
import time
import zlib

LIBDIR = os.environ.get("GH_EMU_LIBDIR", "/home/user/ext/glitch-hunt-emu")

# ---- mupen64plus API constants -----------------------------------------------------------------
M64CMD_ROM_OPEN, M64CMD_ROM_CLOSE, M64CMD_ROM_GET_HEADER, M64CMD_ROM_GET_SETTINGS = 1, 2, 3, 4
M64CMD_EXECUTE, M64CMD_STOP = 5, 6
M64CMD_CORE_STATE_SET = 17
M64CMD_RESET = 19
M64CORE_SPEED_LIMITER = 5
M64TYPE_INT, M64TYPE_FLOAT, M64TYPE_BOOL, M64TYPE_STRING = 1, 2, 3, 4
M64PLUGIN_RSP, M64PLUGIN_GFX, M64PLUGIN_AUDIO, M64PLUGIN_INPUT = 1, 2, 3, 4
M64P_DBG_PTR_RDRAM = 1
M64P_CPU_PC, M64P_CPU_REG_REG, M64P_CPU_REG_HI, M64P_CPU_REG_LO, M64P_CPU_REG_COP0 = 1, 2, 3, 4, 5

CPU_PURE_INTERPRETER, CPU_CACHED_INTERPRETER, CPU_DYNAREC = 0, 1, 2
M64CMD_ROM_SET_SETTINGS = 27
PAD_NONE, PAD_PLAIN, PAD_MEMORY_PAK, PAD_RUMBLE_PAK = 0, 1, 2, 3     # what is plugged into a controller port
SAVE_TYPES = {"eeprom4k": 0, "eeprom16k": 1, "sram": 2, "flash": 3, "pak": 4, "none": 5}
_ROM_SETTINGS_SIZE = 312      # sizeof(m64p_rom_settings)

EXC_NAMES = {0: "Int", 1: "Mod", 2: "TLBL", 3: "TLBS", 4: "AdEL", 5: "AdES", 6: "IBE", 7: "DBE",
             8: "Sys", 9: "Bp", 10: "RI", 11: "CpU", 12: "Ov", 13: "Tr", 15: "FPE", 23: "WATCH"}
# exception codes that a healthy libultra game never takes (CpU is normal: lazy FPU enable)
FATAL_EXC = (1, 2, 3, 4, 5, 6, 7, 10, 12, 13, 15)

RUN_OK, RUN_TIMEOUT, RUN_CORE_EXITED, RUN_NOT_PARKED = 0, 1, 2, 3


class Buttons:
    """Bit masks of the 32-bit controller word (mupen64plus BUTTONS layout, also the .m64 layout).
    Bits 16-23 are the signed stick X, bits 24-31 the signed stick Y (+Y is up)."""
    DR, DL, DD, DU = 0x0001, 0x0002, 0x0004, 0x0008
    START, Z, B, A = 0x0010, 0x0020, 0x0040, 0x0080
    CR, CL, CD, CU = 0x0100, 0x0200, 0x0400, 0x0800
    R, L = 0x1000, 0x2000
    NAMES = {"DR": DR, "DL": DL, "DD": DD, "DU": DU, "START": START, "Z": Z, "B": B, "A": A,
             "CR": CR, "CL": CL, "CD": CD, "CU": CU, "R": R, "L": L}


def pad(buttons=0, x=0, y=0):
    """Pack one controller sample: button mask + analog stick (-128..127 each)."""
    return (buttons & 0xFFFF) | ((x & 0xFF) << 16) | ((y & 0xFF) << 24)


def unpad(word):
    """Inverse of pad(): (buttons, x, y)."""
    x = (word >> 16) & 0xFF
    y = (word >> 24) & 0xFF
    return word & 0xFFFF, x - 256 if x > 127 else x, y - 256 if y > 127 else y


class EmuError(RuntimeError):
    pass


class EmuCrash(EmuError):
    """The emulator itself (not the emulated game) stopped or stalled."""


_DEBUG_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_int, ctypes.c_char_p)
_STATE_MAGIC = b"GHS1"
STATE_HEADER = 40             # magic, 6 section sizes, frame counter, controller mask, reserved
_instance_alive = False


class Emu:
    """One emulated console. Only one instance per process (the core keeps global state)."""

    def __init__(self, rom_path, cpu=CPU_DYNAREC, controllers=(1, 0, 0, 0), msg_level=1,
                 count_per_op=0, fixed_time=946684800, boot_timeout=60.0, libdir=None,
                 disable_extra_mem=False, save_type=None, video="null"):
        """rom_path: .z64/.v64/.n64 image. cpu: 0 pure interpreter, 1 cached interpreter, 2 dynarec.
        controllers: the 4 ports, each 0 empty, 1 a pad, 2 a pad with memory pak, 3 a pad with rumble pak
        (PAD_* constants). fixed_time: Unix time the cartridge clock is frozen at. count_per_op: 0 = per-game value from mupen64plus.ini.
        save_type: None = from the ROM database, else one of SAVE_TYPES ("flash", "sram", ...).
        video: "null" = our null renderer that draws nothing but signals RDP-done after every display
        list (needed by games that wait for it); "none" = the core's built-in dummy, which never does."""
        global _instance_alive
        if _instance_alive:
            raise EmuError("only one Emu per process; use fleet.py for many")
        libdir = libdir or LIBDIR
        self.rom_path = os.path.abspath(rom_path)
        self.cpu = cpu
        self._closed = True
        self._tmp = tempfile.mkdtemp(prefix="ghemu_", dir="/dev/shm" if os.path.isdir("/dev/shm") else None)
        for sub in ("cfg", "data", "cache", "save"):
            os.mkdir(os.path.join(self._tmp, sub))

        try:
            self.core = ctypes.CDLL(os.path.join(libdir, "libmupen64plus.so.2"), mode=ctypes.RTLD_GLOBAL)
            self.host = ctypes.CDLL(os.path.join(libdir, "libm64host.so"))
            self.rsp = ctypes.CDLL(os.path.join(libdir, "mupen64plus-rsp-hle.so"))
            self.video = ctypes.CDLL(os.path.join(libdir, "libm64nullvideo.so")) if video == "null" else None
        except OSError as ex:
            raise EmuError("native libraries missing in %s (run build.sh): %s" % (libdir, ex))
        self._proto()
        core, host = self.core, self.host
        host.hs_reset_host()
        host.hs_set_msg_level(msg_level)
        # bits 0-3: plugged in; bits 4-11: pak type per port (0 none, 1 memory, 2 rumble)
        self._ctrl_mask = sum((1 << i) | (max(int(controllers[i]) - 1, 0) << (4 + 2 * i)) for i in range(4) if controllers[i])
        for i in range(4):
            host.hs_set_controller(i, 1 if controllers[i] else 0, max(int(controllers[i]), 1))

        dbg = ctypes.cast(host.hs_debug_callback, ctypes.c_void_p)
        self._ctx = [ctypes.c_char_p(b"core"), ctypes.c_char_p(b"rsp"), ctypes.c_char_p(b"input")]
        # ROM database with per-game settings (save type, CountPerOp, ...) sits next to the libraries
        self._check(core.CoreStartup(0x020001, os.path.join(self._tmp, "cfg").encode(), libdir.encode(),
                                     self._ctx[0], dbg, None, None), "CoreStartup")
        core.ConfigOverrideUserPaths(os.path.join(self._tmp, "data").encode(),
                                     os.path.join(self._tmp, "cache").encode())
        sec = ctypes.c_void_p()
        self._check(core.ConfigOpenSection(b"Core", ctypes.byref(sec)), "ConfigOpenSection")

        def cfg_int(name, v, typ=M64TYPE_INT):
            iv = ctypes.c_int(v)
            self._check(core.ConfigSetParameter(sec, name, typ, ctypes.byref(iv)), "ConfigSet " + name.decode())

        def cfg_str(name, v):
            self._check(core.ConfigSetParameter(sec, name, M64TYPE_STRING, ctypes.c_char_p(v)), "ConfigSet")

        cfg_int(b"R4300Emulator", cpu)
        cfg_int(b"RandomizeInterrupt", 0, M64TYPE_BOOL)     # no rand() jitter on PI/SI interrupts
        cfg_int(b"OnScreenDisplay", 0, M64TYPE_BOOL)
        cfg_int(b"AutoStateSlotIncrement", 0, M64TYPE_BOOL)
        cfg_int(b"EnableDebugger", 0, M64TYPE_BOOL)
        cfg_int(b"DisableExtraMem", 1 if disable_extra_mem else 0, M64TYPE_BOOL)
        cfg_int(b"CountPerOp", count_per_op)
        cfg_int(b"CountPerOpDenomPot", 0)
        cfg_int(b"SiDmaDuration", -1)
        save_dir = os.path.join(self._tmp, "save") + os.sep
        cfg_str(b"SaveStatePath", save_dir.encode())
        cfg_str(b"SaveSRAMPath", save_dir.encode())          # private and empty: no stale save files
        cfg_str(b"ScreenshotPath", save_dir.encode())
        core.CoreHsSetFixedTime(int(fixed_time))
        core.CoreHsSetViHook(ctypes.cast(host.hs_vi_hook, ctypes.c_void_p))

        rom = open(self.rom_path, "rb").read()
        self.rom_sha1 = hashlib.sha1(rom).hexdigest()
        self.rom_size = len(rom)
        self._check(core.CoreDoCommand(M64CMD_ROM_OPEN, len(rom), rom), "ROM_OPEN (not an N64 ROM?)")
        hdr = ctypes.create_string_buffer(64)
        core.CoreDoCommand(M64CMD_ROM_GET_HEADER, 64, hdr)
        # the core keeps the header in native .z64 (big-endian) byte order
        self.rom_name = "".join(chr(b) if 32 <= b < 127 else " " for b in hdr.raw[0x20:0x34]).strip()
        self.rom_crc = (struct.unpack(">I", hdr.raw[0x10:0x14])[0], struct.unpack(">I", hdr.raw[0x14:0x18])[0])
        self.rom_country = hdr.raw[0x3E]

        self.rom_cart_id = hdr.raw[0x3C:0x3E].decode("ascii", "replace")
        rs = ctypes.create_string_buffer(_ROM_SETTINGS_SIZE)
        core.CoreDoCommand(M64CMD_ROM_GET_SETTINGS, _ROM_SETTINGS_SIZE, rs)
        if save_type is None and self.rom_cart_id == "ZS" and rs.raw[289] != SAVE_TYPES["flash"]:
            # Majora's Mask images the ROM database does not know (e.g. the decompressed rebuild)
            # would otherwise fall back to a 4 kbit EEPROM; the cartridge has FlashRAM.
            save_type = "flash"
        if save_type is not None:
            ctypes.memset(ctypes.byref(rs, 289), SAVE_TYPES[save_type], 1)
            self._check(core.CoreDoCommand(M64CMD_ROM_SET_SETTINGS, _ROM_SETTINGS_SIZE, rs), "ROM_SET_SETTINGS")
        self.rom_settings = {
            "goodname": rs.raw[:256].split(b"\0", 1)[0].decode("utf8", "replace"),
            "md5": rs.raw[256:289].split(b"\0", 1)[0].decode("ascii", "replace").lower(),
            "save_type": {v: k for k, v in SAVE_TYPES.items()}.get(rs.raw[289], str(rs.raw[289])),
            "status": rs.raw[290], "players": rs.raw[291], "rumble": rs.raw[292],
            "disable_extra_mem": rs.raw[296],
            "count_per_op": struct.unpack_from("=I", rs.raw, 300)[0],
            "si_dma_duration": struct.unpack_from("=I", rs.raw, 304)[0],
            "in_database": rs.raw[290] != 0 or b"(unknown rom)" not in rs.raw[:256],
        }

        self._check(self.host.PluginStartup(core._handle, self._ctx[2], dbg), "input PluginStartup")
        self._check(self.rsp.PluginStartup(core._handle, self._ctx[1], dbg), "rsp PluginStartup")
        # audio stays on the core's built-in dummy plugin (nothing is attached); attach order matters
        if self.video is not None:
            self.video.PluginStartup.argtypes = [ctypes.c_void_p] * 3
            self.video.HsVideoDlistCount.restype = ctypes.c_ulonglong
            self._check(self.video.PluginStartup(core._handle, None, dbg), "video PluginStartup")
            self._check(core.CoreAttachPlugin(M64PLUGIN_GFX, self.video._handle), "attach video")
        self._check(core.CoreAttachPlugin(M64PLUGIN_INPUT, self.host._handle), "attach input")
        self._check(core.CoreAttachPlugin(M64PLUGIN_RSP, self.rsp._handle), "attach rsp")
        off = ctypes.c_int(0)
        core.CoreDoCommand(M64CMD_CORE_STATE_SET, M64CORE_SPEED_LIMITER, ctypes.byref(off))
        # the RSP plugin keeps its audio state in a static that survives a closed ROM: clear it, so that a
        # second Emu in one process starts from the same machine as a fresh process does
        self.rsp.HsRspStateLoad(ctypes.create_string_buffer(self.rsp.HsRspStateSize()))
        # the same goes for the core's exception counters: without this, a crash in one Emu made health()
        # call the next Emu of the process crashed as well
        ctypes.memset(core.CoreHsGetExcInfo(), 0, 128 * 4)

        _instance_alive = True
        self._closed = False
        self._exec_rc = None
        self._thread = threading.Thread(target=self._exec, name="m64p-emu", daemon=True)
        self._thread.start()
        r = host.hs_wait_parked(boot_timeout)
        if r != 0:
            raise EmuCrash("core did not reach the first vertical interrupt (code %d, exec rc %r, last error %r)"
                           % (r, self._exec_rc, host.hs_last_error().decode("utf8", "replace")))

        self.rdram_size = core.CoreHsRdramSize()
        self._rdram = core.DebugMemGetPointer(M64P_DBG_PTR_RDRAM)
        self._core_state_size = core.CoreHsStateSize()
        self._rsp_state_size = self.rsp.HsRspStateSize()
        self._exc = ctypes.cast(core.CoreHsGetExcInfo(), ctypes.POINTER(ctypes.c_uint32 * 128)).contents
        self._pc = ctypes.cast(core.DebugGetCPUDataPtr(M64P_CPU_PC), ctypes.POINTER(ctypes.c_uint32))
        self._gpr = ctypes.cast(core.DebugGetCPUDataPtr(M64P_CPU_REG_REG), ctypes.POINTER(ctypes.c_int64 * 32))
        self._cp0 = ctypes.cast(core.DebugGetCPUDataPtr(M64P_CPU_REG_COP0), ctypes.POINTER(ctypes.c_uint32 * 32))
        self._media = []
        for i in range(4):
            sz = ctypes.c_size_t(0)
            p = core.CoreHsGetMedia(i, ctypes.byref(sz))
            self._media.append((p, sz.value if p else 0))
        self.frame = 1                 # VIs since power-on of *this* timeline (reset by load_state)
        self.total_frames = 0          # frames emulated by this process
        self.total_seconds = 0.0
        self.last_fps = 0.0
        self.last_status = RUN_OK
        self._exc_base = [0] * 32
        self._stats = (ctypes.c_uint64 * 12)()

    # ------------------------------------------------------------------ plumbing
    def _proto(self):
        c, h, r = self.core, self.host, self.rsp
        vp, i, u32, sz = ctypes.c_void_p, ctypes.c_int, ctypes.c_uint32, ctypes.c_size_t
        c.CoreStartup.argtypes = [i, ctypes.c_char_p, ctypes.c_char_p, vp, vp, vp, vp]
        c.CoreDoCommand.argtypes = [i, i, vp]
        c.CoreAttachPlugin.argtypes = [i, vp]
        c.CoreDetachPlugin.argtypes = [i]
        c.ConfigOpenSection.argtypes = [ctypes.c_char_p, ctypes.POINTER(vp)]
        c.ConfigSetParameter.argtypes = [vp, ctypes.c_char_p, i, vp]
        c.ConfigOverrideUserPaths.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
        c.DebugMemGetPointer.restype = vp
        c.DebugMemGetPointer.argtypes = [i]
        c.DebugGetCPUDataPtr.restype = vp
        c.DebugGetCPUDataPtr.argtypes = [i]
        c.CoreHsSetViHook.argtypes = [vp]
        c.CoreHsSetFixedTime.argtypes = [ctypes.c_longlong]
        c.CoreHsStateSize.restype = sz
        c.CoreHsRdramSize.restype = sz
        c.CoreHsGetMedia.restype = vp
        c.CoreHsGetMedia.argtypes = [i, ctypes.POINTER(sz)]
        c.CoreHsGetExcInfo.restype = vp
        c.CoreHsGetViCount.restype = ctypes.c_uint
        h.PluginStartup.argtypes = [vp, vp, vp]
        h.hs_wait_parked.argtypes = [ctypes.c_double]
        h.hs_run.argtypes = [vp, ctypes.c_long, ctypes.c_long, i, ctypes.c_double]
        h.hs_save.restype = ctypes.c_long
        h.hs_save.argtypes = [vp, sz]
        h.hs_load.restype = ctypes.c_long
        h.hs_load.argtypes = [vp, sz]
        h.hs_last_error.restype = ctypes.c_char_p
        h.hs_stats.argtypes = [vp]
        h.hs_set_controller.argtypes = [i, i, i]
        h.hs_rdram_read.argtypes = [vp, u32, vp, u32]
        h.hs_rdram_write.argtypes = [vp, u32, vp, u32]
        h.hs_rdram_fnv.restype = ctypes.c_uint64
        h.hs_rdram_fnv.argtypes = [vp, u32, u32]
        r.PluginStartup.argtypes = [vp, vp, vp]
        r.HsRspStateSize.restype = ctypes.c_uint
        r.HsRspStateSave.argtypes = [vp]
        r.HsRspStateLoad.argtypes = [vp]

    def _check(self, rc, what):
        if rc != 0:
            raise EmuError("%s failed with m64p_error %d (%s)" %
                           (what, rc, self.host.hs_last_error().decode("utf8", "replace")))

    def _exec(self):
        self._exec_rc = self.core.CoreDoCommand(M64CMD_EXECUTE, 0, None)
        self.host.hs_core_exited()

    # ------------------------------------------------------------------ running
    def run(self, frames, inputs=None, per_poll=False, stop_on_polls=False, timeout=None):
        """Advance `frames` vertical interrupts.

        inputs: None (neutral), or a sequence of samples; each sample is either one int (controller 1,
        see pad()) or a sequence of up to 4 ints (controllers 1-4). Sample k is what the game sees on
        every controller poll during frame k; the last sample is held if the list is shorter.
        per_poll=True switches to .m64 semantics: sample k answers the k-th poll of each controller.
        stop_on_polls=True (with per_poll) parks at the first VI after the samples are used up.
        A numpy uint32 array of shape (n, 4) or raw bytes (n*16, native uint32) are passed through as is.
        Returns the number of frames actually emulated. Raises EmuCrash if the emulator itself dies or
        stalls (see health() for crashes of the *emulated* machine)."""
        if frames <= 0:
            return 0
        buf, n = self._pack_inputs(inputs)
        flags = (1 if per_poll else 0) | (2 if stop_on_polls else 0)
        if timeout is None:
            timeout = 30.0 + frames * 0.05
        t0 = time.perf_counter()
        st = self.host.hs_run(buf, n, frames, flags, float(timeout))
        dt = time.perf_counter() - t0
        self.last_status = st
        if st != RUN_OK:
            raise EmuCrash({RUN_TIMEOUT: "emulation thread stalled (no vertical interrupt within %.0f s)" % timeout,
                            RUN_CORE_EXITED: "core stopped: " + self.host.hs_last_error().decode("utf8", "replace"),
                            RUN_NOT_PARKED: "emulator is not parked"}.get(st, "run failed %d" % st))
        self.host.hs_stats(self._stats)
        done = int(self._stats[11])
        self.frame += done
        self.total_frames += done
        self.total_seconds += dt
        self.last_fps = done / dt if dt > 0 else 0.0
        return done

    def reset(self, hard=False):
        """Press the console's reset button (hard=False: the game gets its half second of warning, then the
        CPU restarts and RAM survives) or switch it off and on (hard=True: RAM is cleared, the save file stays).
        Takes effect during the next run()."""
        self._check(self.core.CoreDoCommand(M64CMD_RESET, 1 if hard else 0, None), "RESET")
        if hard:
            self.rsp.HsRspStateLoad(ctypes.create_string_buffer(self._rsp_state_size))

    def step(self, buttons=0, x=0, y=0):
        """Advance exactly one frame with one controller-1 sample."""
        return self.run(1, [pad(buttons, x, y)])

    @staticmethod
    def _pack_inputs(inputs):
        if inputs is None:
            return None, 0
        if isinstance(inputs, (bytes, bytearray, memoryview)):
            b = bytes(inputs)
            return b, len(b) // 16
        if hasattr(inputs, "dtype"):          # numpy
            import numpy as np
            a = np.ascontiguousarray(inputs, dtype=np.uint32)
            if a.ndim == 1:
                z = np.zeros((a.shape[0], 4), dtype=np.uint32)
                z[:, 0] = a
                a = z
            return a.tobytes(), a.shape[0]
        n = len(inputs)
        if n == 0:
            return None, 0
        flat = []
        for s in inputs:
            if isinstance(s, int):
                flat += (s & 0xFFFFFFFF, 0, 0, 0)
            else:
                s = [v & 0xFFFFFFFF for v in s] + [0, 0, 0, 0]
                flat += s[:4]
        return struct.pack("=%dI" % (4 * n), *flat), n

    @property
    def fps(self):
        """Average emulated frames per wall-clock second over every run() of this instance."""
        return self.total_frames / self.total_seconds if self.total_seconds > 0 else 0.0

    # ------------------------------------------------------------------ RAM (big-endian, by N64 address)
    def _off(self, addr, n):
        seg = addr >> 29
        if seg in (4, 5):                      # KSEG0 0x80000000 / KSEG1 0xA0000000
            off = addr & 0x1FFFFFFF
        elif addr < self.rdram_size:           # already a physical RDRAM offset
            off = addr
        else:
            raise EmuError("address 0x%08X is not RDRAM (only KSEG0/KSEG1 direct-mapped RAM is supported)" % addr)
        if off + n > self.rdram_size:
            raise EmuError("address 0x%08X+%d is past the end of RDRAM (0x%X bytes)" % (addr, n, self.rdram_size))
        return off

    def read(self, addr, n):
        """n bytes at N64 address addr, in console (big-endian) byte order."""
        off = self._off(addr, n)
        buf = ctypes.create_string_buffer(n)
        self.host.hs_rdram_read(self._rdram, off, buf, n)
        return buf.raw

    def write(self, addr, data, code=False):
        """Write bytes (console byte order). code=True: the bytes are instructions; recompiled code is
        dropped by a savestate round trip so that the dynarec sees the change."""
        data = bytes(data)
        off = self._off(addr, len(data))
        self.host.hs_rdram_write(self._rdram, off, data, len(data))
        if code:
            self.load_state(self.save_state())

    def read_u8(self, a): return self.read(a, 1)[0]
    def read_s8(self, a): return struct.unpack(">b", self.read(a, 1))[0]
    def read_u16(self, a): return struct.unpack(">H", self.read(a, 2))[0]
    def read_s16(self, a): return struct.unpack(">h", self.read(a, 2))[0]
    def read_u32(self, a): return struct.unpack(">I", self.read(a, 4))[0]
    def read_s32(self, a): return struct.unpack(">i", self.read(a, 4))[0]
    def read_f32(self, a): return struct.unpack(">f", self.read(a, 4))[0]
    def write_u8(self, a, v): self.write(a, struct.pack(">B", v & 0xFF))
    def write_u16(self, a, v): self.write(a, struct.pack(">H", v & 0xFFFF))
    def write_u32(self, a, v): self.write(a, struct.pack(">I", v & 0xFFFFFFFF))
    def write_f32(self, a, v): self.write(a, struct.pack(">f", v))

    def read_ranges(self, ranges):
        """[(addr, length), ...] -> list of bytes."""
        return [self.read(a, n) for a, n in ranges]

    def ram(self):
        """All of RDRAM as bytes in console byte order (8 MB with the expansion pak)."""
        return self.read(0x80000000, self.rdram_size)

    def ram_hash(self, addr=0x80000000, n=None):
        """SHA-256 of a RAM range (default: all of RDRAM)."""
        return hashlib.sha256(self.read(addr, self.rdram_size if n is None else n)).hexdigest()

    def ram_fingerprint(self, addr=0x80000000, n=None):
        """Fast 64-bit FNV-1a of a RAM range, computed natively without copying."""
        n = self.rdram_size if n is None else n
        return self.host.hs_rdram_fnv(self._rdram, self._off(addr, n), n)

    # ------------------------------------------------------------------ CPU state
    @property
    def pc(self):
        """Program counter as of the last interrupt (only updated at interrupts in dynarec mode)."""
        return self._pc[0]

    def gpr(self, i):
        return self._gpr.contents[i] & 0xFFFFFFFFFFFFFFFF

    def cp0(self, i):
        return self._cp0.contents[i]

    def cpu_fingerprint(self):
        return hashlib.sha256(bytes(self._gpr.contents) + bytes(self._cp0.contents) +
                              struct.pack("=I", self.pc)).hexdigest()

    # ------------------------------------------------------------------ savestates
    def state_size(self):
        return STATE_HEADER + self._core_state_size + self._rsp_state_size + sum(s for _, s in self._media)

    def save_state(self, into=None):
        """Snapshot the whole machine into memory. Returns a bytearray (or fills and returns `into`, a
        bytearray of state_size() bytes, to avoid the allocation). Contains: the stock mupen64plus
        savestate, the RSP-HLE audio state and the save media (EEPROM / FlashRAM / SRAM / paks)."""
        total = self.state_size()
        buf = into if into is not None else bytearray(total)
        if len(buf) < total:
            raise EmuError("state buffer too small")
        cbuf = (ctypes.c_ubyte * total).from_buffer(buf)
        base = ctypes.addressof(cbuf)
        sizes = [self._core_state_size, self._rsp_state_size] + [s for _, s in self._media]
        struct.pack_into("<4s9I", buf, 0, _STATE_MAGIC, *sizes, self.frame, self._ctrl_mask, 0)
        pos = STATE_HEADER
        r = self.host.hs_save(base + pos, self._core_state_size)
        if r != self._core_state_size:
            raise EmuError("savestate failed (%d)" % r)
        pos += self._core_state_size
        self.rsp.HsRspStateSave(base + pos)
        pos += self._rsp_state_size
        for p, s in self._media:
            if s:
                ctypes.memmove(base + pos, p, s)
                pos += s
        del cbuf
        return buf

    def load_state(self, state, force=False, _skip_rsp=False):
        """Restore a snapshot made by save_state() (same ROM, same build, same controllers plugged in;
        force=True skips the controller check)."""
        if isinstance(state, (bytes, memoryview)):
            state = bytearray(state)
        magic, core_n, rsp_n, m0, m1, m2, m3, frame, ctrl, _ = struct.unpack_from("<4s9I", state, 0)
        if magic != _STATE_MAGIC:
            raise EmuError("not a glitch-hunt state")
        if core_n != self._core_state_size or rsp_n != self._rsp_state_size or \
                [m0, m1, m2, m3] != [s for _, s in self._media]:
            raise EmuError("state layout does not match this emulator build / ROM")
        if ctrl != self._ctrl_mask and not force:
            raise EmuError("state was made with controller ports %s plugged in, this emulator has %s"
                           % (bin(ctrl), bin(self._ctrl_mask)))
        cbuf = (ctypes.c_ubyte * len(state)).from_buffer(state)
        base = ctypes.addressof(cbuf)
        pos = STATE_HEADER
        r = self.host.hs_load(base + pos, core_n)
        if r != 1:
            raise EmuError("load_state failed (%d): %s" % (r, self.host.hs_last_error().decode("utf8", "replace")))
        pos += core_n
        if not _skip_rsp:              # (tests only: behave like a stock savestate)
            self.rsp.HsRspStateLoad(base + pos)
        pos += rsp_n
        for p, s in self._media:
            if s:
                ctypes.memmove(p, base + pos, s)
                pos += s
        del cbuf
        self.frame = frame
        self.reset_exceptions()

    def save_state_file(self, path, level=1):
        """Savestate to a file (zlib-compressed container; ~1-2 MB for a typical game)."""
        st = self.save_state()
        with open(path, "wb") as f:
            f.write(b"GHSZ" + zlib.compress(bytes(st), level))
        return st

    def load_state_file(self, path):
        st = read_state_file(path)
        self.load_state(st)
        return st

    def export_stock_savestate(self, path):
        """Write the core part as a stock mupen64plus .st file (gzip), loadable by a normal mupen64plus."""
        import gzip
        st = self.save_state()
        with gzip.open(path, "wb", compresslevel=1) as f:
            f.write(bytes(st[STATE_HEADER:STATE_HEADER + self._core_state_size]))

    def import_stock_savestate(self, path):
        """Load a stock mupen64plus .st file (RSP audio state and save media keep their current values)."""
        import gzip
        raw = gzip.open(path, "rb").read()
        if len(raw) < self._core_state_size:
            raise EmuError("stock savestate too short")
        st = self.save_state()
        st[STATE_HEADER:STATE_HEADER + self._core_state_size] = raw[:self._core_state_size]
        self.load_state(st)

    # ------------------------------------------------------------------ crash / hang detection
    def exceptions(self):
        """CPU exceptions taken since the last reset_exceptions() / load_state():
        {name: (count, pc_at_last, bad_address_at_last, frames_ago)}; interrupts are left out."""
        out = {}
        vi = self.core.CoreHsGetViCount()
        e = self._exc
        for code in range(1, 32):
            n = e[code] - self._exc_base[code]
            if n:
                out[EXC_NAMES.get(code, "exc%d" % code)] = (n, e[32 + code], e[64 + code], vi - e[96 + code])
        return out

    def reset_exceptions(self):
        self._exc_base = [self._exc[i] for i in range(32)]

    def health(self, poll_stall_frames=60):
        """Generic liveness report of the emulated machine after a run().

        fatal_exceptions: exception kinds a healthy game never takes (TLB miss on a wild pointer, ...).
            On a real console these land in the game's own fault handler ("crash screen").
        frames_since_poll: VIs since the game last read a controller; a game whose main loop or pad
            thread died stops polling. Not conclusive on its own (Zelda's fault screen keeps polling).
        Game-specific checks (a frame counter that must keep moving, the fault-manager flag) belong on
        top of this, via read_u32()."""
        self.host.hs_stats(self._stats)
        exc = self.exceptions()
        fatal = {k: v for k, v in exc.items() if k in [EXC_NAMES.get(c) for c in FATAL_EXC]}
        since = int(self._stats[6]) - int(self._stats[5])
        return {
            "emulator_alive": self._thread.is_alive() and self.last_status == RUN_OK,
            "fatal_exceptions": fatal,
            "exceptions": exc,
            "frames_since_poll": since,
            "polls_last_run": [int(self._stats[7 + i]) for i in range(4)],
            "display_lists": int(self.video.HsVideoDlistCount()) if self.video is not None else None,
            "input_stalled": since >= poll_stall_frames,
            "crashed": bool(fatal),
            "pc": self.pc,
        }

    # ------------------------------------------------------------------ teardown
    def close(self):
        global _instance_alive
        if self._closed:
            return
        self._closed = True
        try:
            self.core.CoreDoCommand(M64CMD_STOP, 0, None)
            self.host.hs_quit()
            self._thread.join(10)
            if not self._thread.is_alive():
                self.core.CoreDetachPlugin(M64PLUGIN_RSP)
                self.core.CoreDetachPlugin(M64PLUGIN_INPUT)
                if self.video is not None:
                    self.core.CoreDetachPlugin(M64PLUGIN_GFX)
                self.core.CoreDoCommand(M64CMD_ROM_CLOSE, 0, None)
                self.rsp.PluginShutdown()
                self.core.CoreShutdown()
                _instance_alive = False
        finally:
            shutil.rmtree(self._tmp, ignore_errors=True)

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()

    def __del__(self):
        try:
            self.close()
        except Exception:
            pass


def read_state_file(path):
    """File written by Emu.save_state_file() -> bytearray usable with Emu.load_state()."""
    raw = open(path, "rb").read()
    if raw[:4] == b"GHSZ":
        return bytearray(zlib.decompress(raw[4:]))
    if raw[:4] == _STATE_MAGIC:
        return bytearray(raw)
    raise EmuError("%s is not a glitch-hunt state file" % path)


def find_test_rom():
    """The freely redistributable mupen64plus test ROM (GPL, from the mupen64plus-rom repository)."""
    for p in (os.environ.get("GH_TEST_ROM", ""), "/home/user/ext/mupen64plus-rom/m64p_test_rom.v64"):
        if p and os.path.isfile(p):
            return p
    raise EmuError("test ROM not found; run build.sh or set GH_TEST_ROM")


if __name__ == "__main__":
    import sys
    rom = sys.argv[1] if len(sys.argv) > 1 else find_test_rom()
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 1000
    with Emu(rom, msg_level=2) as e:
        print("rom: %r crc %08X-%08X sha1 %s rdram %d MB" % (e.rom_name, e.rom_crc[0], e.rom_crc[1], e.rom_sha1,
                                                             e.rdram_size >> 20))
        e.run(n)
        print("ran %d frames at %.0f frames/s; ram sha256 %s" % (n, e.last_fps, e.ram_hash()))
        print("health:", e.health())
