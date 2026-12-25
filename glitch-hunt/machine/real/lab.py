"""lab.py: put Link anywhere in the REAL game with any items, then play with buttons only.

    from lab import Lab
    L = Lab()
    L.setup(day=2, clock="22:10", c=("OCARINA_OF_TIME", "DEKU_STICK", "MASK_ROMANI"), flags={"26_40": 0})
    L.warp("EAST_CLOCK_TOWN", 7)
    s = L.save(); L.play("A", 1); L.play("R", 40); print(L.where())

Setting up (setup, warp, place) writes memory. A test only counts if everything after the setup is play() / wait().
play(buttons, n, x, y) holds a controller sample for n GAME UPDATES (20 a second in normal play, 3 video frames each).
The game file stays outside this repository: $MM_ROM, or the path below."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
for d in ("../emu", "../search"):
    sys.path.insert(0, os.path.join(HERE, d))
from emu import Emu                      # noqa: E402
from emu_adapter import MupenAdapter     # noqa: E402
from ramap import RamMap                 # noqa: E402
from ramio import Pad                    # noqa: E402
import ramio as R                        # noqa: E402

ROM = os.environ.get("MM_ROM", "/tmp/claude-0/s/758334020455/scratchpad/rom/mm.z64")
STATE = os.environ.get("MM_STATE", "/home/user/ext/glitch-hunt-emu/runs/game/in_game.ghs")
SAVE = 0x801EF670
INFO = SAVE + 0x24
EQUIPS, INV, WEEK = INFO + 0x28, INFO + 0x4C, INFO + 0xED4
FORMS = {"deity": 0, "goron": 1, "zora": 2, "deku": 3, "human": 4}
ITEM_SLOTS = ("OCARINA_OF_TIME BOW ARROW_FIRE ARROW_ICE ARROW_LIGHT MOONS_TEAR BOMB BOMBCHU DEKU_STICK DEKU_NUT MAGIC_BEANS ROOM_KEY "
              "POWDER_KEG PICTOGRAPH_BOX LENS_OF_TRUTH HOOKSHOT SWORD_GREAT_FAIRY LETTER_TO_KAFEI BOTTLE POTION_RED POTION_GREEN "
              "POTION_BLUE NONE NONE MASK_POSTMAN MASK_ALL_NIGHT MASK_BLAST MASK_STONE MASK_GREAT_FAIRY MASK_DEKU MASK_KEATON "
              "MASK_BREMEN MASK_BUNNY MASK_DON_GERO MASK_SCENTS MASK_GORON MASK_ROMANI MASK_CIRCUS_LEADER MASK_KAFEIS_MASK "
              "MASK_COUPLE MASK_TRUTH MASK_ZORA MASK_KAMARO MASK_GIBDO MASK_GARO MASK_CAPTAIN MASK_GIANT MASK_FIERCE_DEITY").split()


class Lab:
    def __init__(self, state=STATE, rom=ROM):
        self.emu = Emu(rom)
        self.ram = MupenAdapter(self.emu)
        self.map = RamMap()
        self.enum = self.map.enums
        self.items = {k.replace("ITEM_", "", 1): v for k, v in self.enum["item"].items()}
        self.entr = {e["name"].replace("ENTR_SCENE_", ""): e["index"] for e in self.map.doc["entrance_table"]}
        if state:
            self.ram.load_state_file(state)
        self.log = []

    # -- memory
    def _base(self, key, base):
        return base if base is not None else self.play_ptr if key.startswith("play.") else self.player if key.startswith("player.") else None
    def g(self, key, base=None): return self.map.read(self.ram, key, self._base(key, base))
    def s(self, key, value, base=None): return self.map.write(self.ram, key, value, self._base(key, base))
    def u8(self, a): return R.u8(self.ram, a)
    def u16(self, a): return R.u16(self.ram, a)
    def s16(self, a): return R.s16(self.ram, a)
    def u32(self, a): return R.u32(self.ram, a)
    def f32(self, a): return R.f32(self.ram, a)
    def w8(self, a, v): R.w8(self.ram, a, v)
    def w16(self, a, v): R.w16(self.ram, a, v)
    def w32(self, a, v): R.w32(self.ram, a, v)
    def wf(self, a, v): R.wf32(self.ram, a, v)
    @property
    def play_ptr(self): return self.u32(0x801E3FB0)
    def item(self, n): return n if isinstance(n, int) else self.items[n]

    def flag(self, name, value=None):
        """Week event flag by its byte_mask name ("26_40"); read, or set to 0/1."""
        i, m = name.split("_"); a, m = WEEK + int(i), int(m, 16)
        if value is None: return int(bool(self.u8(a) & m))
        self.w8(a, (self.u8(a) | m) if value else (self.u8(a) & ~m))

    # -- setting up (writes memory)
    def setup(self, day=1, clock="12:00", form="human", hearts=16, magic=True, rupees=50, wallet=2, bank=0, c=("OCARINA_OF_TIME", "BOMB", "BOW"),
              b="SWORD_KOKIRI", items=None, flags=None, mask=0, songs=0x3FFC0, ammo=30, inventory=True, shield=1, owls=0xFFFF, remains=0):
        w8, w16, w32 = self.w8, self.w16, self.w32
        w8(SAVE + 5, 1); w8(SAVE + 0x22, 1)                                   # past the first cycle, Tatl is here
        if inventory:
            for k, n in enumerate(ITEM_SLOTS): w8(INV + k, self.items.get(n, 0xFF))
            for k in range(24): w8(INV + 0x30 + k, ammo)
            w8(INV + 0x30 + 12, 1); w8(INV + 0x30 + 5, 1)                     # powder keg, deed
        for slot, n in (items or {}).items(): w8(INV + slot, self.item(n))
        w32(INV + 0x48, 3 | 3 << 3 | wallet << 12 | 1 << 17 | 1 << 20)
        w32(INV + 0x4C, songs | 1 << 18 | remains)
        w16(INFO + 0x10, hearts * 16); w16(INFO + 0x12, hearts * 16)
        w8(INFO + 0x1C, int(magic)); w8(INFO + 0x1D, 0); w8(INFO + 0x14, int(magic)); w8(INFO + 0x15, 0x30 if magic else 0)
        w16(SAVE + 0x3F2E, 0x30 if magic else 0); w16(SAVE + 0x3F28, 0)
        w16(INFO + 0x16, rupees); w16(SAVE + 0x1018, 0); w16(INFO + 0x22, owls)
        w32(INFO + 0xEB8, bank)
        w8(SAVE + 0x20, FORMS[form]); w8(SAVE + 4, mask)
        sword = {"SWORD_KOKIRI": 1, "SWORD_RAZOR": 2, "SWORD_GILDED": 3}.get(b, 1)
        w16(EQUIPS + 0x20, sword | shield << 4)
        for f in range(4):
            w8(EQUIPS + 4 * f, self.item(b) if f == 0 else 0xFF if f != 3 else self.items["DEKU_NUT"])
            for k, n in enumerate(c):
                it = self.item(n); w8(EQUIPS + 4 * f + 1 + k, it)
                inv = [self.u8(INV + j) for j in range(48)]
                w8(EQUIPS + 0x10 + 4 * f + 1 + k, inv.index(it) if it in inv else 0xFF)
        for f, v in (flags or {}).items(): self.flag(f, v)
        self.clock(day, clock)

    def clock(self, day, hhmm):
        h, m = map(int, hhmm.split(":")); t = int((h * 60 + m) * 0x10000 / 1440)
        self.w16(SAVE + 0xC, t); self.w32(SAVE + 0x18, day); self.w32(SAVE + 0x1C, day)
        self.w32(SAVE + 0x10, int(h < 6 or h >= 18))

    def time(self):
        t = self.u16(SAVE + 0xC) * 1440 // 0x10000
        return "day %d %02d:%02d" % (self.u32(SAVE + 0x18), t // 60, t % 60)

    def warp(self, place, spawn=0, settle=60, cs=0):
        """Go to an entrance the way the game does (its own fade and loader). Returns where()."""
        e = place if isinstance(place, int) else self.entr[place] << 9 | spawn << 4
        self.s("play.nextEntrance", e); self.w16(SAVE + 0x3F4A, 0xFFEF); self.w32(SAVE + 8, cs)
        self.w32(SAVE + 0x3CB0, 0); self.s("play.transitionType", 2); self.s("play.transitionTrigger", 20)
        old = self.g("play.gameplayFrames")
        for _ in range(400):
            self.wait(1)
            try:
                if self.u32(SAVE) == e and self.g("play.gameplayFrames") < old and self.g("play.transitionMode") == 0: break
            except Exception: pass
        self.wait(settle)
        return self.where()

    def place(self, x, y, z, yaw=None, settle=5):
        self.s("player.actor.world.pos", (x, y, z)); self.s("player.actor.prevPos", (x, y, z)); self.s("player.actor.home.pos", (x, y, z))
        if yaw is not None:
            self.s("player.actor.world.rot", (0, yaw, 0)); self.s("player.actor.shape.rot", (0, yaw, 0)); self.s("player.yaw", yaw)
        self.wait(settle)

    # -- playing (buttons only)
    def play(self, buttons="", n=1, x=0, y=0):
        """Hold these buttons for n game updates."""
        for _ in range(n):
            f = self._frames(); k = 0
            while self._frames() == f and k < 60:
                self.ram.step(Pad.of(buttons, x, y), 1); k += 1
        self.log.append([buttons, x, y, n])
    def _frames(self): return self.u32(self.play_ptr + 0x9C)     # state.frames: one per game update, also in menus
    def wait(self, n=1): self.play("", n)
    def script(self, rows):
        for b, x, y, n in rows: self.play(b, n, x, y)            # rows as in self.log

    # -- steering: world directions turned into stick positions, as a player does by eye
    def cam_yaw(self):
        cam = self.u32(self.play_ptr + self.map.off("play.cameraPtrs") + 4 * self.g("play.activeCamId"))
        return self.s16(cam + 0x136)                             # Camera.inputDir.y
    def stick(self, yaw, mag=80):
        a = (yaw - self.cam_yaw()) * math.pi / 0x8000
        return round(-math.sin(a) * mag), round(math.cos(a) * mag)
    def yaw_to(self, x, z):
        px, _, pz = self.g("player.actor.world.pos"); return int(math.atan2(x - px, z - pz) * 0x8000 / math.pi)
    def go(self, yaw, n=1, buttons="", mag=80):
        for _ in range(n):
            x, y = self.stick(yaw, mag); self.play(buttons, 1, x, y)
    def walk_to(self, x, z, near=15, limit=400, mag=80):
        """Run in a straight line to a spot; True if reached."""
        for _ in range(limit):
            px, _, pz = self.g("player.actor.world.pos")
            d = math.hypot(x - px, z - pz)
            if d < near: return True
            self.go(self.yaw_to(x, z), 1, mag=mag if d > 60 else min(mag, 45))
        return False
    def a_button(self):
        """What the A button would do, from the game's own do-action code."""
        return dict(door=self.g("player.doorType"), text=self.g("play.msgCtx.currentTextId"))

    def save(self): return self.ram.save_state()
    def load(self, st): self.ram.load_state(st); self.log = []
    def save_file(self, path): self.emu.save_state_file(path)
    def crashed(self): return self.ram.crashed()

    # -- looking
    @property
    def player(self): return self.u32(self.play_ptr + self.map.off("play.actorCtx.actorLists") + 2 * 12 + 4)
    def scene(self): return self.map.name("scene", self.g("play.sceneId"))
    def pos(self): return tuple(round(v, 1) for v in self.g("player.actor.world.pos"))
    def action(self):
        """Name of what Link is doing (the game's Player_Action_... function)."""
        row = 0x801D0B70 + 0x1C                                 # gKaleidoMgrOverlayTable[1], the player code
        ram, vram = self.u32(row), self.u32(row + 0xC)
        return self.map.player_func(self.g("player.actionFunc") - ram + vram)
    def actors(self, name=None):
        """[(name, address, params, (x, y, z))] of every live actor."""
        out, base = [], self.play_ptr + self.map.off("play.actorCtx.actorLists")
        for c in range(12):
            a = self.u32(base + 12 * c + 4)
            while a:
                n = self.map.name("actor", self.u16(a)).replace("ACTOR_", "")
                if name is None or name == n:
                    out.append((n, a, self.u16(a + 0x1C), tuple(round(self.f32(a + 0x24 + 4 * k), 1) for k in range(3))))
                a = self.u32(a + 0x12C)
        return out
    def where(self):
        return dict(scene=self.scene(), room=self.g("play.roomCtx.curRoom.num"), pos=self.pos(), yaw=self.g("player.actor.shape.rot")[1],
                    time=self.time(), text=hex(self.g("play.msgCtx.currentTextId")), msg=self.g("play.msgCtx.msgMode"), cs=self.g("player.csAction"),
                    form=self.g("player.transformation"), mask=self.g("player.currentMask"), hp=self.u16(INFO + 0x12) / 16)
