#!/bin/bash
# Build the full-player harness: the game's own play loop, player, actor, text, pause-menu and item code plus
# shop/trade actors, native 32-bit. Usage: ./build2.sh [cov]   (cov = also build a gcov binary)
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}
B=build/v2; S=build/v2/stubinc; mkdir -p $B
if [ ! -f $S/objects.ld ]; then
  python3 tools/gen_asset_headers.py $MM $S
  mkdir -p $S/assets/text
  python3 tools/gen_object_headers.py $MM $S
  python3 tools/gen_world_data.py $MM $S
fi
BASE="-m32 -std=gnu89 -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv -fno-pic -fno-pie -fno-stack-protector -fno-omit-frame-pointer -g -O1 -w"
DEFS="-DNON_MATCHING -D_LANGUAGE_C -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -DMM_VERSION=N64_US -D_MIPS_SZLONG=32"
INC="-I$S -I$MM/include -I$MM/include/libc -I$MM/src -I$MM -Iharness2 -Iharness"
SAN="-fsanitize=address -fsanitize-recover=address -fsanitize=bounds-strict,shift,integer-divide-by-zero -fsanitize-coverage=trace-pc"
K=src/overlays/kaleido_scope/ovl_kaleido_scope; A=src/overlays/actors
CODE="z_olib z_face_reaction z_collision_btltbls z_sub_s z_parameter z_inventory z_lifemeter z_sram_NES z_lib z_common_data z_kaleido_setup z_player_lib z_skelanime z_actor z_message z_message_nes z_msgevent z_eventmgr z_play z_collision_check z_en_item00 sys_math3d sys_math_atan sys_math sys_matrix"
ACTORS="En_Trt/z_en_trt En_Fsn/z_en_fsn En_Kgy/z_en_kgy En_Stone_heishi/z_en_stone_heishi En_Talk_Gibud/z_en_talk_gibud En_Akindonuts/z_en_akindonuts En_Sellnuts/z_en_sellnuts En_Js/z_en_js En_Thiefbird/z_en_thiefbird En_Tru/z_en_tru En_Ossan/z_en_ossan En_Sob1/z_en_sob1 En_GirlA/z_en_girla"
UNITS=""; for c in $CODE; do UNITS="$UNITS src/code/$c.c"; done
UNITS="$UNITS src/libultra/gu/sins.c src/libultra/gu/coss.c $A/ovl_player_actor/z_player.c"
for k in item mask scope_NES collect map; do UNITS="$UNITS $K/z_kaleido_$k.c"; done
for a in $ACTORS; do UNITS="$UNITS $A/ovl_$a.c"; done

build_variant() { # $1 = suffix, $2 = extra flags for game units
  local S2=$1 X=$2 OBJS="" u o
  if [ ! -f $B/sized_decls.h ]; then
    : > $B/sized_decls.h
    for u in $UNITS; do gcc $BASE $DEFS $INC -c $MM/$u -o $B/pre_$(basename $u .c).o & while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done; done; wait
    python3 tools/gen_sized_decls.py $MM $B/sized_decls.h $B/pre_*.o > $B/sized.log
  fi
  printf '#include "global.h"\n#include "z64horse.h"\n#include "z64map.h"\n#include "z64voice.h"\n#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"\n#include "sized_decls.h"\n' > $B/pre.h
  for u in $UNITS; do
    o=$B/$(basename $u .c)$S2.o; OBJS="$OBJS $o"
    if [ ! -f $o ] || [ $MM/$u -nt $o ] || [ $B/sized_decls.h -nt $o ]; then
      gcc $BASE $DEFS $INC -I$B $X -include $B/pre.h -c $MM/$u -o $o &
      while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
    fi
  done; wait
  gcc $BASE $DEFS $INC -I$B -fsanitize=address -c harness2/world.c -o $B/world$S2.o
  gcc $BASE $DEFS $INC -I$B -fsanitize=address -include $B/pre.h -c harness2/game.c -o $B/game$S2.o
  gcc -m32 -g -O1 -fno-pic -fno-pie -Iharness -c harness2/fuzz2.c -o $B/fuzz2$S2.o
  gcc -m32 -g -O1 -fno-pic -fno-pie -Iharness -c harness/ubsan_hooks.c -o $B/ubsan_hooks$S2.o
  ld -m elf_i386 -r $OBJS $B/world$S2.o $B/game$S2.o $B/fuzz2$S2.o $B/ubsan_hooks$S2.o -o $B/all$S2.o
  nm -u $B/all$S2.o | awk '{print $2}' | sort -u > $B/undef.txt
  (grep -oP "^(PROVIDE\()?\K\w+(?= ?=)" $S/assets.ld $S/objects.ld -h; echo _message_data_staticSegmentRomStart) | sort -u > $B/asset_syms.txt
  readelf -rW $B/all$S2.o | awk '$3 ~ /R_386_(PC32|PLT32)/ {print $5}' | sort -u > $B/called.txt
  comm -23 $B/undef.txt $B/asset_syms.txt | grep -v "^__asan\|^__ubsan\|^__sanitizer\|^__gcov\|^__udivdi3\|^__divdi3\|^__umoddi3\|^__moddi3\|^__wrap\|^__real" > $B/undef_all.txt
  python3 - $B/undef_all.txt > $B/undef2.txt <<'P'
import sys, subprocess
libc = set("malloc calloc free memset memcpy memmove memcmp snprintf fprintf printf fopen fclose fputc fputs atof atoi strtoull strcmp strlen strstr strchr sscanf time difftime fork waitpid _exit exit mmap write alarm signal stderr stdout fwrite puts putchar perror sprintf strncpy strcpy nice getpid usleep fflush __isoc99_sscanf __isoc23_sscanf __isoc99_fscanf strtol strtoul __isoc23_strtoull __isoc23_strtoul fgets feof rand srand kill unlink abort setvbuf clock_gettime __isoc23_strtol __fprintf_chk __memcpy_chk __memmove_chk __memset_chk __printf_chk __snprintf_chk __stack_chk_fail".split())
print("\n".join(l.strip() for l in open(sys.argv[1]) if l.strip() and l.strip() not in libc))
P
  grep -Fxf $B/called.txt $B/undef2.txt > $B/undef_fn.txt || true
  grep -vFxf $B/called.txt $B/undef2.txt > $B/undef_data.txt || true
  python3 tools/gen_stubs2.py $MM $B/undef_fn.txt $B/auto_stubs$S2.c
  gcc -m32 -g -O1 -fno-pic -fno-pie -w -c $B/auto_stubs$S2.c -o $B/auto_stubs$S2.o
  WRAP="-Wl,--defsym=_message_data_staticSegmentRomStart=0x0BE00000 -Wl,--defsym=_staff_message_data_staticSegmentRomStart=0x0BE80000 -Wl,--defsym=_link_animetionSegmentRomStart=0x0BF00000 -Wl,--defsym=_message_0xFFFC=0x0BE3FFC0 -Wl,--defsym=_message_0xFFFD=0x0BE3FFD0 -Wl,--defsym=_ovl_Arrow_FireSegmentStart=0x0BE90000 -Wl,--defsym=_ovl_Arrow_FireSegmentEnd=0x0BE90100 -Wl,--defsym=gHiBuffer=0x0BEA0000 -Wl,--wrap=Item_Give -Wl,--wrap=Inventory_UpdateBottleItem -Wl,--wrap=Inventory_DeleteItem"
  gcc -m32 -no-pie -fsanitize=address $X $WRAP -o $B/fuzz2$S2 $OBJS $B/world$S2.o $B/game$S2.o $B/fuzz2$S2.o $B/ubsan_hooks$S2.o $B/auto_stubs$S2.o $S/assets.ld $S/objects.ld -lm
  echo "built $B/fuzz2$S2"
}
build_variant "" "$SAN"
if [ "$1" = cov ]; then build_variant _cov "-fsanitize=bounds-strict,shift,integer-divide-by-zero -fsanitize-coverage=trace-pc --coverage"; fi
