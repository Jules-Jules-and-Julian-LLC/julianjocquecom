#!/bin/bash
# Second harness: the REAL whole z_player.c + z_en_trt.c + z_en_fsn.c, to test the "NPC empties the held button" gap.
# Pipeline and tools copied from ../../harness-c144-0 (another agent's harness). Usage: ./build.sh ; ./build/window
set -e
export MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
export B=$HERE/build; mkdir -p $B/stubinc/text $B/stubinc/assets/text $B/obj
export CC="gcc -m32 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -std=gnu99 -g -O1 -w -fno-common -fno-pic -fno-pie -fno-omit-frame-pointer"
export DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
export INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
cd $MM
REAL="src/overlays/actors/ovl_player_actor/z_player.c src/overlays/actors/ovl_En_Trt/z_en_trt.c src/overlays/actors/ovl_En_Fsn/z_en_fsn.c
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
{ echo '#include "global.h"'; awk '/^(const )?(u32|u16|u8) (gBitFlags|gEquipMasks|gEquipShifts|gItemSlots)\[/{f=1} f{print} /^};/{f=0}' src/code/z_inventory.c; } > $B/inventory_tables.c
comp $B/inventory_tables.c
# the two inventory functions under test, copied verbatim (z_parameter.c as a whole needs icon textures)
{ echo '#include "global.h"'; awk '/^void Inventory_UpdateBottleItem\(/{f=1; printf "#line %d \"src/code/z_parameter.c\"\n", NR} f{print} /^}/{f=0}' src/code/z_parameter.c
  awk '/^(s32|bool) Play_InCsMode\(/{f=1; printf "#line %d \"src/code/z_play.c\"\n", NR} f{print} /^}/{f=0}' src/code/z_play.c; } > $B/bottle_item.c
rm -f $B/obj/bottle_item.o; comp $B/bottle_item.c
$CC $DEF $INC -c $HERE/window.c -o $B/obj/window.o
gcc -m32 -g -O1 -fno-pic -fno-pie -c $HERE/host.c -o $B/obj/host.o
rm -f $B/stubs.o; python3 $HERE/tools/gen_stubs.py $MM $B/stubs.c $B/obj/*.o
gcc -m32 -w -fno-pic -fno-pie -c $B/stubs.c -o $B/stubs.o
gcc -m32 -no-pie $B/obj/*.o $B/stubs.o -lm -o $B/window
echo "built $B/window"

# third program: the real Postman and Madame Aroma scripts
mkdir -p $B/obj2; comp2() { $CC $DEF $INC -c $1 -o $B/obj2/$(basename $1 .c).o; }
{ echo '#include "global.h"'; echo '#include "z64msgevent.h"'
  awk '/MsgScript D_80AFB658\[\]/{f=1; sub(/^static /,""); printf "#line %d \"z_en_pm.c\"\n", NR} f{print} /^};/{f=0}' src/overlays/actors/ovl_En_Pm/z_en_pm.c
  awk '/MsgScript D_80BDFDF8\[\]/{f=1; printf "#line %d \"z_en_al.c\"\n", NR} f{print} /^};/{f=0}' src/overlays/actors/ovl_En_Al/z_en_al.c; } > $B/letter_scripts.c
{ echo '#include "global.h"'; awk '/^s32 Inventory_DeleteItem\(|^void Inventory_DeleteItem\(/{f=1; printf "#line %d \"src/code/z_parameter.c\"\n", NR} f{print} /^}/{f=0}' src/code/z_parameter.c; } > $B/delete_item.c
comp2 $B/letter_scripts.c; comp2 $B/delete_item.c; comp2 src/code/z_msgevent.c; $CC $DEF $INC -I$HERE -c $HERE/letter.c -o $B/obj2/letter.o
OBJS="$(ls $B/obj/*.o | grep -v '/window.o') $B/obj2/*.o"
python3 $HERE/tools/gen_stubs.py $MM $B/stubs2.c $OBJS
gcc -m32 -w -fno-pic -fno-pie -c $B/stubs2.c -o $B/stubs2.o
gcc -m32 -no-pie $OBJS $B/stubs2.o -lm -o $B/letter
echo "built $B/letter"
