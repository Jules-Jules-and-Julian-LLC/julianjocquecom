"""Unit tests on the FAKE RAM image (fakegame.py). They test the plumbing: map, snapshot,
diff, every oracle (planted violation caught, clean run silent) and the explorer loop.
They say nothing about the real game's behaviour."""
import json
import os
import shutil
import struct

import pytest

import diff
import explore
import oracles as orc
from fakegame import EXITS, FakeGame
from ramap import RamMap, default_map
from ramio import BTN_A, BTN_B, FakeRam, Pad
from snapshot import Snapshotter

M = default_map()


def run(g, pads, snapper=None, start_frame=0):
    snapper = snapper or Snapshotter(g.ram)
    seq = [snapper.take(start_frame)]
    for i, p in enumerate(pads):
        g.ram.step(p)
        seq.append(snapper.take(start_frame + i + 1))
    return seq


def hits_of(seq, name=None):
    hits = orc.run_all(seq)
    return [h for h in hits if name is None or h.oracle == name]


# ---------------------------------------------------------------- map

def test_map_offsets_match_header_comments():
    # offsets written as comments in the decomp headers, typed here by hand as an independent check
    expect = {"save.fileNum": 0x3CA0, "save.respawnFlag": 0x3CB0, "save.respawn": 0x3CB4, "save.gameMode": 0x3CA8,
              "play.sceneId": 0xA4, "play.actorCtx.actorLists": 0x1CA0 + 0x10, "play.nextEntrance": 0x1887A,
              "play.transitionTrigger": 0x18875, "play.setupExitList": 0x18860, "play.colCtx.colHeader": 0x830,
              "play.actorCtx.sceneFlags.switches": 0x1CA0 + 0x1B8, "play.gameplayFrames": 0x18840,
              "player.stateFlags1": 0xA6C, "player.stateFlags2": 0xA70, "player.stateFlags3": 0xA74,
              "player.actionFunc": 0x748, "player.heldActor": 0x34C, "player.talkActor": 0xA88,
              "player.currentMask": 0x153, "player.transformation": 0x14B, "player.invincibilityTimer": 0xD5C,
              "player.actor.world.pos": 0x24, "player.actor.floorPoly": 0x80, "player.actor.bgCheckFlags": 0x90,
              "actor.update": 0x138, "actor.next": 0x12C, "arena_node.next": 0x8, "colheader.polyList": 0x18}
    for k, off in expect.items():
        assert M.off(k) == off, k
    assert M.static_addr("save") == 0x801EF670
    assert M.size("SaveContext") == 0x48E8 and M.size("Actor") == 0x144 and M.size("ArenaNode") == 0x10
    assert len(M.fields) >= 300
    v = M.doc["verification"]
    assert v["clang_offsetof_sizeof_asserts_passed"] == 2 * v["fields_mapped"]


def test_map_encode_decode_roundtrip():
    ram = FakeRam()
    M.write(ram, "save.save.day", 3)
    M.write(ram, "save.save.saveInfo.inventory.items", list(range(48)))
    assert M.read(ram, "save.save.day") == 3
    assert M.read(ram, "save.save.saveInfo.inventory.items") == list(range(48))
    assert ram.read(0x801EF670 + 0x18, 4) == b"\x00\x00\x00\x03"          # big-endian s32
    M.write(ram, "player.actor.world.pos", (1.5, -2.0, 3.25), 0x80400000)
    assert M.read(ram, "player.actor.world.pos", 0x80400000) == (1.5, -2.0, 3.25)
    with pytest.raises(ValueError):
        M.read(ram, "player.stateFlags1")


def test_entrance_table_and_enums():
    t = M.doc["entrance_table"]
    assert len(t) == 0x6E and t[0]["name"] == "ENTR_SCENE_MAYORS_RESIDENCE" and len(t[0]["spawns"]) == 3
    assert M.enums["actor"]["ACTOR_PLAYER"] == 0 and M.enums["item"]["ITEM_NONE"] == 0xFF
    assert M.flag("PLAYER_STATE1_DEAD") == 0x80


@pytest.mark.skipif(not (shutil.which("clang") and os.path.isdir("/home/user/zeldaret/mm/include")),
                    reason="needs clang and the decomp checkout")
def test_map_regenerates_identically(tmp_path):
    import ramap
    doc = ramap.generate(out_path=str(tmp_path / "ramap.json"))
    assert doc["fields"] == M.doc["fields"]
    assert doc["symbols"] == M.doc["symbols"]


# ---------------------------------------------------------------- snapshot / diff

def test_snapshot_reads_fake_game():
    g = FakeGame()
    s = Snapshotter(g.ram).take(0)
    assert s.in_play and s.game_state["kind"] == "play" and s.play["addr"] == g.play
    assert [a.name for a in s.actors] == ["ACTOR_PLAYER", "ACTOR_EN_DOOR", "ACTOR_EN_OKUTA"]
    assert s.actors[2].params == 1 and s.actors[2].pos == (-200.0, 0.0, 120.0)
    assert s.player["addr"] == g.player and s.save["day"] == 1 and s.save["items"][0] == 0 and s.save["masks"][0] == 0xFF
    assert s.scene.exits == EXITS and s.scene.exit_count_source == "next scene data block"
    assert s.scene.floor_heights_at(0, 0) != [] and s.scene.floor_heights_at(900, 0) == []
    assert all(not a.errors for a in s.arenas.values()) and len(s.arenas["zelda_arena"].nodes) == 4
    assert s.save["respawn"][0]["entrance"] == 0xD800
    json.dumps(s.to_jsonable())


def test_snapshot_not_in_play():
    g = FakeGame()
    g.set("play.state.main", 0x80800000)
    s = Snapshotter(g.ram).take(0)
    assert not s.in_play and s.player is None and s.actors == []


def test_snapshot_identifies_other_game_states():
    g = FakeGame()
    # pretend the block is a FileSelect state: its destroy pointer matches row 5 of the overlay table
    row = M.symbols["gGameStateOverlayTable"] + 5 * M.size("GameStateOverlay")
    M.write(g.ram, "gamestate_overlay.destroy", 0x80813000, row)
    M.write(g.ram, "gamestate_overlay.instanceSize", 0x100, row)
    g.set("play.state.main", 0x80813268); g.set("play.state.destroy", 0x80813000)
    s = Snapshotter(g.ram).take(0)
    assert not s.in_play and s.game_state["kind"] == "GAMESTATE_FILE_SELECT" and s.game_state["ptr"] == g.play


def test_diff_plain_words():
    g = FakeGame()
    sn = Snapshotter(g.ram)
    a = sn.take(0)
    g.set("save.save.day", 2)
    items = g.get("save.save.saveInfo.inventory.items"); items[1] = 0x01; items[24 + 5] = 0x32
    g.set("save.save.saveInfo.inventory.items", items)
    g.set("save.save.saveInfo.playerData.rupees", 99)
    g.set("player.stateFlags1", M.flag("PLAYER_STATE1_DEAD"))
    g.set("play.actorCtx.sceneFlags.switches", [0, 1 << 3, 0, 0])
    w = bytearray(100); w[12] = 0x08
    g.set("save.save.saveInfo.weekEventReg", list(w))
    g.set("player.actor.world.pos", (0.0, 900.0, 0.0))
    new = g.spawn(M.enums["actor"]["ACTOR_EN_BOM"], 3, (5.0, 0.0, 5.0))
    g.kill(g.enemy)
    text = "\n".join(diff.describe(a, sn.take(1)))
    for needle in ("day changed from 1 to 2", "item slot", "bow", "mask slot", "rupees changed from 10 to 99",
                   "PLAYER_STATE1_DEAD", "switch flag 35 set", "weekEventReg[12] bit 3 set", "player jumped 900",
                   "actor spawned: ACTOR_EN_BOM", "actor removed: ACTOR_EN_OKUTA"):
        assert needle in text, (needle, text)
    assert diff.describe(a, a) == []


# ---------------------------------------------------------------- oracles

def clean_pads(n=200):
    pads = []
    for i in range(n):
        pads.append(Pad(BTN_A if i % 17 == 0 else 0, 60 if (i // 40) % 2 else -60, 40 if (i // 25) % 2 else -40))
    return pads


def test_clean_sequence_has_no_hits():
    g = FakeGame()
    seq = run(g, clean_pads(200))
    assert hits_of(seq) == []


def test_oracle_transition():
    hard = {int(k, 16) for k in M.doc["hardcoded_entrances"]}
    ctx = orc.OracleContext()
    unlisted = next(e for e in range(0, 0xDC00, 0x10) if ctx.entrance_lookup(e)[0] and e not in hard and e not in EXITS)

    def go(dest, nci=0xFFEF):
        g = FakeGame()
        sn = Snapshotter(g.ram)
        seq = run(g, [Pad()] * 3, sn)
        g.set("play.nextEntrance", dest); g.set("play.transitionTrigger", 20); g.set("save.nextCutsceneIndex", nci)
        return hits_of(seq + run(g, [Pad()] * 3, sn, 4), "transition")
    assert go(EXITS[0]) == []                                        # a listed exit: fine
    assert go(0xD800) == []                                          # respawn entrance: fine
    assert go(sorted(hard)[3]) == []                                 # a warp written in game code: fine
    h = go(unlisted)
    assert len(h) == 1 and "not in this scene's exit list" in h[0].summary and h[0].evidence["scene_exit_list"]
    h = go(0xFE00)
    assert len(h) == 1 and "not in the entrance table" in h[0].summary
    h = go(EXITS[0], nci=0x1234)
    assert len(h) == 1 and "illegal next cutscene index" in h[0].summary
    h = go(EXITS[0], nci=0xFFF3)
    assert len(h) == 1 and "cutscene layer" in h[0].summary
    # entrance rewritten with no transition at all
    g = FakeGame(); sn = Snapshotter(g.ram)
    seq = run(g, [Pad()] * 3, sn); g.set("save.save.entrance", EXITS[0] + 0x4000)
    h = hits_of(seq + run(g, [Pad()] * 40, sn, 4), "transition")
    assert any("with no transition in progress" in x.summary for x in h)
    assert any("does not match the saved entrance" in x.summary or "not in the entrance table" in x.summary for x in h)


def test_oracle_unexplained_gain():
    def go(explain):
        g = FakeGame(); sn = Snapshotter(g.ram)
        seq = run(g, [Pad()] * 5, sn)
        if explain:
            g.set("player.getItemId", 0x32)
        items = g.get("save.save.saveInfo.inventory.items"); items[24 + 5] = 0x32
        g.set("save.save.saveInfo.inventory.items", items)
        g.set("save.save.saveInfo.inventory.questItems", 1 << 6)
        g.set("save.save.saveInfo.playerData.healthCapacity", 0x40)
        return hits_of(seq + run(g, [Pad()] * 5, sn, 6), "unexplained_gain")
    assert go(True) == []
    h = go(False)
    text = " | ".join(x.summary for x in h)
    assert len(h) == 3 and "ITEM_MASK_DEKU" in text and "QUEST_SONG_SONATA" in text and "heart container" in text


def test_oracle_out_of_bounds():
    def go(pos, void=False, frozen=False):
        g = FakeGame(); sn = Snapshotter(g.ram)
        seq = run(g, [Pad()] * 3, sn)
        g.set("player.actor.world.pos", pos); g.set("player.actor.floorPoly", 0); g.set("player.actor.floorHeight", -32000.0)
        if void:
            g.set("player.stateFlags2", M.flag("PLAYER_STATE2_80000000"))
        g.frozen = frozen
        return hits_of(seq + run(g, [Pad()] * 30, sn, 4), "out_of_bounds")
    h = go((0.0, -600.0, 0.0))
    below = [x for x in h if "below every floor" in x.summary]
    assert len(below) == 1 and below[0].evidence["static_floor_heights_here"] and below[0].evidence["game_found_no_floor"]
    assert any("outside the scene's collision bounding box" in x.summary for x in h)   # y is under the box too
    assert go((0.0, -600.0, 0.0), void=True) == []
    h = go((5000.0, 0.0, 0.0), frozen=True)
    assert any("outside the scene's collision bounding box" in x.summary for x in h)
    assert any("over no floor at all" in x.summary for x in h)
    assert go((0.0, 30.0, 0.0)) == []        # in the air above the floor is fine


def test_oracle_stale_actor_pointer():
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.set("player.heldActor", g.enemy); g.set("player.stateFlags1", M.flag("PLAYER_STATE1_CARRYING_ACTOR"))
    seq = run(g, [Pad()] * 3, sn)
    assert hits_of(seq, "stale_actor_pointer") == []
    g.kill(g.enemy)                                     # freed, but the player still holds the pointer
    seq += run(g, [Pad()] * 8, sn, 4)
    h = hits_of(seq, "stale_actor_pointer")
    assert len(h) == 1 and "Player.heldActor points at freed heap memory" in h[0].summary
    again = g.spawn(M.enums["actor"]["ACTOR_EN_BOM"], 3, (1.0, 0.0, 1.0))
    assert again == g.enemy                             # first fit reuses the same block
    seq += run(g, [Pad()] * 3, sn, 13)
    h = hits_of(seq, "stale_actor_pointer")                         # then the freed block is reused by a bomb
    assert len(h) == 2 and "a different actor now lives there" in h[1].summary and "ACTOR_EN_BOM" in h[1].summary
    # freed and reused between two snapshots: caught by identity, not by the heap walk
    g2 = FakeGame(); sn2 = Snapshotter(g2.ram)
    g2.set("player.talkActor", g2.enemy)
    seq2 = run(g2, [Pad()] * 2, sn2)
    g2.kill(g2.enemy); g2.spawn(M.enums["actor"]["ACTOR_EN_BOM"], 3, (1.0, 0.0, 1.0))   # same frame: free + reuse
    seq2 += run(g2, [Pad()] * 2, sn2, 3)
    h2 = hits_of(seq2, "stale_actor_pointer")
    assert len(h2) == 1 and "a different actor now lives there" in h2[0].summary and "ACTOR_EN_BOM" in h2[0].summary
    g3 = FakeGame(); sn3 = Snapshotter(g3.ram)
    g3.set("player.focusActor", g3.enemy + 0x20)
    assert hits_of(run(g3, [Pad()] * 3, sn3), "stale_actor_pointer") == []      # below the persistence threshold
    h3 = hits_of(run(g3, [Pad()] * 8, sn3), "stale_actor_pointer")
    assert len(h3) == 1 and "middle of a heap block" in h3[0].summary


def test_oracle_arena_corruption():
    g = FakeGame(); sn = Snapshotter(g.ram)
    seq = run(g, [Pad()] * 2, sn)
    node = g.enemy - 0x10
    g.ram.write(node, b"\xDE\xAD")                      # smash the magic
    h = hits_of(seq + run(g, [Pad()] * 2, sn, 3), "arena_corruption")
    assert len(h) == 1 and "magic 0xdead" in h[0].summary and h[0].evidence["arena"] == "zelda_arena"
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.ram.write(g.enemy - 0x10 + 4, struct.pack(">I", 0x999))      # size no longer reaches the next node
    h = hits_of(run(g, [Pad()] * 2, sn), "arena_corruption")
    assert any("but next" in x.summary for x in h)
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.set("play.state.tha.head", 0x80700000)
    h = hits_of(run(g, [Pad()] * 2, sn), "arena_corruption")
    assert any("game-state arena pointers out of order" in x.summary for x in h)
    g = FakeGame(); sn = Snapshotter(g.ram)
    M.write(g.ram, "actor.next", 0x12345678, g.npc)
    h = hits_of(run(g, [Pad()] * 2, sn), "arena_corruption")
    assert any("actor list corrupt" in x.summary for x in h)


def test_oracle_crash():
    g = FakeGame(); sn = Snapshotter(g.ram)
    seq = run(g, [Pad()] * 2, sn); g.ram.crash_reason = "TLB miss at pc 0x00000000"
    h = hits_of(seq + run(g, [Pad()] * 2, sn, 3), "crash")
    assert len(h) == 1 and "TLB miss" in h[0].summary
    g = FakeGame(); sn = Snapshotter(g.ram)
    seq = run(g, [Pad()] * 2, sn); g.set("fault.msgId", 2); g.set("fault.faultedThread", 0x801F8608)
    h = hits_of(seq + run(g, [Pad()] * 2, sn, 3), "crash")
    assert len(h) == 1 and "fault handler" in h[0].summary
    g = FakeGame(); sn = Snapshotter(g.ram)
    seq = run(g, [Pad()] * 2, sn); g.frozen = True
    h = hits_of(seq + run(g, [Pad()] * 130, sn, 3), "crash")
    assert len(h) == 1 and "game loop frozen" in h[0].summary


def test_oracle_time_day():
    g = FakeGame(); sn = Snapshotter(g.ram)
    seq = run(g, [Pad()] * 2, sn); g.set("save.save.day", 4); g.set("save.save.timeSpeedOffset", 7)
    h = hits_of(seq + run(g, [Pad()] * 2, sn, 3), "time_day")
    text = " | ".join(x.summary for x in h)
    assert len(h) == 2 and "day counter is 4" in text and "time speed offset is 7" in text
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.frozen = True; g.set("save.save.time", 0xF000); g.set("save.save.isNight", 0)   # midnight-ish, flag says day
    h = hits_of(run(g, [Pad()] * 125, sn), "time_day")
    assert any("night flag" in x.summary for x in h)


def test_oracle_incompatible_states():
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.set("player.stateFlags1", M.flag("PLAYER_STATE1_800000") | M.flag("PLAYER_STATE1_8000000"))
    g.set("player.rideActor", g.npc)
    h = hits_of(run(g, [Pad()] * 70, sn), "incompatible_states")
    assert len(h) == 1 and "riding and swimming" in h[0].summary
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.set("player.stateFlags1", M.flag("PLAYER_STATE1_CARRYING_ACTOR"))
    h = hits_of(run(g, [Pad()] * 70, sn), "incompatible_states")
    assert len(h) == 1 and "no held actor" in h[0].summary
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.set("player.transformation", 2)
    h = hits_of(run(g, [Pad()] * 200, sn), "incompatible_states")
    assert len(h) == 1 and "form differs" in h[0].summary
    g = FakeGame(); sn = Snapshotter(g.ram)
    g.set("player.stateFlags1", M.flag("PLAYER_STATE1_CARRYING_ACTOR"))
    assert hits_of(run(g, [Pad()] * 20, sn), "incompatible_states") == []     # brief: below threshold


# ---------------------------------------------------------------- explorer

def test_generators_produce_inputs():
    import random
    g = FakeGame()
    snap = Snapshotter(g.ram).take(0)
    assert len(explore.GENERATORS) >= 7
    for name, gen in explore.GENERATORS.items():
        pads = gen(explore.GenContext(random.Random(1), snap, M, 90))
        assert 0 < len(pads) <= 90 and all(isinstance(p, Pad) for p in pads), name
        assert all(abs(p.stick_x) <= 80 and abs(p.stick_y) <= 80 for p in pads), name
    assert explore.unrle(explore.rle(pads)) == pads


def test_explorer_loop_finds_planted_glitch_and_replays():
    g = FakeGame()
    root = g.ram.save_state()
    ex = explore.Explorer(g.ram, seed=3, cell_check_every=10, arena_every=5)
    rep = ex.run(400, stop=lambda e: bool(e.findings))
    assert rep["cells"] > 10 and rep["frames_run"] > 0
    assert rep["findings"], "planted fake glitch not found within budget"
    f = ex.findings[0]
    assert f.hit.oracle == "unexplained_gain" and "ITEM_OCARINA_FAIRY" in f.hit.summary
    # the stored input script reproduces it from the root savestate
    g.ram.load_state(root)
    for p in explore.unrle(rep["findings"][0]["inputs_rle"]):
        g.ram.step(p)
    assert g.get("save.save.saveInfo.inventory.items")[5] == 0x05
    # pluggable generators
    explore.generator("stand_still")(lambda c: [Pad()] * 5)
    ex2 = explore.Explorer(g.ram, seed=0, generators={"stand_still": explore.GENERATORS.pop("stand_still")})
    assert ex2.run(3)["generators"]["stand_still"]["runs"] == 3


def test_lead_confirmation():
    lead = {"name": "fake corner item", "start_state": None,
            "inputs": [["", 80, -80, 60], ["B", 80, -80, 1], ["", 0, 0, 5]],
            "confirm": [{"field": "save.save.saveInfo.inventory.items", "index": 5, "op": "!=", "value": 255},
                        {"oracle": "unexplained_gain"}]}
    r = explore.confirm_lead(FakeGame().ram, lead)
    assert r["confirmed"] and r["frames"] == 66 and all(c["met"] for c in r["conditions"])
    wrong = dict(lead, inputs=[["", -80, 80, 60], ["B", -80, 80, 1]])
    r = explore.confirm_lead(FakeGame().ram, wrong)
    assert not r["confirmed"] and not any(c["met"] for c in r["conditions"])
    search = {"name": "fake corner item by search", "goal": {"budget": 400, "generators": ["random_walk", "frame_perfect"]},
              "confirm": [{"field": "save.save.saveInfo.inventory.items", "index": 5, "op": "changed"}]}
    r = explore.confirm_lead(FakeGame().ram, search, seed=5)
    assert r["confirmed"] and r["inputs_rle"]
    r = explore.confirm_lead(FakeGame().ram, dict(lead, start_state="x.state"))
    assert not r["confirmed"] and "state_loader" in r["error"]


# ---------------------------------------------------------------- selfcheck

def test_selfcheck_on_fake_ram_and_detects_a_wrong_table():
    import selfcheck
    g = FakeGame()
    rows = selfcheck.selfcheck(g.ram)
    assert len(rows) >= 14 and all(r["ok"] for r in rows), selfcheck.format_report(rows)
    assert g.ram.frame == 0                                   # the input probe restored the state
    from ramio import w32
    w32(g.ram, M.symbols["sSceneEntranceTable"] + 4, 0)       # break the first table pointer
    w32(g.ram, M.functions["Play_Main"], 0)
    bad = {r["check"]: r["ok"] for r in selfcheck.selfcheck(g.ram)}
    assert not bad["entrance table in RAM equals the one parsed from the decompilation"]
    assert not bad["code addresses (function prologues)"]


def test_snapshot_and_oracles_survive_garbage_ram():
    """Wild RAM (what a corrupted game looks like) must produce snapshots and hits, never exceptions."""
    import random
    rng = random.Random(7)
    for trial in range(6):
        g = FakeGame()
        sn = Snapshotter(g.ram)
        seq = run(g, [Pad()] * 2, sn)
        # trash a different structure each time, then everything at once
        targets = [(g.player, M.size("Player")), (g.play + 0x800, 0x2000), (g.play + 0x18000, 0x1258),
                   (0x80600000, 0x1200), (M.static_addr("save"), M.size("SaveContext")),
                   (g.play, M.size("PlayState"))]
        for addr, size in (targets[trial:trial + 1] if trial < 5 else targets):
            g.ram.write(addr, bytes(rng.randrange(256) for _ in range(size)))
        if trial == 5:
            g.set("play.state.main", M.functions["Play_Main"])     # keep it looking like Play so everything is parsed
        seq += run(g, [Pad()] * 3, sn, 3)
        hits = orc.run_all(seq)
        assert not [h for h in hits if "could not read this trajectory" in h.summary], [h.summary for h in hits][:5]
        diff.summarize(seq)
        explore.cell_key(seq[-1], M)


def test_snapshot_handles_pointer_at_end_of_ram():
    g = FakeGame()
    g.set("play.colCtx.colHeader", 0x807FFFF8)
    M.write(g.ram, "actor.next", 0x807FFFF0, g.npc)
    s = Snapshotter(g.ram).take(0)
    assert any("runs outside RAM" in n for n in s.notes)


def test_command_line_on_fake_ram(capsys):
    import hunt
    here = os.path.dirname(os.path.abspath(__file__))
    assert hunt.main(["--fake", "selfcheck"]) == 0
    assert hunt.main(["--fake", "lead", os.path.join(here, "example_lead.json")]) == 0
    assert hunt.main(["--fake", "explore", "--iterations", "5"]) == 0
    assert hunt.main(["--fake", "snapshot"]) == 0
    out = capsys.readouterr().out
    assert "17/17 checks passed" in out and '"confirmed": true' in out
