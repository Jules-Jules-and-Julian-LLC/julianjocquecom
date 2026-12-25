#!/bin/bash
# Builds two programs: retry (Sakon's Hideout, lead c005-1) and postman (lead c126-0), from the game's own files in the read-only decomp.
# Usage: ./build.sh [MM_DIR]     (needs gcc-multilib, python3; 1 core, about 2 minutes the first time)
# tools/ and harness/glue.c started as a copy of ../harness-room-loads-twice (2026-12-25).
set -e
export LC_ALL=C
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build; mkdir -p $B/stubinc $B/o
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE/harness -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
A=src/overlays/actors
# the code under test, unmodified
REAL="src/code/z_room.c src/code/z_actor.c src/code/z_scene.c src/code/z_scene_table.c src/code/z_play.c src/code/z_game_over.c src/code/z_fbdemo_fade.c src/code/z_fbdemo_dlftbls.c
 src/code/z_schedule.c $A/ovl_En_Test3/z_en_test3.c $A/ovl_Obj_Nozoki/z_obj_nozoki.c $A/ovl_En_Bom/z_en_bom.c $A/ovl_player_actor/z_player.c
 src/code/z_player_lib.c src/code/z_map_exp.c src/code/z_parameter.c src/code/z_inventory.c src/code/z_bgcheck.c src/code/z_collision_check.c
 src/boot/libc64/__osMalloc.c src/code/z_malloc.c src/code/z_en_item00.c"
# the library code they call, unmodified
REAL="$REAL src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_matrix.c
 src/code/z_collision_btltbls.c src/code/z_skelanime.c src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c
 src/code/listalloc.c src/code/z_player_call.c src/code/z_skin_matrix.c src/code/gfxalloc.c
 src/boot/libc64/math64.c src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
[ -f $B/assets.c ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
for o in En_Test3 En_Pm; do   # the game's own schedule scripts, through the decomp's own compiler
  mkdir -p $B/stubinc/$A/ovl_$o; python3 $MM/tools/buildtools/schc.py -o $B/stubinc/$A/ovl_$o/scheduleScripts.schl.inc $MM/$A/ovl_$o/scheduleScripts.schl
done
python3 $HERE/tools/gen_overlays.py $MM $HERE/../../machine/heap/data/actors.txt $B/overlays.inc
cd $MM
for f in $REAL; do
  o=$B/o/$(basename $f .c).o; d=$B/decl_$(basename $f .c).h
  [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && continue
  : > $d
  for i in $(seq 1 60); do   # empty stand-ins for any other header that only exists after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  for i in 1 2 3 4; do       # picture and model names those headers would have declared
    $CC $DEF $INC -include $d -fsyntax-only -fmax-errors=0 $f 2>&1 | grep -oE "error: '[A-Za-z0-9_]+' undeclared" | sed -E "s/error: '(.*)' undeclared/\1/" | sort -u > $d.und || true
    [ -s $d.und ] || break; sed -E 's/(.*)/extern unsigned char \1[];/' $d.und >> $d
  done
  $CC $DEF $INC -include $d -c $f -o $o || { echo "FAILED $f"; exit 1; }
done
$CC $DEF $INC -c $B/assets.c -o $B/o/assets.o
for f in glue retry; do $CC $DEF $INC -c $HERE/harness/$f.c -o $B/o/$f.o; done
OBJS=$(for f in $REAL; do echo $B/o/$(basename $f .c).o; done)
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $B/o/assets.o $B/o/glue.o $B/o/retry.o
gcc -m32 -w -O1 -fno-pic -fno-pie -fno-builtin -c $B/stubs.c -o $B/o/stubs.o
# linked at 0x0C000000 so native pointers never sit in a memory segment the game re-points (0x02-0x0A)
gcc -m32 -no-pie -Wl,-Ttext-segment=0x0C000000 -o $B/retry $OBJS $B/o/retry.o $B/o/assets.o $B/o/glue.o $B/o/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/retry"

# ---- postman (lead c126-0): the whole z_kankyo.c (clock, postman timing), z_schedule.c, z_en_pm.c and z_common_data.c
P=$B/pm; mkdir -p $P
POST="src/code/z_kankyo.c src/code/z_schedule.c src/code/z_common_data.c src/code/z_lib.c"
for f in $POST $A/ovl_En_Pm/z_en_pm.c $HERE/harness/postman.c; do
  n=$(basename $f .c); d=$P/decl_$n.h; : > $d
  for i in $(seq 1 60); do h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/'); [ -z "$h" ] && break; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h; done
  for i in 1 2 3 4; do $CC $DEF $INC -include $d -fsyntax-only -fmax-errors=0 $f 2>&1 | grep -oE "error: '[A-Za-z0-9_]+' undeclared" | sed -E "s/error: '(.*)' undeclared/\1/" | sort -u > $d.und || true; [ -s $d.und ] || break; sed -E 's/(.*)/extern unsigned char \1[];/' $d.und >> $d; done
  [ $n = z_en_pm ] && continue            # postman.c includes z_en_pm.c whole, to reach its schedules
  $CC $DEF $INC -include $d -c $f -o $P/$n.o
done
PO="$P/z_kankyo.o $P/z_schedule.o $P/z_common_data.o $P/z_lib.o"
cp $B/o/assets.o $P/; python3 $HERE/tools/autostub.py $MM $B/pmstubs.c $PO $P/assets.o $P/postman.o
gcc -m32 -w -O1 -fno-pic -fno-pie -fno-builtin -c $B/pmstubs.c -o $P/stubs.o
gcc -m32 -no-pie -Wl,-Ttext-segment=0x0C000000 -o $B/postman $PO $P/postman.o $P/assets.o $P/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/postman"
