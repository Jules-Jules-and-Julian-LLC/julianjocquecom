#!/bin/bash
# Build the native 32-bit harness. Usage: ./build.sh [cov]   (cov = also build a gcov binary)
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}
B=build; mkdir -p $B
python3 tools/gen_asset_headers.py $MM $B/stubinc
mkdir -p $B/stubinc/text $B/stubinc/assets/objects/object_mm
echo "/* empty stand-in: message text needs the ROM */" > $B/stubinc/text/message_data.h
cp $B/stubinc/text/message_data.h $B/stubinc/text/message_data_staff.h
printf '/* stand-in: limb count derived from EnMm3 offsets 0x1E0..0x240 */\n#define OBJECT_MM_LIMB_MAX 16\n' > $B/stubinc/assets/objects/object_mm/object_mm.h
python3 tools/extract_defs.py $MM $B/extracted.c

BASE="-m32 -std=gnu89 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -fno-pic -fno-pie -fno-stack-protector -fno-omit-frame-pointer -g -O1 -w"
DEFS="-DNON_MATCHING -D_LANGUAGE_C -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -DMM_VERSION=N64_US -D_MIPS_SZLONG=32"
INC="-I$MM/include -I$MM/include/libc -I$MM/src -I$MM -I$B/stubinc -Iharness"
SAN="-fsanitize=address -fsanitize-recover=address -fsanitize=bounds-strict,shift,integer-divide-by-zero -fsanitize-coverage=trace-pc"
UNITS="src/code/z_parameter.c src/code/z_inventory.c src/code/z_lifemeter.c src/code/z_sram_NES.c src/code/z_lib.c
 src/code/z_common_data.c src/code/z_kaleido_setup.c
 src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_item.c src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_mask.c
 src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_collect.c
 src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_map.c"

build_variant() { # $1 = suffix, $2 = extra flags for game units
  local S=$1 X=$2 OBJS=""
  # pass 1: plain objects, only to learn table sizes for the sized redeclarations
  if [ ! -f $B/sized_decls.h ]; then
    : > $B/sized_decls.h
    for u in $UNITS; do gcc $BASE $DEFS $INC -c $MM/$u -o $B/pre_$(basename $u .c).o; done
    gcc $BASE $DEFS $INC -c $B/extracted.c -o $B/pre_extracted.o
    python3 tools/gen_sized_decls.py $MM $B/sized_decls.h $B/pre_*.o
  fi
  printf '#include "global.h"\n#include "z64horse.h"\n#include "z64map.h"\n#include "z64voice.h"\n#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"\n#include "sized_decls.h"\n' > $B/pre.h
  for u in $UNITS; do
    o=$B/$(basename $u .c)$S.o; OBJS="$OBJS $o"
    gcc $BASE $DEFS $INC -I$B $X -include $B/pre.h -c $MM/$u -o $o &
    while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
  done; wait
  gcc $BASE $DEFS $INC -I$B $X -include $B/pre.h -c $B/extracted.c -o $B/extracted$S.o; OBJS="$OBJS $B/extracted$S.o"
  gcc $BASE $DEFS $INC -fsanitize=address -c harness/stubs.c -o $B/stubs$S.o
  gcc $BASE $DEFS $INC -I$B -fsanitize=address -include $B/pre.h -c harness/game_side.c -o $B/game_side$S.o
  gcc -m32 -g -O1 -fno-pic -fno-pie -Iharness -c harness/fuzz.c -o $B/fuzz$S.o
  gcc -m32 -g -O1 -fno-pic -fno-pie -Iharness -c harness/ubsan_hooks.c -o $B/ubsan_hooks$S.o
  ld -m elf_i386 -r $OBJS $B/stubs$S.o $B/game_side$S.o -o $B/all$S.o 2>/dev/null
  nm -u $B/all$S.o | awk '{print $2}' > $B/undef.txt
  for o in $OBJS $B/game_side$S.o; do readelf -rW $o; done | awk '$3 ~ /R_386_(PC32|PLT32)/ {print $5}' | sort -u > $B/fn_syms.txt
  grep -Fxf $B/fn_syms.txt $B/undef.txt | grep -v "^__asan\|^__ubsan\|^__sanitizer\|^__gcov\|^__udivdi3\|^__divdi3\|^__umoddi3\|^__moddi3\|^Hit_Record$\|^malloc$\|^calloc$\|^free$\|^memset$\|^memcpy$\|^memmove$\|^memcmp$\|^snprintf$" > $B/undef_fn.txt || true
  python3 tools/gen_stubs.py $B/undef_fn.txt harness/stubs.c $B/auto_stubs.c
  gcc -m32 -g -O1 -fno-pic -fno-pie -w -c $B/auto_stubs.c -o $B/auto_stubs.o
  gcc -m32 -no-pie -fsanitize=address $X -o $B/fuzz$S $OBJS $B/stubs$S.o $B/game_side$S.o $B/fuzz$S.o $B/ubsan_hooks$S.o $B/auto_stubs.o $B/stubinc/assets.ld -lm
  echo "built $B/fuzz$S"
}
build_variant "" "$SAN"
if [ "$1" = cov ]; then build_variant _cov "-fsanitize=bounds-strict,shift,integer-divide-by-zero -fsanitize-coverage=trace-pc --coverage"; fi
