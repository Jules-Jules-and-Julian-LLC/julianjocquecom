#!/usr/bin/env python3
"""Replay a controller movie from power-on and write down where the game is, so that it can be compared with the
published video of the same movie.

    python3 replay.py --rom ROM --movie MOVIE.m64|MOVIE.bk2 [--every 600] [--log FILE] [--cpu 2] [--shift N]
                      [--keep FRAME=FILE] [--max-frames N]

One line every 600 frames (10 seconds at 60 per second) and one more, marked "->", whenever the scene or the
entrance changes: time, scene, entrance, player position, health, form. Read through ../search/snapshot.py.
How to judge: open the video at the same times. As long as scene and entrance changes come at the same moments and
Link stands where the log says, the movie is in sync; the first line that differs is where it was lost.

--shift N     start the movie N samples later (or earlier, if negative), to try out how it was aligned
--keep F=FILE write a savestate at frame F (a multiple of --every) to start hunts from. It contains game memory:
              keep it outside the repository.

NOT YET RUN ON THE GAME. What to expect when it is: this emulator does not take the same time over loading and
drawing as the one a movie was made on, and the game seeds its random numbers from the console's clock at every
scene load (Play_Init calls Rand_Seed(osGetTime()), z_play.c). So a published movie will probably drift after some
scene load. That is a limit of the replay, not proof of a fault in the movie. Movies made here with this emulator
do replay exactly.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SEARCH = os.path.join(os.path.dirname(HERE), "search")
sys.path.insert(0, HERE)
if SEARCH not in sys.path:
    sys.path.insert(1, SEARCH)
import emu as E                                # noqa: E402
import movies as M                             # noqa: E402
import rom_id                                  # noqa: E402
from emu_adapter import MupenAdapter           # noqa: E402
from snapshot import Snapshotter               # noqa: E402


def clock(frames):
    s = frames / 60.0
    return "%d:%05.2f" % (s // 60, s % 60)


class Log:
    """Collects the lines. rows holds the same as dictionaries, for tests and tools."""

    def __init__(self, emu, out=print, every=600):
        self.ram, self.out, self.every = MupenAdapter(emu), out, every
        self.sn = Snapshotter(self.ram)
        self.rows, self.last = [], None

    def look(self, emu, done, final=False):
        s = self.sn.take(done)
        if s.in_play:
            row = {"frame": done, "scene": s.play["sceneId"], "entrance": s.save["entrance"], "pos": s.pos(),
                   "health": s.save["health"], "max": s.save["healthCapacity"], "form": s.save["playerForm"]}
            what = "%-28s entrance 0x%04X  pos %s  health %d/%d  form %d" % (
                self.sn.m.name("scene", row["scene"]), row["entrance"],
                "(%8.1f %8.1f %8.1f)" % row["pos"] if row["pos"] else "(no player yet)            ",
                row["health"], row["max"], row["form"])
        else:
            kind = str(s.game_state["kind"])
            row = {"frame": done, "scene": None, "entrance": None, "state": kind}
            what = "not in the game world: %s" % kind.replace("GAMESTATE_", "").lower().replace("_", " ")
        place = (row["scene"], row["entrance"], row.get("state"))
        moved = self.last is not None and place != self.last
        self.last = place
        crash = self.ram.crashed()
        if crash:
            what += "  CRASHED: " + crash
        if done % self.every == 0 or moved or final or crash:
            row.update(change=moved, crash=crash)
            self.rows.append(row)
            self.out("%s frame %7d  %8s  %s" % ("->" if moved else "  ", done, clock(done), what))
        return crash


def replay_log(emu, movie, out=print, every=600, glance=60, max_frames=None, first_sample=0, keep=None):
    """Feed the movie to a prepared emulator and log. Returns (rows, frames). keep: {frame: file}."""
    log = Log(emu, out, every)

    class Crashed(Exception):
        pass

    def on_chunk(e, done):
        if keep and done in keep:
            e.save_state_file(keep[done])
            out("   frame %7d  savestate written to %s" % (done, keep[done]))
        if log.look(e, done):
            raise Crashed
    try:
        frames = M.replay(emu, movie, max_frames=max_frames, chunk=glance, on_chunk=on_chunk, first_sample=first_sample)
    except Crashed:
        return log.rows, log.rows[-1]["frame"]
    if not log.rows or log.rows[-1]["frame"] != frames:
        log.look(emu, frames, final=True)
    return log.rows, frames


def check_movie(movie, emu, out=print):
    """Say in plain words if this movie cannot or may not fit; returns False if it cannot be replayed from power-on."""
    why = movie.why_not_from_power_on
    if why:
        out("This movie cannot be replayed from power-on: %s." % why)
        return False
    crc, name = movie.meta.get("rom_crc32"), (movie.meta.get("rom_name") or "").strip()
    if crc and crc not in (emu.rom_crc[0], int.from_bytes(emu.rom_crc[0].to_bytes(4, "big"), "little")):
        out("WARNING: the movie was made for a ROM with checksum %08X (%r); this one has %08X (%r). It will not stay in sync."
            % (crc, name, emu.rom_crc[0], emu.rom_name))
    sha = str(movie.meta.get("sha1") or "").lower().replace("sha1:", "")
    if len(sha) == 40 and sha != emu.rom_sha1:
        out("NOTE: the movie names a ROM file with SHA-1 %s; yours has %s (a different file, or the same in another byte order)."
            % (sha, emu.rom_sha1))
    return True


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", required=True)
    ap.add_argument("--movie", required=True)
    ap.add_argument("--every", type=int, default=600)
    ap.add_argument("--log")
    ap.add_argument("--cpu", type=int, default=E.CPU_DYNAREC)
    ap.add_argument("--shift", type=int, default=0)
    ap.add_argument("--keep", action="append", default=[], metavar="FRAME=FILE")
    ap.add_argument("--max-frames", type=int)
    a = ap.parse_args(argv)
    lines = open(a.log, "w") if a.log else None

    def out(line):
        print(line, flush=True)
        if lines:
            lines.write(line + "\n")

    who = rom_id.identify(a.rom)
    if not os.path.isfile(a.rom):
        print(rom_id.refusal(who))
        return 3
    if not who["ok"]:
        out("NOTE: this is not the US Majora's Mask (%s) The place, position and health columns mean nothing here." % who["why"])
    try:
        movie = M.read_movie(a.movie)
    except (M.MovieError, OSError) as ex:
        print("I cannot read this movie: %s" % ex)
        return 3
    keep = {int(k.split("=", 1)[0]): k.split("=", 1)[1] for k in a.keep}
    glance = 60 if a.every % 60 == 0 else a.every
    if any(f % glance for f in keep):
        sys.exit("--keep: the frame must be a multiple of %d" % glance)
    with E.Emu(a.rom, cpu=a.cpu, controllers=M.ports(movie)) as emu:
        if not check_movie(movie, emu, out):
            return 3
        # BizHawk counts the frames before the first vertical interrupt, this emulator is parked at it
        first = 0 if movie.per_poll else emu.frame
        out("movie %s: %s, %d samples, controllers %s, resets %d" % (
            os.path.basename(a.movie), "one sample per controller read" if movie.per_poll else "one sample per frame",
            len(movie), M.ports(movie), len(movie.events)))
        rows, frames = replay_log(emu, movie, out, a.every, glance, a.max_frames, max(0, first + a.shift), keep)
        used = movie.meta.get("samples_consumed", 0)
        out("end: %d frames (%s) at %.0f frames per second, %d of %d movie samples used%s" % (
            frames, clock(frames), emu.total_frames / max(emu.total_seconds, 1e-9), used, len(movie),
            "" if used >= len(movie) else " - the game stopped reading the controller or the frame limit was reached"))
        out("RAM SHA-256 at the end: %s" % emu.ram_hash())
    if lines:
        lines.close()
    return 1 if rows and rows[-1].get("crash") else 0


if __name__ == "__main__":
    sys.exit(main())
