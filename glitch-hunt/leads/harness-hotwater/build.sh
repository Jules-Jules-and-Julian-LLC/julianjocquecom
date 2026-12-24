#!/bin/bash
# Build the hot-water proof as a big-endian 32-bit MIPS program, so SaveContext has the console's own
# layout and byte order. Needs: gcc-mips-linux-gnu, qemu-user. No ROM. Usage: ./build.sh && ./run.sh
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}
B=build; mkdir -p $B
CC=mips-linux-gnu-gcc
python3 tools/gen_asset_headers.py $MM $B/stubinc
mkdir -p $B/stubinc/text $B/stubinc/assets/objects/object_mm
echo "/* empty stand-in: message text needs the ROM */" > $B/stubinc/text/message_data.h
cp $B/stubinc/text/message_data.h $B/stubinc/text/message_data_staff.h
printf '#define OBJECT_MM_LIMB_MAX 16\n' > $B/stubinc/assets/objects/object_mm/object_mm.h
python3 tools/extract_defs.py $MM $B/extracted.c
BASE="-EB -mabi=32 -mno-abicalls -fno-pic -G0 -std=gnu89 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -g -O1 -w"
DEFS="-DNON_MATCHING -D_LANGUAGE_C -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -DMM_VERSION=N64_US -D_MIPS_SZLONG=32"
INC="-I$MM/include -I$MM/include/libc -I$MM/src -I$MM -I$B/stubinc -Isrc"
K=src/overlays/kaleido_scope/ovl_kaleido_scope
UNITS="src/code/z_parameter.c src/code/z_inventory.c src/code/z_lifemeter.c src/code/z_sram_NES.c src/code/z_lib.c
 src/code/z_common_data.c src/code/z_kaleido_setup.c $K/z_kaleido_item.c $K/z_kaleido_mask.c $K/z_kaleido_scope_NES.c
 $K/z_kaleido_collect.c $K/z_kaleido_map.c"
printf '#include "global.h"\n#include "z64horse.h"\n#include "z64map.h"\n#include "z64voice.h"\n#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"\n' > $B/pre.h
OBJS=""
for u in $UNITS; do o=$B/$(basename $u .c).o; OBJS="$OBJS $o"
  $CC $BASE $DEFS $INC -include $B/pre.h -c $MM/$u -o $o &
  while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
done; wait
$CC $BASE $DEFS $INC -include $B/pre.h -c $B/extracted.c -o $B/extracted.o; OBJS="$OBJS $B/extracted.o"
$CC $BASE $DEFS $INC -c src/stubs.c -o $B/stubs.o
$CC $BASE $DEFS $INC -include $B/pre.h -c src/hotwater.c -o $B/hotwater.o
mips-linux-gnu-ld -EB -r $OBJS $B/stubs.o $B/hotwater.o -o $B/all.o
mips-linux-gnu-nm -u $B/all.o | awk '{print $2}' > $B/undef.txt
grep -vE '^(malloc|calloc|free|memset|memcpy|memmove|memcmp|printf|snprintf|exit|strcmp|_gp_disp|__.*)$' $B/undef.txt | grep -vFf <(sed 's/ = .*//' $B/stubinc/assets.ld) > $B/undef_fn.txt || true
python3 tools/gen_stubs.py $B/undef_fn.txt src/stubs.c $B/auto_stubs.c
$CC -EB -mabi=32 -mno-abicalls -fno-pic -G0 -fno-builtin -w -c $B/auto_stubs.c -o $B/auto_stubs.o
$CC -EB -mabi=32 -mno-abicalls -static -o $B/hotwater $OBJS $B/stubs.o $B/hotwater.o $B/auto_stubs.o $B/stubinc/assets.ld -lm
echo "built $B/hotwater"

# --- second program: real water actor vs real ice block through the real collision code ---
python3 tools/extract_defs.py $MM $B/extracted_actor.c actor
mkdir -p $B/stubinc/assets/objects/gameplay_keep  # declarations only; the draw functions that use them never run
printf '#include "ultra64.h"\nextern Gfx gEffFire1DL[];\nextern Gfx gEffIceFragment3DL[];\n' > $B/stubinc/assets/objects/gameplay_keep/gameplay_keep.h
A=src/overlays/actors
OBJS2=""
for u in src/code/z_collision_check.c src/code/sys_math3d.c src/code/z_lib.c $A/ovl_Obj_Aqua/z_obj_aqua.c $A/ovl_Obj_Ice_Poly/z_obj_ice_poly.c; do
  o=$B/m_$(basename $u .c).o; OBJS2="$OBJS2 $o"
  $CC $BASE $DEFS $INC -include $B/pre.h -c $MM/$u -o $o
done
$CC $BASE $DEFS $INC -include $B/pre.h -c $B/extracted_actor.c -o $B/extracted_actor.o; OBJS2="$OBJS2 $B/extracted_actor.o"
$CC $BASE $DEFS $INC -include $B/pre.h -c src/melt.c -o $B/melt.o
# sys_math3d.c is real in this program, so rename the stand-in of the one function both define
$CC $BASE $DEFS $INC -DMath3D_Vec3fMagnitude=unused_standin -c src/stubs.c -o $B/stubs2.o
mips-linux-gnu-ld -EB -r $OBJS2 $B/stubs2.o $B/melt.o -o $B/all2.o
mips-linux-gnu-nm -u $B/all2.o | awk '{print $2}' | grep -vE '^(malloc|calloc|free|memset|memcpy|memmove|memcmp|printf|snprintf|exit|strcmp|_gp_disp|__.*)$' | grep -vFf <(sed 's/ = .*//' $B/stubinc/assets.ld) > $B/undef_fn2.txt || true
python3 tools/gen_stubs.py $B/undef_fn2.txt src/stubs.c $B/auto_stubs2.c
$CC -EB -mabi=32 -mno-abicalls -fno-pic -G0 -fno-builtin -w -c $B/auto_stubs2.c -o $B/auto_stubs2.o
$CC -EB -mabi=32 -mno-abicalls -static -o $B/melt $OBJS2 $B/stubs2.o $B/melt.o $B/auto_stubs2.o $B/stubinc/assets.ld -lm
echo "built $B/melt"

# --- third program: the Doggy Racetrack owner's start-up with every dog-race state ---
mkdir -p $B/stubinc/assets/objects/object_aob  # declarations only; limb count 16 follows from the struct's offsets
printf '#include "ultra64.h"\n#include "z64animation.h"\nenum { MAMAMU_YAN_LIMB_TORSO = 9, MAMAMU_YAN_LIMB_LEFT_UPPER_ARM, MAMAMU_YAN_LIMB_RIGHT_UPPER_ARM = 13, MAMAMU_YAN_LIMB_HEAD = 15, MAMAMU_YAN_LIMB_MAX };\nextern FlexSkeletonHeader gMamamuYanSkel;\nextern AnimationHeader gMamamuYanIdleAnim, gMamamuYanLaughStartAnim, gMamamuYanLaughLoopAnim, gMamamuYanSurpriseStartAnim, gMamamuYanSurpriseLoopAnim;\nextern u64 gMamamuYanEyeOpenTex[], gMamamuYanEyeHalfTex[], gMamamuYanEyeClosedTex[];\nextern Gfx gMamamuYanHeadDL[];\n' > $B/stubinc/assets/objects/object_aob/object_aob.h
mkdir -p $B/stubinc/assets/objects/object_dog
printf '#include "ultra64.h"\n#define DOG_LIMB_MAX 13\n' > $B/stubinc/assets/objects/object_dog/object_dog.h
$CC $BASE $DEFS $INC -include $B/pre.h -c $MM/$A/ovl_En_Aob_01/z_en_aob_01.c -o $B/r_aob.o
$CC $BASE $DEFS $INC -include $B/pre.h -c src/racetrack.c -o $B/racetrack.o
mips-linux-gnu-ld -EB -r $B/r_aob.o $B/stubs.o $B/racetrack.o -o $B/all3.o
mips-linux-gnu-nm -u $B/all3.o | awk '{print $2}' | grep -vE '^(malloc|calloc|free|memset|memcpy|memmove|memcmp|printf|snprintf|exit|strcmp|fflush|_gp_disp|__.*)$' > $B/undef_fn3.txt || true
python3 tools/gen_stubs.py $B/undef_fn3.txt src/stubs.c $B/auto_stubs3.c
$CC -EB -mabi=32 -mno-abicalls -fno-pic -G0 -fno-builtin -w -c $B/auto_stubs3.c -o $B/auto_stubs3.o
$CC -EB -mabi=32 -mno-abicalls -static -o $B/racetrack $B/r_aob.o $B/stubs.o $B/racetrack.o $B/auto_stubs3.o -lm
echo "built $B/racetrack"
