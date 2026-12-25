#!/bin/bash
# Build the native sandbox. Usage: ./build.sh [MM_DIR]     (needs gcc-multilib, python3; about 1 minute, 2 jobs)
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build; mkdir -p $B/stubinc $B/o
OPT=${OPT:--O2}
# Float model: SSE scalar single precision, no fused multiply-add, no x87 extended precision, no fast-math.
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fno-common -fcommon -fno-stack-protector -g $OPT -w"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -Dmalloc=game_malloc -Dfree=game_free -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE/harness -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
REAL="src/code/z_bgcheck.c src/code/z_actor.c src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c
 src/code/sys_matrix.c src/code/z_player_lib.c src/code/z_collision_check.c src/code/z_collision_btltbls.c src/code/z_skelanime.c
 src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c src/code/listalloc.c
 src/code/z_inventory.c src/code/z_player_call.c src/code/z_skin_matrix.c src/code/object_table.c src/boot/libc64/math64.c
 src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c
 src/overlays/actors/ovl_player_actor/z_player.c"
[ -f $B/assets.c ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
cd $MM
for f in $REAL; do
  o=$B/o/$(basename $f .c).o
  [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && continue
  for i in $(seq 1 30); do   # empty stand-ins for any other header that only exists after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  $CC $DEF $INC -c $f -o $o &
  while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
done; wait
$CC $DEF $INC -c $B/assets.c -o $B/o/assets.o
# harness and generated stand-ins, then link
for f in glue sim; do $CC $DEF $INC -c $HERE/harness/$f.c -o $B/o/$f.o; done
OBJS=$(for f in $REAL; do echo $B/o/$(basename $f .c).o; done)
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $B/o/assets.o $B/o/glue.o $B/o/sim.o
gcc -m32 -w -O1 -fno-pic -fno-pie -c $B/stubs.c -o $B/o/stubs.o
for t in $HERE/harness/{validate,lead,thinwall,search}.c; do [ -f $t ] || continue
  n=$(basename $t .c); $CC $DEF $INC -c $t -o $B/o/$n.o
  W=; case $n in lead|search) W="-Wl,--wrap=Actor_UpdateBgCheckInfo";; esac   # observe the collision step from outside
  gcc -m32 -no-pie -rdynamic $W -o $B/$n $B/o/$n.o $OBJS $B/o/assets.o $B/o/glue.o $B/o/sim.o $B/o/stubs.o $B/stubinc/assets.ld -lm -ldl
  echo "built build/$n"
done
