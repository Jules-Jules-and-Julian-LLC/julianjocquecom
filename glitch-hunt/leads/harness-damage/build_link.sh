#!/bin/sh
# Link's side of the timing. Links my driver with the objects built by ../../machine/sandbox/build.sh (not modified).
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}; S=$(cd ../../machine/sandbox && pwd); [ -f $S/build/o/z_player.o ] || { echo "run $S/build.sh first"; exit 1; }
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w $DEF \
  -I$S/build/stubinc -I$S/build -I$S/harness -I$MM/include -I$MM/include/libc -I$MM/src -I$MM -c link_timing.c -o build/link_timing.o
O=$(ls $S/build/o/*.o | grep -vE '/(validate|lead|thinwall|search|t[0-9]*)\.o$')
gcc -m32 -no-pie -rdynamic -o build/link_timing build/link_timing.o $O $S/build/stubinc/assets.ld -lm -ldl
