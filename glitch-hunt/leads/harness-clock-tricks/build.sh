#!/bin/bash
# Builds the clock-tricks harness: the game's own scene loop, clock (z_kankyo), day watcher (En_Test4), scarecrow (En_Kakasi),
# "Dawn of" screen (z_daytelop), Song of Double Time actor (En_Test6), text boxes, timers and Link, compiled unchanged with gcc -m32.
# Usage: ./build.sh [MM_DIR] ; ./build/clock       Adapted from ../harness-reward-before-record
set -e
export MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
export B=$HERE/build; mkdir -p $B/stubinc $B/obj
export CC="gcc -m32 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -std=gnu99 -g -O1 -w -fno-common -fno-pic -fno-pie -fno-omit-frame-pointer"
export DEF="-D_LANGUAGE_C -DNON_MATCHING -DAVOID_UB -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
export INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
cd $MM
export REAL="src/overlays/actors/ovl_player_actor/z_player.c src/overlays/actors/ovl_En_Test4/z_en_test4.c src/overlays/actors/ovl_En_Test6/z_en_test6.c src/overlays/actors/ovl_En_Kakasi/z_en_kakasi.c src/overlays/gamestates/ovl_daytelop/z_daytelop.c src/code/z_kankyo.c
 src/code/z_play.c src/code/z_pause.c src/code/z_message.c src/code/z_message_nes.c src/code/z_msgevent.c src/code/z_parameter.c src/code/z_eventmgr.c
 src/code/z_sub_s.c src/code/z_schedule.c src/code/z_sram_NES.c src/code/z_inventory.c src/code/z_lifemeter.c src/code/z_kaleido_setup.c src/code/z_scene_table.c
 src/code/z_actor.c src/code/z_player_lib.c src/code/z_collision_check.c src/code/z_bgcheck.c src/code/z_bg_collect.c src/code/z_bg_item.c
 src/code/z_skelanime.c src/code/sys_matrix.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_math.c src/code/z_lib.c src/code/z_olib.c
 src/code/z_rcp.c src/code/z_common_data.c src/code/z_skin_matrix.c src/boot/libc64/qrand.c src/boot/libc64/math64.c 
 src/code/gfxalloc.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
python3 $HERE/tools/gen_text.py $B/stubinc; rm -f $B/obj/z_message*.o   # the list of text boxes is compiled into these
H=$(grep -hoE '#include "assets/[^"]+"' $REAL include/*.h src/overlays/actors/*/z_*.h src/overlays/effects/*/*.h | sed -E 's/#include "(.*)"/\1/' | grep -v '^assets/text' | sort -u)
python3 $HERE/tools/gen_assets.py $MM $B/stubinc $H
comp() { f=$1; o=$B/obj/$(basename $f .c).o; [ $o -nt $f ] && [ $o -nt $B/stubinc/messages.S.stamp ] && return 0
  for i in $(seq 1 30); do   # empty stand-ins for headers that only exist after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "empty stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h; done
  $CC $DEF $INC -c $f -o $o 2> $o.log || { echo "FAILED $f"; grep -E "error" $o.log | head -5; rm -f $o; return 0; }; }
export -f comp
[ -f $B/stubinc/messages.S.stamp ] || touch -d '1 minute ago' $B/stubinc/messages.S.stamp
for f in $REAL; do comp $f; done
comp $B/stubinc/player_anims.c
objcopy --redefine-sym sIsLoaded=t4IsLoaded --globalize-symbol=t4IsLoaded $B/obj/z_en_test4.o   # so a scene load can reset it, as reloading the overlay does
gcc -m32 -c $B/stubinc/messages.S -o $B/obj/messages.o
$CC $DEF $INC -I$HERE -c $HERE/clock.c -o $B/obj/clock.o
gcc -m32 -g -O1 -fno-pic -fno-pie -c $HERE/host.c -o $B/obj/host.o
rm -f $B/stubs.o; python3 $HERE/tools/gen_stubs.py $MM $B/stubs.c $B/obj/*.o
gcc -m32 -w -fno-pic -fno-pie -c $B/stubs.c -o $B/stubs.o
# The game turns addresses into segment numbers; 0x0C is a segment nothing touches, so our own data stays where it is.
gcc -m32 -no-pie -Wl,-Ttext-segment=0x0C000000 $B/obj/*.o $B/stubs.o -lm -o $B/clock
echo "built $B/clock"
