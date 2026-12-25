#!/bin/bash
# Real Link + real Igos guards + real cursed man. Needs ../../machine/sandbox/build.sh to have been run once (it is only read here).
# A few seconds on one core.   usage: ./build.sh
set -e
cd "$(dirname "$0")"; H=$PWD; MM=${MM:-/home/user/zeldaret/mm}; S=$(cd ../../machine/sandbox && pwd); X=$H/build; mkdir -p $X/stubinc
[ -f $S/build/o/z_player.o ] || { echo "run $S/build.sh first"; exit 1; }
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w -D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -Dmalloc=game_malloc -Dfree=game_free -include $MM/include/versions.h -I$X/stubinc -I$S/build/stubinc -I$S/build -I$S/harness -I$H -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
O=
for f in src/overlays/actors/ovl_{En_Knight/z_en_knight,En_Ssh/z_en_ssh,En_Arrow/z_en_arrow,En_M_Fire1/z_en_m_fire1,En_M_Thunder/z_en_m_thunder}.c; do
  o=$X/$(basename $f .c).o; O="$O $o"; [ $o -nt $H/build.sh ] && continue
  for i in $(seq 1 20); do   # empty stand-ins for headers that only exist after the game file is unpacked
    h=$(cd $MM && $CC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; mkdir -p $X/stubinc/$(dirname $h); : > $X/stubinc/$h; done
  (cd $MM && $CC -c $f -o $o); done
python3 tools_assets.py $MM $X/knight_assets.c; $CC -c $X/knight_assets.c -o $X/knight_assets.o
$CC -c rig.c -o $X/rig.o
objcopy --weaken-symbol=Overlay_Load --weaken-symbol=CutsceneManager_IsNext $S/build/o/glue.o $X/glue.o
objcopy --weaken-symbol=gameplay_keep_Skel_014560 --weaken-symbol=gameplay_keep_Anim_0128BC --weaken-symbol=gameplay_keep_Anim_012860 $S/build/o/assets.o $X/assets.o
cp $S/build/stubinc/assets.ld $X/stubinc/
L="$O $X/rig.o $X/knight_assets.o $X/glue.o $X/assets.o $(ls $S/build/o/*.o | grep -vE '/(validate|lead|thinwall|search|t[0-9]*|glue|assets|stubs)\.o$')"
python3 $S/tools/autostub.py $MM $X/stubs.c $L; gcc -m32 -w -O1 -fno-pic -fno-pie -c $X/stubs.c -o $X/stubs.o
gcc -m32 -no-pie -rdynamic -o $X/rig $L $X/stubs.o $X/stubinc/assets.ld -lm -ldl; echo "built build/rig"
