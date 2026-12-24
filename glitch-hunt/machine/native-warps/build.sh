#!/bin/bash
# Builds the native harnesses around the real decomp source (read-only). Usage: ./build.sh [MM_DIR]
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build; mkdir -p $B/stubinc
CC="gcc -m32 -malign-double -funsigned-char -fno-builtin -std=gnu99 -g -O1 -w -fno-common -fno-omit-frame-pointer"
SAN="-fsanitize=address,undefined -fsanitize-recover=address,undefined -fsanitize-address-use-after-scope"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE/harness -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
cd $MM   # so sanitizer reports print paths relative to the decomp root (src/code/...:line)
# 1. empty stand-ins for asset headers that only exist after ROM extraction
mkdir -p $B/stubinc/assets/text $B/stubinc/text
for h in assets/text/message_data.h text/message_data.h assets/text/message_data_staff.h text/message_data_staff.h; do : > $B/stubinc/$h; done
for f in src/code/z_scene_table.c src/code/z_sram_NES.c src/code/z_common_data.c src/code/z_inventory.c; do
  for i in $(seq 1 60); do
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
done
# 2. asset symbols (textures) named by z_inventory.c: declare them; autostub gives them storage
: > $B/asset_decls.h
for i in 1 2 3 4 5 6; do
  $CC $DEF $INC -include $B/asset_decls.h -fsyntax-only -fmax-errors=0 src/code/z_inventory.c 2>&1 | grep -oE "error: '[A-Za-z0-9_]+' undeclared" | sed -E "s/error: '(.*)' undeclared/\1/" | sort -u > $B/undecl.txt || true
  [ -s $B/undecl.txt ] || break
  sed -E 's/(.*)/extern unsigned char \1[];/' $B/undecl.txt >> $B/asset_decls.h
done
python3 $HERE/tools/console_model.py --mm $MM --out $B > $B/console_model.log
# 3. harness A
$CC $SAN $DEF $INC -c $HERE/harness/a_entrance.c -o $B/a_entrance.o
python3 $HERE/tools/autostub.py $MM $B/a_stubs.c $B/a_entrance.o
gcc -m32 -w -c $B/a_stubs.c -o $B/a_stubs.o
$CC $SAN $B/a_entrance.o $B/a_stubs.o -o $B/a_entrance
$CC $SAN $DEF $INC -c $HERE/harness/a_probe.c -o $B/a_probe.o
$CC $SAN $B/a_probe.o $B/a_stubs.o -o $B/a_probe
echo "built A"
# 4. harness B
if [ -f $HERE/harness/b_sram.c ]; then
  $CC $SAN $DEF $INC -include $HERE/harness/prelude.h -c src/code/z_sram_NES.c -o $B/z_sram_NES.o
  $CC $SAN $DEF $INC -include $HERE/harness/prelude.h -c src/code/z_common_data.c -o $B/z_common_data.o
  $CC $SAN $DEF $INC -include $HERE/harness/prelude.h -include $B/asset_decls.h -c src/code/z_inventory.c -o $B/z_inventory.o
  $CC $SAN $DEF $INC -include $HERE/harness/prelude.h -c $HERE/harness/b_sram.c -o $B/b_sram.o
  python3 $HERE/tools/autostub.py $MM $B/b_stubs.c $B/z_sram_NES.o $B/z_common_data.o $B/z_inventory.o $B/b_sram.o
  gcc -m32 -w -c $B/b_stubs.c -o $B/b_stubs.o
  $CC $SAN $B/z_sram_NES.o $B/z_common_data.o $B/z_inventory.o $B/b_sram.o $B/b_stubs.o -o $B/b_sram
  echo "built B"
fi
# 5. harness A2: entrance part of the real Play_Init, cut out of z_play.c at build time
if [ -f $HERE/harness/a_playinit.c ]; then
  python3 $HERE/tools/extract.py src/code/z_play.c 'if \(\(gSaveContext\.respawnFlag == -4\)' '^    }$' '^void Play_Init\(' > $B/play_init_a0.inc
  python3 $HERE/tools/extract.py src/code/z_play.c 'if \(\(gSaveContext\.nextCutsceneIndex == 0xFFEF\)' '^    }$' '^void Play_Init\(' > $B/play_init_a1.inc
  python3 $HERE/tools/extract.py src/code/z_play.c 'if \(gSaveContext\.save\.entrance == -1\)' '^    }$' '^void Play_Init\(' > $B/play_init_a2.inc
  cat $B/play_init_a0.inc $B/play_init_a2.inc $B/play_init_a1.inc > $B/play_init_a.inc
  python3 $HERE/tools/extract.py src/code/z_play.c 'if \(gSaveContext\.nextCutsceneIndex != 0xFFEF\)' 'Entrance_GetSpawnNum\(\(\(void\)0, gSaveContext\.save\.entrance\)' '^void Play_Init\(' > $B/play_init_b.inc
  python3 $HERE/tools/extract.py src/code/z_scene.c '^u16 Entrance_Create\(' '^}$' > $B/entrance_create.inc
  $CC $SAN $DEF $INC -include $HERE/harness/prelude.h -c $HERE/harness/a_playinit.c -o $B/a_playinit.o
  python3 $HERE/tools/autostub.py $MM $B/a2_stubs.c $B/a_playinit.o $B/z_common_data.o $B/z_inventory.o
  gcc -m32 -w -c $B/a2_stubs.c -o $B/a2_stubs.o
  $CC $SAN $B/a_playinit.o $B/z_common_data.o $B/z_inventory.o $B/a2_stubs.o -o $B/a_playinit
  echo "built A2"
fi
