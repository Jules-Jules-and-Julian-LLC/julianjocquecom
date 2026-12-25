#!/usr/bin/env python3
"""Made-up text boxes, because the real text needs the ROM. Usage: gen_text.py OUT_DIR
Every box says "Hi". Only the way each box ENDS matters here, and that is chosen as follows:
  item boxes (below 0x100)  : plain end, A closes them, as the game does for every item text
  0xFF                      : the "show an item with C" prompt
  yes/no questions          : two choices
  song boxes 0x1B59-0x1BFF  : plain end (0x1B8A = Song of Time question, two choices)
  all NPC lines             : "event" end, so the NPC's own script reads the A press"""
import os, sys
out = sys.argv[1]
ids = [0x05, 0x0C, 0x6F, 0x91, 0xC5, 0xC6, 0xC7, 0xFB, 0xFE, 0xFF, 0x08E3] + list(range(0x440, 0x480)) + list(range(0x850, 0x8A0)) + list(range(0x1B59, 0x1BA0)) + list(range(0x2A90, 0x2AF0)) + list(range(0x2B10, 0x2B40))
two = {0x85C, 0x86C, 0x873, 0x1B8A}
os.makedirs(out + "/assets/text", exist_ok=True); os.makedirs(out + "/text", exist_ok=True)
rows, blob = [], []
for i in ids:
    typ = 0x3 if 0x1B59 <= i <= 0x1B5B else 0x0
    end = [0xBF] if (i < 0x100 or 0x1B59 <= i < 0x1BA0) else [0x19]
    body = [ord("H"), ord("i")]
    if i in two: body += [0x11, 0xC2, ord("Y"), 0x11, ord("N")]; end = [0xBF]
    if i == 0xFF: end = [0xD2, 0xBF]
    b = [((2 if i in two else 0) << 4) | typ, 0x00, 0xFE, 0xFF, 0xFF, 0, 0, 0, 0, 0xFF, 0xFF] + body + end
    blob.append(b + [0] * (32 - len(b)))
    rows.append("DEFINE_MESSAGE(0x%04X, 0, 0, \"\")" % i)
open(out + "/assets/text/message_data.h", "w").write("\n".join(rows) + "\n")
open(out + "/assets/text/message_data_staff.h", "w").write("/* none */\n")
for n in ("message_data.h", "message_data_staff.h"): open(out + "/text/" + n, "w").write("/* none */\n")
with open(out + "/messages.S", "w") as f:
    f.write(".data\n.globl _message_data_staticSegmentRomStart\n_message_data_staticSegmentRomStart:\n")
    for i, b in zip(ids, blob):
        f.write(".globl _message_0x%04X\n_message_0x%04X: .byte %s\n" % (i, i, ",".join(map(str, b))))
    f.write(".section .note.GNU-stack,\"\",@progbits\n")
