#!/usr/bin/env python3
"""Command line entry point.

    python3 hunt.py --fake selfcheck                      # plumbing demo on the made-up RAM image
    python3 hunt.py --fake explore --iterations 200
    python3 hunt.py --fake lead tests/example_lead.json

    python3 hunt.py --rom mm_us.z64 --state in_game.state selfcheck
    python3 hunt.py --rom mm_us.z64 --state in_game.state explore --iterations 500 --out findings.json
    python3 hunt.py --rom mm_us.z64 lead my_lead.json     # the lead names its own start_state

--state is a savestate file made by ../emu (Emu.save_state_file) with the game in normal
gameplay; without it the emulator starts at power-on, where there is nothing to explore.
The --rom paths have NOT been exercised with Majora's Mask yet (no ROM was available).
"""
from __future__ import annotations

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def open_ram(args):
    if args.fake:
        from fakegame import FakeGame
        print("NOTE: --fake uses a made-up RAM image. Results are plumbing checks, not findings about the game.",
              file=sys.stderr)
        return FakeGame().ram, None, None
    if not args.rom:
        sys.exit("give --rom PATH (your own US Majora's Mask image) or --fake")
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), "emu"))
    import emu
    from emu_adapter import MupenAdapter
    e = emu.Emu(args.rom)
    ad = MupenAdapter(e)
    if args.state:
        ad.load_state_file(args.state)
    return ad, e, emu.read_state_file


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom")
    ap.add_argument("--state")
    ap.add_argument("--fake", action="store_true")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("selfcheck")
    sub.add_parser("snapshot")
    ex = sub.add_parser("explore")
    ex.add_argument("--iterations", type=int, default=100)
    ex.add_argument("--seed", type=int, default=0)
    ex.add_argument("--seq-len", type=int, default=120)
    ex.add_argument("--out")
    ld = sub.add_parser("lead")
    ld.add_argument("file")
    ld.add_argument("--seed", type=int, default=0)
    args = ap.parse_args(argv)

    ram, emu_obj, state_loader = open_ram(args)
    try:
        if args.cmd == "selfcheck":
            import selfcheck
            rows = selfcheck.selfcheck(ram)
            print(selfcheck.format_report(rows))
            return 0 if all(r["ok"] for r in rows) else 1
        if args.cmd == "snapshot":
            from snapshot import Snapshotter
            print(json.dumps(Snapshotter(ram).take(0).to_jsonable(), indent=1))
            return 0
        if args.cmd == "explore":
            import explore
            rep = explore.Explorer(ram, seed=args.seed, seq_len=args.seq_len).run(args.iterations)
            if args.out:
                with open(args.out, "w") as fh:
                    json.dump(rep, fh, indent=1)
            print(json.dumps({k: rep[k] for k in ("iterations", "frames_run", "cells", "generators")}, indent=1))
            for f in rep["findings"]:
                print(f"[{f['hit']['severity']}] frame {f['hit']['frame']} {f['hit']['oracle']}: {f['hit']['summary']}")
            return 0
        if args.cmd == "lead":
            import explore
            lead = json.load(open(args.file))
            res = explore.confirm_lead(ram, lead, state_loader=state_loader, seed=args.seed)
            print(json.dumps(res, indent=1, default=str))
            return 0 if res.get("confirmed") else 2
    finally:
        if emu_obj is not None:
            emu_obj.close()


if __name__ == "__main__":
    sys.exit(main())
