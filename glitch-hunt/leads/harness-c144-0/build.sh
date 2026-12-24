#!/bin/bash
# Builds the c144-0 harness around the real decomp source (read-only). Usage: ./build.sh [MM_DIR] [BUILD_DIR]
# Output: BUILD_DIR/c144 (default build/ next to this script, git-ignored). 2 cores, about 1 minute.
set -e
export MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
export B=${2:-$HERE/build}; mkdir -p $B/stubinc/text $B/stubinc/assets/text $B/obj
export CC="gcc -m32 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -std=gnu99 -g -O1 -w -fno-common -fno-pic -fno-pie -fno-omit-frame-pointer"
export SAN="-fsanitize=address -fsanitize-recover=address"
export DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
export INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
cd $MM   # so sanitizer reports print paths relative to the decomp root
# the real game files, compiled UNMODIFIED, whole files
REAL="src/overlays/actors/ovl_player_actor/z_player.c src/overlays/actors/ovl_En_Vm/z_en_vm.c
 src/overlays/actors/ovl_Arms_Hook/z_arms_hook.c src/overlays/actors/ovl_En_Bom/z_en_bom.c
 src/overlays/actors/ovl_En_Bom_Chu/z_en_bom_chu.c src/code/z_actor.c src/code/z_player_lib.c
 src/code/z_collision_check.c src/code/z_bgcheck.c src/code/z_bg_collect.c src/code/z_bg_item.c src/code/z_skelanime.c
 src/code/sys_matrix.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_math.c src/code/z_lib.c
 src/code/z_rcp.c src/code/z_common_data.c src/code/z_skin_matrix.c src/boot/libc64/qrand.c src/boot/libc64/math64.c
 src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
# 1. stand-ins for headers that only exist after ROM extraction
for h in text/message_data.h text/message_data_staff.h assets/text/message_data.h assets/text/message_data_staff.h; do
  echo '/* empty stand-in: message text needs the ROM */' > $B/stubinc/$h; done
H=$(grep -hoE '#include "assets/[^"]+"' $REAL include/*.h src/overlays/actors/*/z_*.h src/overlays/effects/*/*.h | sed -E 's/#include "(.*)"/\1/' | grep -v '^assets/text' | sort -u)
python3 $HERE/tools/gen_assets.py $MM $B/stubinc $H
# 2. compile
comp() { o=$B/obj/$(basename $1 .c).o
  $CC $2 $DEF $INC -c $1 -o $o 2> $o.log || { echo "FAILED $1"; grep -E "error" $o.log | head; return 1; }; }
export -f comp
printf '%s\n' $REAL | xargs -P2 -I{} bash -c 'comp {} "$SAN"'
comp $B/stubinc/player_anims.c ""
# z_inventory.c needs icon textures; only its lookup tables matter here, so take those lines as they are
{ echo '#include "global.h"'; awk '/^(const )?(u32|u16|u8) (gBitFlags|gEquipMasks|gEquipShifts|gItemSlots|gPlayerFormItemRestrictions)\[/{f=1} f{print} /^};/{f=0}' src/code/z_inventory.c; } > $B/inventory_tables.c
comp $B/inventory_tables.c ""
# same for the one function of z_parameter.c that takes hearts away
{ echo '#include "global.h"'; awk '/^s32 Health_ChangeBy\(/{f=1} f{print} /^}/{f=0}' src/code/z_parameter.c; } > $B/health.c
comp $B/health.c ""
[ "$3" = real-only ] && exit 0
$CC $SAN $DEF $INC -c $HERE/harness.c -o $B/obj/harness.o
gcc -m32 -g -O1 -fno-pic -fno-pie -c $HERE/host.c -o $B/obj/host.o
# 3. stand-ins for every other game symbol the real files name; each function stand-in counts its calls
python3 $HERE/tools/gen_stubs.py $MM $B/stubs.c $B/obj/*.o
gcc -m32 -w -fno-pic -fno-pie -c $B/stubs.c -o $B/stubs.o
gcc -m32 -no-pie $SAN $B/obj/*.o $B/stubs.o -lm -o $B/c144
echo "built $B/c144"
