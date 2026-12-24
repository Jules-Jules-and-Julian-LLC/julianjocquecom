#!/bin/bash
# Builds the c005-1 harness: the game's own scene start, frame loop, Link, Kafei, bomb and game over code, compiled natively
# from the read-only decomp, on three made-up scenes.
# Usage: ./build.sh [MM_DIR]     (needs gcc-multilib and python3; 1 to 2 minutes, 2 jobs).  SAN=1 adds AddressSanitizer.
# tools/ and parts of harness/glue.c started as a copy of ../harness-c022-2 (2026-12-24).
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build${SAN:+-san}; mkdir -p $B/stubinc $B/o
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w"
[ -n "$SAN" ] && CC="$CC -fsanitize=address -fsanitize-recover=address"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE/harness -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
A=src/overlays/actors
# the code under test, unmodified, whole files
REAL="src/code/z_play.c src/code/z_game_over.c src/code/z_room.c src/code/z_scene.c src/code/z_scene_table.c src/code/z_demo.c src/code/z_eventmgr.c
 src/code/z_schedule.c src/code/z_fbdemo_fade.c $A/ovl_player_actor/z_player.c $A/ovl_En_Test3/z_en_test3.c $A/ovl_En_Bom/z_en_bom.c
 $A/ovl_En_Test7/z_en_test7.c src/code/z_actor.c src/code/z_bgcheck.c src/code/z_collision_check.c src/code/z_player_lib.c"
# the library code it calls, unmodified
REAL="$REAL src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_matrix.c
 src/code/z_collision_btltbls.c src/code/z_skelanime.c src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c
 src/code/listalloc.c src/code/z_inventory.c src/code/z_skin_matrix.c src/code/object_table.c src/code/gfxalloc.c src/code/z_shrink_window.c src/code/z_sub_s.c
 src/boot/libc64/math64.c src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
OVL="z_player z_en_test3 z_en_bom z_en_test7"     # overlays: the console reloads their data with every scene
[ -f $B/assets.c ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
cd $MM
for a in En_Test3; do   # Kafei's timetable, compiled by the decomp's own script compiler
  d=$B/stubinc/$A/ovl_$a; mkdir -p $d; [ -f $d/scheduleScripts.schl.inc ] || PYTHONDONTWRITEBYTECODE=1 python3 tools/buildtools/schc.py -o $d/scheduleScripts.schl.inc $A/ovl_$a/scheduleScripts.schl
done
for f in $REAL; do
  o=$B/o/$(basename $f .c).o
  [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && continue
  for i in $(seq 1 60); do   # empty stand-ins for any other header that only exists after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  $CC $DEF $INC -c $f -o $o || echo "FAILED $f" &
  while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
done; wait
# Health_ChangeBy is the only function needed from z_parameter.c: take its lines as they are
{ echo '#include "global.h"'; awk '/^s32 Health_ChangeBy\(/{f=1} f{print} /^}/{f=0}' src/code/z_parameter.c; } > $B/health.c
$CC $DEF $INC -c $B/health.c -o $B/o/health.o
$CC $DEF $INC -c $B/assets.c -o $B/o/assets.o
for f in glue hideout; do $CC $DEF $INC -c $HERE/harness/$f.c -o $B/o/$f.o; done
OBJS=""
for f in $REAL; do n=$(basename $f .c); o=$B/o/$n.o
  case " $OVL " in *" $n "*)   # give the overlay's variables their own sections, so that the harness can put them back as a fresh load would
    objcopy --rename-section .data=ovl_data,alloc,load,data,contents --rename-section .bss=ovl_bss,alloc,load,data,contents $o $B/o/ovl_$n.o; o=$B/o/ovl_$n.o;; esac
  OBJS="$OBJS $o"; done
OBJS="$OBJS $B/o/health.o $B/o/assets.o $B/o/glue.o $B/o/hideout.o"
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS
gcc -m32 -w -O1 -fno-pic -fno-pie -c $B/stubs.c -o $B/o/stubs.o
# linked at 0x0C000000 so that native pointers never sit in a memory segment the game re-points (0x02-0x0A)
gcc -m32 -no-pie ${SAN:+-fsanitize=address} -Wl,-Ttext-segment=0x0C000000 -o $B/hideout $OBJS $B/o/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/hideout"
