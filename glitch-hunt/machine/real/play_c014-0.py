#!/usr/bin/env python3
"""Goron roll through a wall on landing, in the real game (US version). Buttons only after the setup named below.
   lab    Marine Research Lab: human Link walks in, climbs the ladder, puts on the Goron Mask, rolls off the upper floor through the back wall.
   boss   Inverted Stone Tower Temple: through the locked boss door without the Boss Key, on to Twinmold. Setup by memory: the dungeon, the
          Eyegore already beaten (its switch opens the last room), Goron Link put on the upper floor of the last room.
   snow   Snowhead Temple, upstairs room with the pillars: through the outer wall, 600 units down into the map room. Setup by memory: Link put at the door.
Run: python3 play_c014-0.py [lab|boss|snow]   (all about 40 s)"""
import json, math, sys
from more import Lab2
from lab import SAVE

wrap = lambda a: (int(a) + 0x8000) % 0x10000 - 0x8000
FLAGS = {f: 1 for f in "31_04 31_01 31_02 80_04 79_10 88_20 88_10 74_20".split()}      # first-visit scenes already seen


class G(Lab2):
    rot = lambda s: s.g("player.actor.shape.rot")[1]
    room = lambda s: s.g("play.roomCtx.curRoom.num")
    def enter(self, place, form="goron", **k):
        self.setup(**{**dict(day=1, clock="10:00", form=form, flags=FLAGS), **k}); self.warp(place, 0); self.warp(place, 0); self.clear()
    def clear(self):
        for i in range(80):
            if self.where()["cs"] == 0 and "Talk" not in self.action() and "Cs" not in self.action(): return self.wait(5)
            self.play("A" if i % 2 else "B"); self.wait(3)
    def door(self, yaw, to):
        for i in range(14):
            self.go(yaw, 2); self.play("A"); self.wait(6)
            if self.room() == to: self.wait(60); self.clear(); return True
        return False
    def face(self, yaw, mag=35):
        for i in range(14):
            self.go(yaw, 1, mag=mag)
            if abs(wrap(self.rot() - yaw)) < 80 and i > 1: break
        self.wait(4); self.play("Z", 12); self.wait(6)
    def roll(self, yaw, n, stop=True):
        """Stick towards yaw, A held from the third update. Returns his place at every update."""
        out = []
        for i in range(n):
            self.go(yaw, 1, "A" if i >= 2 else ""); out.append(self.pos())
            if stop and self.g("play.transitionTrigger"): break
        return out


def lab(L):
    L.enter("MARINE_RESEARCH_LAB", form="human", c=("MASK_GORON", "BOMB", "BOW"), flags=FLAGS); L.mark("c014-0-lab")
    for p in ((150, 0), (60, -100), (-10, -215)): L.walk_to(*p, near=10, limit=120)
    for i in range(140):                                              # up the ladder
        L.go(-21930, 1)
        if L.pos()[1] >= 160 and i > 40: break
    L.wait(20); L.play("CL")
    for i in range(60):
        L.wait(4)
        if i % 3 == 2: L.play("A")
        if "Idle" in L.action() and i > 10: break
    for p in ((-120, -200), (-215, -150), (-250, -60)): L.walk_to(*p, near=12, limit=120)
    s, rows, out = L.save(), list(L.log), {}; Y = 22528; sx, cz = math.sin(Y * math.pi / 0x8000), math.cos(Y * math.pi / 0x8000)
    for name, back in (("control, 6 units nearer to the edge", 105), ("the roll", 111)):
        L.load(s); L.log = list(rows) if name == "the roll" else []
        L.walk_to(-152.4 - sx * (back + 22), -37.6 - cz * (back + 22), near=6, limit=80, mag=40); L.wait(8); L.face(Y); p = L.pos()
        t = L.roll(Y, 45); L.wait(30); q = L.pos(); L.wait(160)
        out[name] = dict(start=p, end=q, outside=q[1] < -50, later=[L.pos(), L.scene()]); print(" ", name, json.dumps(out[name]), flush=True)
    L.export("c014-0-lab"); return out


def boss(L):
    L.enter("STONE_TOWER_TEMPLE_INVERTED"); a = L.play_ptr + L.map.off("play.actorCtx.sceneFlags.switches") + 4; L.w32(a, L.u32(a) | 1 << 5)   # Eyegore beaten
    for i in range(10): L.w8(SAVE + 0x70 + 0x50 + i, 0)               # no Boss Key in any dungeon
    L.place(-600, -295, -720, -32768, settle=6); L.door(-32768, 1); L.place(0, 65, -1790, -32768, settle=6); L.door(-32768, 8)
    print("  in the last room:", L.room() == 8, "| Boss Key:", L.u8(SAVE + 0x70 + 0x50 + 3) & 1); d = L.save()
    for key in (0, 1):
        L.load(d); L.w8(SAVE + 0x70 + 0x50 + 3, key); L.place(0, -290, -2830, -32768, settle=10); L.go(-32768, 8); L.wait(5); L.play("A"); L.wait(60)
        print("  control, A at the boss door", "with" if key else "without", "the Boss Key: text", L.where()["text"], "room", L.room(), "at", L.pos())
    L.load(d); L.place(25, 225, -2300, -32768, settle=10); s, out = L.save(), {}; Y = wrap(-32768 - 750)
    for name, n in (("control, two updates less forward", 3), ("the roll", 5)):
        L.load(s)
        if name == "the roll": L.mark("c014-0")
        for i in range(60):                                           # off the edge, down onto the narrow strip
            L.go(L.yaw_to(24, -2700), 1, mag=45)
            if L.pos()[1] < 200: break
        L.wait(40); L.go(Y, n, mag=30); L.wait(8); L.play("Z", 10); L.wait(5); p = L.pos(); t = L.roll(Y, 60)
        last = [q for q in t if q[1] > -61][-1]; L.wait(120)
        if L.room() == 10:
            before = L.pos(); L.go(-32768, 120)
            for i in range(60):
                if L.scene() != "SCENE_INISIE_R": break
                L.wait(5)
            L.wait(60)
        out[name] = dict(start=p, leaves_strip_at=last, past_door=min(q[2] for q in t) < -2890, room=L.room(), scene=L.scene(), boss_key=L.u8(SAVE + 0x70 + 0x50 + 3) & 1)
        print(" ", name, json.dumps(out[name]), flush=True)
    L.export("c014-0"); return out


def snow(L):
    L.enter("SNOWHEAD_TEMPLE"); L.place(210, 5, 1020, 16384, settle=6); L.door(16384, 2); L.place(800, 5, 0, -16384, settle=6); L.door(-16384, 4)
    L.place(0, 605, 690, 0, settle=6); L.door(0, 8); s, out = L.save(), {}; Y = 18944
    for name, px in (("control, 9 units further back", -434), ("the roll", -425)):
        L.load(s)
        if name == "the roll": L.mark("c014-0-snow")
        for p in ((-60, 880), (-60, 1200), (-200, 1400), (-300, 1340), (-460, 1190), (-560, 1190), (-560, 1300), (-540, 1400), (-500, 1577)): L.walk_to(*p, near=12, limit=100)
        L.wait(10); L.walk_to(px, 1547 + (px + 377) * -.25, near=6, limit=60, mag=40); L.wait(8); L.face(Y, 30); p = L.pos(); L.roll(Y, 75); L.wait(30); q = L.pos()
        r = dict(start=p, end=q, through=q[1] < 100 and q[0] > 300, room_loaded=L.room())
        if r["through"]:
            for d in ((420, 1200), (380, 1020), (120, 1020)): L.walk_to(*d, near=15, limit=60)
            r["at_the_way_out"] = L.pos()                               # the door is not there: solid wall
        out[name] = r; print(" ", name, json.dumps(r), flush=True)
    L.export("c014-0-snow"); return out


if __name__ == "__main__":
    L = G()
    for w in sys.argv[1:] or ["lab", "boss", "snow"]:
        print({"lab": "Marine Research Lab, back wall", "boss": "Inverted Stone Tower Temple, boss door", "snow": "Snowhead Temple, pillar room"}[w])
        dict(lab=lab, boss=boss, snow=snow)[w](L)
