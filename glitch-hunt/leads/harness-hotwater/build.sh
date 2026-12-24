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
grep -vE '^(malloc|calloc|free|memset|memcpy|memmove|memcmp|printf|snprintf|exit|_gp_disp|__.*)$' $B/undef.txt | grep -vFf <(sed 's/ = .*//' $B/stubinc/assets.ld) > $B/undef_fn.txt || true
python3 tools/gen_stubs.py $B/undef_fn.txt src/stubs.c $B/auto_stubs.c
$CC -EB -mabi=32 -mno-abicalls -fno-pic -G0 -fno-builtin -w -c $B/auto_stubs.c -o $B/auto_stubs.o
$CC -EB -mabi=32 -mno-abicalls -static -o $B/hotwater $OBJS $B/stubs.o $B/hotwater.o $B/auto_stubs.o $B/stubinc/assets.ld -lm
echo "built $B/hotwater"
