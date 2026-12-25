#!/bin/bash
# Shop gap with a live fish or bugs. REAL whole files: z_player.c, z_en_trt.c, z_en_fsn.c, z_en_fish.c, z_en_mushi2.c, z_kaleido_item.c ...
# Pipeline and tools copied from ../harness-stale-cursor/window. Usage: ./build.sh ; ./build/shopgap
set -e
export MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
export B=$HERE/build; mkdir -p $B/stubinc/text $B/stubinc/assets/text $B/obj
export CC="gcc -m32 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -std=gnu99 -g -O1 -w -fno-common -fno-pic -fno-pie -fno-omit-frame-pointer"
export DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
export INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
cd $MM
REAL="src/overlays/actors/ovl_player_actor/z_player.c src/overlays/actors/ovl_En_Trt/z_en_trt.c src/overlays/actors/ovl_En_Fsn/z_en_fsn.c src/overlays/actors/ovl_En_Fish/z_en_fish.c src/overlays/actors/ovl_En_Mushi2/z_en_mushi2.c src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_item.c
 src/code/z_kaleido_setup.c src/code/z_eventmgr.c src/code/z_actor.c src/code/z_player_lib.c src/code/z_collision_check.c src/code/z_bgcheck.c src/code/z_bg_collect.c src/code/z_bg_item.c
 src/code/z_skelanime.c src/code/sys_matrix.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_math.c src/code/z_lib.c
 src/code/z_rcp.c src/code/z_common_data.c src/code/z_skin_matrix.c src/boot/libc64/qrand.c src/boot/libc64/math64.c
 src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
for h in text/message_data.h text/message_data_staff.h assets/text/message_data.h assets/text/message_data_staff.h; do
  echo '/* empty stand-in: message text needs the ROM */' > $B/stubinc/$h; done
H=$(grep -hoE '#include "assets/[^"]+"' $REAL include/*.h src/overlays/actors/*/z_*.h src/overlays/effects/*/*.h | sed -E 's/#include "(.*)"/\1/' | grep -v '^assets/text' | sort -u)
python3 $HERE/tools/gen_assets.py $MM $B/stubinc $H
comp() { o=$B/obj/$(basename $1 .c).o; [ $o -nt $1 ] && return 0
  $CC $DEF $INC -c $1 -o $o 2> $o.log || { echo "FAILED $1"; grep -E "error" $o.log | head; return 1; }; }
export -f comp
printf '%s\n' $REAL | xargs -P2 -I{} bash -c 'comp {}'
comp $B/stubinc/player_anims.c
{ echo '#include "global.h"'; awk '/^(const )?(u32|u16|u8|s16) (gItemPrices|gBitFlags|gEquipMasks|gEquipShifts|gItemSlots|gPlayerFormSlotRestrictions)\[/{f=1} f{print} /^};/{f=0}' src/code/z_inventory.c; awk '/^s32 Inventory_GetBtnBItem\(/{f=1} f{print} /^}/{f=0}' src/code/z_inventory.c; } > $B/inventory_tables.c
comp $B/inventory_tables.c
# the two inventory functions under test, copied verbatim (z_parameter.c as a whole needs icon textures)
{ echo '#include "global.h"'; awk '/^void Inventory_UpdateBottleItem\(/{f=1; printf "#line %d \"src/code/z_parameter.c\"\n", NR} f{print} /^}/{f=0}' src/code/z_parameter.c
  awk '/^(s32|bool) Play_InCsMode\(/{f=1; printf "#line %d \"src/code/z_play.c\"\n", NR} f{print} /^}/{f=0}' src/code/z_play.c; } > $B/bottle_item.c
{ echo '#include "global.h"'; echo 'static s32 sPad;'
  awk '/^bool Message_ShouldAdvance\(|^void Message_CloseTextbox\(|^u8 Message_GetState\(/{f=1; printf "#line %d \"src/code/z_message.c\"\n", NR} f{print} /^}/{f=0}' src/code/z_message.c; } > $B/message_bits.c
rm -f $B/obj/message_bits.o; comp $B/message_bits.c
rm -f $B/obj/bottle_item.o; comp $B/bottle_item.c
$CC $DEF $INC -c $HERE/shopgap.c -o $B/obj/shopgap.o
gcc -m32 -g -O1 -fno-pic -fno-pie -c $HERE/host.c -o $B/obj/host.o
rm -f $B/stubs.o; python3 $HERE/tools/gen_stubs.py $MM $B/stubs.c $B/obj/*.o
gcc -m32 -w -fno-pic -fno-pie -c $B/stubs.c -o $B/stubs.o
gcc -m32 -no-pie $B/obj/*.o $B/stubs.o -lm -o $B/shopgap
echo "built $B/shopgap"
