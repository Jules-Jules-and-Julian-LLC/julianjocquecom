#!/bin/bash
# Builds the "fairy and Bombchu" harness: the game's own Link, Bombchu, bomb, explosion, stray fairy, pot, dropped item, Boe, ReDead,
# cutscene manager, collision and actor-heap code, compiled natively from the read-only decomp, plus a made-up square.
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
REAL="src/code/z_room.c $A/ovl_En_Holl/z_en_holl.c src/code/z_actor.c src/code/z_scene.c src/code/z_play.c src/code/z_en_item00.c
 $A/ovl_En_Elforg/z_en_elforg.c $A/ovl_Door_Ana/z_door_ana.c $A/ovl_Door_Shutter/z_door_shutter.c $A/ovl_En_Box/z_en_box.c $A/ovl_En_Bom_Chu/z_en_bom_chu.c $A/ovl_En_Bom/z_en_bom.c
 $A/ovl_En_Clear_Tag/z_en_clear_tag.c $A/ovl_Obj_Tsubo/z_obj_tsubo.c $A/ovl_En_Mkk/z_en_mkk.c $A/ovl_En_Rd/z_en_rd.c $A/ovl_Obj_Kinoko/z_obj_kinoko.c src/code/z_eventmgr.c $A/ovl_player_actor/z_player.c
 src/code/z_player_lib.c src/code/z_map_exp.c src/code/z_parameter.c src/code/z_inventory.c src/code/z_bgcheck.c src/code/z_collision_check.c
 src/boot/libc64/__osMalloc.c src/code/z_malloc.c"
# the library code they call, unmodified
REAL="$REAL src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/sys_matrix.c
 src/code/z_collision_btltbls.c src/code/z_skelanime.c src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c
 src/code/listalloc.c src/code/z_player_call.c src/code/z_skin_matrix.c src/code/gfxalloc.c
 src/boot/libc64/math64.c src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
[ -f $B/assets.c ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
python3 $HERE/tools/gen_ovl_assets.py $MM $B ovl_En_Holl ovl_En_Bom ovl_En_Clear_Tag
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
for f in glue fairy; do $CC $DEF $INC -c $HERE/harness/$f.c -o $B/o/$f.o; done
OBJS=$(for f in $REAL; do echo $B/o/$(basename $f .c).o; done)
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $B/o/assets.o $B/o/glue.o $B/o/fairy.o
gcc -m32 -w -O1 -fno-pic -fno-pie -fno-builtin -c $B/stubs.c -o $B/o/stubs.o
# linked at 0x0C000000 so native pointers never sit in a memory segment the game re-points (0x02-0x0A)
gcc -m32 -no-pie -Wl,-Ttext-segment=0x0C000000 -o $B/fairy $OBJS $B/o/fairy.o $B/o/assets.o $B/o/glue.o $B/o/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/fairy"
