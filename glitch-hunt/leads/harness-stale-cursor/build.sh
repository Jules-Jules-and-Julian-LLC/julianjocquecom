#!/bin/bash
# Build the native 32-bit stale-cursor harness: ./build.sh   (then ./build/stale)
# Copied and cut down from ../../machine/native-items/build.sh (no sanitizers, no fuzzer).
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}
B=build; mkdir -p $B
python3 tools/gen_asset_headers.py $MM $B/stubinc
mkdir -p $B/stubinc/text $B/stubinc/assets/objects/object_mm
echo "/* empty stand-in: message text needs the ROM */" > $B/stubinc/text/message_data.h
cp $B/stubinc/text/message_data.h $B/stubinc/text/message_data_staff.h
printf '#define OBJECT_MM_LIMB_MAX 16\n' > $B/stubinc/assets/objects/object_mm/object_mm.h
python3 tools/extract_defs.py $MM $B/extracted.c

BASE="-m32 -std=gnu89 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -fno-pic -fno-pie -fno-stack-protector -g -O1 -w"
DEFS="-DNON_MATCHING -D_LANGUAGE_C -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -DMM_VERSION=N64_US -D_MIPS_SZLONG=32"
INC="-I$MM/include -I$MM/include/libc -I$MM/src -I$MM -I$B/stubinc -Iharness"
K=src/overlays/kaleido_scope/ovl_kaleido_scope
UNITS="src/code/z_parameter.c src/code/z_inventory.c src/code/z_lifemeter.c src/code/z_sram_NES.c src/code/z_lib.c
 src/code/z_common_data.c src/code/z_kaleido_setup.c $K/z_kaleido_item.c $K/z_kaleido_mask.c
 $K/z_kaleido_scope_NES.c $K/z_kaleido_collect.c $K/z_kaleido_map.c"
printf '#include "global.h"\n#include "z64horse.h"\n#include "z64map.h"\n#include "z64voice.h"\n#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"\n' > $B/pre.h
OBJS=""
for u in $UNITS; do
  o=$B/$(basename $u .c).o; OBJS="$OBJS $o"
  [ $o -nt $MM/$u ] || gcc $BASE $DEFS $INC -I$B -include $B/pre.h -c $MM/$u -o $o &
  while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
done; wait
gcc $BASE $DEFS $INC -I$B -include $B/pre.h -c $B/extracted.c -o $B/extracted.o
gcc $BASE $DEFS $INC -c harness/stubs.c -o $B/stubs.o
gcc $BASE $DEFS $INC -I$B -include $B/pre.h -c harness/stale.c -o $B/stale.o
OBJS="$OBJS $B/extracted.o $B/stubs.o $B/stale.o"
ld -m elf_i386 -r $OBJS -o $B/all.o 2>/dev/null
nm -u $B/all.o | awk '{print $2}' > $B/undef.txt
for o in $OBJS; do readelf -rW $o; done | awk '$3 ~ /R_386_(PC32|PLT32)/ {print $5}' | sort -u > $B/fn_syms.txt
grep -Fxf $B/fn_syms.txt $B/undef.txt | grep -v "^__udivdi3\|^__divdi3\|^__umoddi3\|^__moddi3\|^malloc$\|^calloc$\|^free$\|^memset$\|^memcpy$\|^memmove$\|^memcmp$\|^printf$\|^puts$\|^putchar$\|^strcmp$\|^snprintf$" > $B/undef_fn.txt || true
python3 tools/gen_stubs.py $B/undef_fn.txt harness/stubs.c $B/auto_stubs.c
gcc -m32 -g -O1 -fno-pic -fno-pie -w -c $B/auto_stubs.c -o $B/auto_stubs.o
gcc -m32 -no-pie -o $B/stale $OBJS $B/auto_stubs.o $B/stubinc/assets.ld -lm
echo "built $B/stale"
