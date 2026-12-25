#!/bin/bash
# Builds the epona-tricks harness: the frame loop, Epona, Link, C buttons, cutscene manager, horse spawning and collision code, compiled
# natively from the read-only decomp, plus a synthetic room and a synthetic horse skeleton.
# Usage: ./build.sh [MM_DIR]     (needs gcc-multilib, python3; about 1 minute, one job).  SAN=1 adds AddressSanitizer.
# tools/ and harness/{glue,sim}.{c,h} started as a snapshot of ../../machine/sandbox (2026-12-24).
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build${SAN:+-san}; mkdir -p $B/stubinc $B/o
# Float model: SSE scalar single precision, no fused multiply-add, no x87 extended precision, no fast-math.
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w"
[ -n "$SAN" ] && CC="$CC -fsanitize=address -fsanitize-recover=address"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE/harness -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
# the code under test, unmodified
REAL="src/code/z_play.c src/code/z_kaleido_setup.c src/code/z_kaleido_scope_call.c src/code/z_shrink_window.c src/code/z_pause.c src/code/z_horse.c src/code/z_parameter.c src/code/z_eventmgr.c
 src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c src/overlays/actors/ovl_En_Horse/z_en_horse.c
 src/code/z_skin.c src/code/z_skin_awb.c
 src/overlays/actors/ovl_player_actor/z_player.c src/code/z_collision_check.c src/code/z_actor.c src/code/z_bgcheck.c"
# the library code it calls, unmodified
REAL="$REAL src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_matrix.c src/code/z_player_lib.c
 src/code/z_collision_btltbls.c src/code/z_skelanime.c src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c
 src/code/listalloc.c src/code/z_inventory.c src/code/z_player_call.c src/code/z_skin_matrix.c src/code/object_table.c src/code/gfxalloc.c
 src/boot/libc64/math64.c src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
[ -f $B/assets.c ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
cd $MM
for f in $REAL; do
  o=$B/o/$(basename $f .c).o
  [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && continue
  for i in $(seq 1 60); do   # empty stand-ins for any other header that only exists after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  d=$B/decl_$(basename $f .c).h; : > $d
  for i in 1 2 3 4; do       # picture and model names those headers would have declared
    $CC $DEF $INC -include $d -fsyntax-only -fmax-errors=0 $f 2>&1 | grep -oE "error: '[A-Za-z0-9_]+' undeclared" | sed -E "s/error: '(.*)' undeclared/\1/" | sort -u > $d.und || true
    [ -s $d.und ] || break; sed -E 's/(.*)/extern unsigned char \1[];/' $d.und >> $d
  done
  $CC $DEF $INC -include $d -c $f -o $o || echo "FAILED $f" &
  while [ $(jobs -r | wc -l) -ge 1 ]; do wait -n; done
done; wait
objcopy --weaken-symbol=Interface_Draw --weaken-symbol=Interface_LoadItemIconImpl $B/o/z_parameter.o   # pictures only; harness/tricks.c has empty ones
$CC $DEF $INC -c $B/assets.c -o $B/o/assets.o
for f in glue sim tricks; do $CC $DEF $INC -c $HERE/harness/$f.c -o $B/o/$f.o; done
OBJS=$(for f in $REAL; do echo $B/o/$(basename $f .c).o; done)
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $B/o/assets.o $B/o/glue.o $B/o/sim.o $B/o/tricks.o
gcc -m32 -w -O1 -fno-pic -fno-pie -c $B/stubs.c -o $B/o/stubs.o
# linked at 0x0C000000 so native pointers never sit in a memory segment the menu code re-points (0x02-0x0A)
gcc -m32 -no-pie ${SAN:+-fsanitize=address} -Wl,-Ttext-segment=0x0C000000 -o $B/tricks $OBJS $B/o/tricks.o $B/o/assets.o $B/o/glue.o $B/o/sim.o $B/o/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/tricks"
