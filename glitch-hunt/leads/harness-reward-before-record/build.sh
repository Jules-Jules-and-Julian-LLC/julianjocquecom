#!/bin/bash
# Builds the reward harness: the game's own z_play / z_message / z_msgevent / z_player / z_actor / z_parameter code, plus the
# complete Koume (En_Dnh) and Madame Aroma (En_Al) actors, compiled unchanged with gcc -m32.
# Usage: ./build.sh [MM_DIR] ; ./build/twice       Tools adapted from ../harness-stale-cursor/window
set -e
export MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
export B=$HERE/build; mkdir -p $B/stubinc/src/overlays/actors/ovl_En_Al $B/obj
export CC="gcc -m32 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -std=gnu99 -g -O1 -w -fno-common -fno-pic -fno-pie -fno-omit-frame-pointer"
export DEF="-D_LANGUAGE_C -DNON_MATCHING -DAVOID_UB -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
export INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
cd $MM
export REAL="src/overlays/actors/ovl_player_actor/z_player.c src/overlays/actors/ovl_En_Dnh/z_en_dnh.c src/overlays/actors/ovl_En_Al/z_en_al.c
 src/overlays/actors/ovl_En_Test7/z_en_test7.c src/overlays/actors/ovl_En_Tru_Mt/z_en_tru_mt.c src/overlays/actors/ovl_En_Ginko_Man/z_en_ginko_man.c
 src/code/z_play.c src/code/z_pause.c src/code/z_message.c src/code/z_message_nes.c src/code/z_msgevent.c src/code/z_parameter.c src/code/z_eventmgr.c
 src/code/z_sub_s.c src/code/z_schedule.c src/code/z_sram_NES.c src/code/z_inventory.c src/code/z_lifemeter.c src/code/z_kaleido_setup.c src/code/z_scene_table.c
 src/code/z_actor.c src/code/z_player_lib.c src/code/z_collision_check.c src/code/z_bgcheck.c src/code/z_bg_collect.c src/code/z_bg_item.c
 src/code/z_skelanime.c src/code/sys_matrix.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_math.c src/code/z_lib.c src/code/z_olib.c
 src/code/z_rcp.c src/code/z_common_data.c src/code/z_skin_matrix.c src/boot/libc64/qrand.c src/boot/libc64/math64.c 
 src/code/gfxalloc.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
python3 $HERE/tools/gen_text.py $B/stubinc; rm -f $B/obj/z_message*.o   # the list of text boxes is compiled into these
H=$(grep -hoE '#include "assets/[^"]+"' $REAL include/*.h src/overlays/actors/*/z_*.h src/overlays/effects/*/*.h | sed -E 's/#include "(.*)"/\1/' | grep -v '^assets/text' | sort -u)
python3 $HERE/tools/gen_assets.py $MM $B/stubinc $H
# Her timetable is compiled by a tool of the decomp that is not installed here. Stand-in: "she is at the Milk Bar table" (result 2).
printf 'static ScheduleScript D_80BDFC70[] = { SCHEDULE_CMD_RET_VAL_L(2) };\n' > $B/stubinc/src/overlays/actors/ovl_En_Al/scheduleScripts.schl.inc
comp() { f=$1; o=$B/obj/$(basename $f .c).o; [ $o -nt $f ] && [ $o -nt $B/stubinc/messages.S.stamp ] && return 0
  for i in $(seq 1 30); do   # empty stand-ins for headers that only exist after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "empty stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h; done
  $CC $DEF $INC -c $f -o $o 2> $o.log || { echo "FAILED $f"; grep -E "error" $o.log | head -5; rm -f $o; return 0; }; }
export -f comp
[ -f $B/stubinc/messages.S.stamp ] || touch -d '1 minute ago' $B/stubinc/messages.S.stamp
for f in $REAL; do comp $f; done
comp $B/stubinc/player_anims.c
gcc -m32 -c $B/stubinc/messages.S -o $B/obj/messages.o
$CC $DEF $INC -I$HERE -c $HERE/twice.c -o $B/obj/twice.o
gcc -m32 -g -O1 -fno-pic -fno-pie -c $HERE/host.c -o $B/obj/host.o
rm -f $B/stubs.o; python3 $HERE/tools/gen_stubs.py $MM $B/stubs.c $B/obj/*.o
gcc -m32 -w -fno-pic -fno-pie -c $B/stubs.c -o $B/stubs.o
# The game turns addresses into segment numbers; 0x0C is a segment nothing touches, so our own data stays where it is.
gcc -m32 -no-pie -Wl,-Ttext-segment=0x0C000000 $B/obj/*.o $B/stubs.o -lm -o $B/twice
echo "built $B/twice"
