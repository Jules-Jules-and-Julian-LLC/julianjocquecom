#!/bin/bash
# Builds the c148-1 harness: the game's real Mikau, player, actor, collision and cutscene-manager code on a synthetic beach.
# usage: ./build.sh [MM_DIR]   (needs gcc -m32 and python3; about a minute, 2 jobs). SAN=1 adds AddressSanitizer to Mikau's file.
# The tools/ scripts, glue.c and sim.c started as copies of glitch-hunt/machine/sandbox (24 Dec 2026) and were cut down / extended here.
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build${SAN:+-asan}; mkdir -p $B/stubinc $B/o
# floats: SSE single precision, no fused multiply-add, so every operation rounds to 32 bits as on the console
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -Dmalloc=game_malloc -Dfree=game_free -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
REAL="src/overlays/actors/ovl_En_Zog/z_en_zog.c src/overlays/actors/ovl_player_actor/z_player.c src/code/z_eventmgr.c
 src/code/z_bgcheck.c src/code/z_actor.c src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c
 src/code/sys_matrix.c src/code/z_player_lib.c src/code/z_collision_check.c src/code/z_collision_btltbls.c src/code/z_skelanime.c
 src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c src/code/listalloc.c
 src/code/z_inventory.c src/code/z_player_call.c src/code/z_skin_matrix.c src/code/object_table.c src/boot/libc64/math64.c
 src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
[ -f $B/assets.c ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
cd $MM
for f in $REAL; do
  o=$B/o/$(basename $f .c).o
  [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && continue
  for i in $(seq 1 30); do   # empty stand-ins for headers that only exist after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  X=""; [ -n "$SAN" ] && [ $(basename $f) = z_en_zog.c ] && X="-fsanitize=address -fsanitize-recover=address"
  $CC $X $DEF $INC -c $f -o $o &
  while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
done; wait
$CC $DEF $INC -c $B/assets.c -o $B/o/assets.o
for f in glue sim zog; do $CC ${SAN:+-fsanitize=address -fsanitize-recover=address} $DEF $INC -c $HERE/$f.c -o $B/o/$f.o; done
OBJS=$(for f in $REAL; do echo $B/o/$(basename $f .c).o; done)
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $B/o/assets.o $B/o/glue.o $B/o/sim.o $B/o/zog.o
gcc -m32 -w -O1 -fno-pic -fno-pie -c $B/stubs.c -o $B/o/stubs.o
gcc -m32 -no-pie ${SAN:+-fsanitize=address} -o $B/zog $OBJS $B/o/assets.o $B/o/glue.o $B/o/sim.o $B/o/zog.o $B/o/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/zog"
