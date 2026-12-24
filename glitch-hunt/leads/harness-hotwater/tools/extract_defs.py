#!/usr/bin/env python3
"""Mechanically copy named top-level definitions out of decomp files we cannot compile whole
(they need object assets that only exist after ROM extraction). Lines are copied verbatim and
prefixed with #line so sanitizer reports keep the ORIGINAL file:line."""
import sys, re
MM, out = sys.argv[1], sys.argv[2]
ACTOR_ONLY = len(sys.argv) > 3 and sys.argv[3] == "actor"  # small helpers for melt.c
WANT = [("src/code/z_actor.c", [r"^f32 sActorMovementScale", r"^void Actor_SetMovementScale\(", r"^void Actor_Kill\(", r"^void Actor_SetFocus\(",
          r"^void Actor_SetScale\(", r"^void Actor_UpdatePos\(", r"^void Actor_UpdateVelocityWithGravity\(",
          r"^void Actor_MoveWithGravity\("])] if ACTOR_ONLY else [
    ("src/code/z_message.c", [r"^u8 gPageSwitchNextButtonStatus\[", r"^s16 gOcarinaSongItemMap\["]),
    ("src/code/z_player_lib.c", [r"^u8 sMaskItemIds\[", r"^u8 Player_MaskIdToItemId\(", r"^s32 Player_GetCurMaskItemId\(",
                                 r"^bool func_801234D4\(", r"^ItemId Player_GetItemOnButton\(",
                                 r"^void Player_UpdateBottleHeld\("]),
]
o = ['#include "global.h"', '#include "z64horse.h"', '#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"']
for rel, pats in WANT:
    lines = open(MM + "/" + rel).read().split("\n")
    for p in pats:
        for i, l in enumerate(lines):
            if re.search(p, l):
                j = i
                while not lines[j].startswith("}") and not (l.endswith(";") and j == i):
                    j += 1
                o.append('#line %d "%s/%s"' % (i + 1, MM, rel))
                o += lines[i:j + 1]
                break
        else:
            sys.exit("not found: " + p)
if ACTOR_ONLY:
    open(out, "w").write("\n".join(o) + "\n")
    print("extracted", len(WANT[0][1]), "actor helpers")
    sys.exit(0)
# GetItem table item ids (the items the player actor passes to Item_Give) and bottle catch contents
src = open(MM + "/src/overlays/actors/ovl_player_actor/z_player.c").read()
gi = re.findall(r"GET_ITEM\((ITEM_\w+)", src)
m = re.search(r"struct_8085D798 D_8085D798\[\] = \{(.*?)\n\};", src, re.S)
catch = re.findall(r"ITEM_\w+", m.group(1))
o.append("#line 1 \"generated\"")
o.append("const unsigned char gHarnessGiItems[] = { %s };" % ", ".join(gi))
o.append("const int gHarnessGiCount = %d;" % len(gi))
o.append("const unsigned char gHarnessCatchItems[] = { %s };" % ", ".join(catch))
o.append("const int gHarnessCatchCount = %d;" % len(catch))
open(out, "w").write("\n".join(o) + "\n")
print("extracted; GetItem entries:", len(gi), "catch entries:", len(catch))
