#!/bin/bash
# The whole trick with the real Link. Needs build.sh here (asset headers, instruction words) and ../../machine/sandbox/build.sh (Link's objects). Nothing there is modified.
set -e
cd "$(dirname "$0")"; H=$PWD; MM=${MM:-/home/user/zeldaret/mm}; S=$(cd ../../machine/sandbox && pwd); X=$H/build/x; mkdir -p $X/stubinc
[ -f $S/build/o/z_player.o ] || { echo "run $S/build.sh first"; exit 1; }; [ -f build/ovl_bytes.h ] || { echo "run build.sh first"; exit 1; }
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w -D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -Dmalloc=game_malloc -Dfree=game_free -include $MM/include/versions.h -I$H/build/stubinc -I$S/build/stubinc -I$S/build -I$S/harness -I$H -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
O=
for f in src/boot/libc64/__osMalloc.c src/code/z_malloc.c src/overlays/actors/ovl_{En_M_Thunder/z_en_m_thunder,Obj_Aqua/z_obj_aqua,En_Arrow/z_en_arrow,En_Fish/z_en_fish,Obj_Hugebombiwa/z_obj_hugebombiwa,Obj_Syokudai/z_obj_syokudai,Bg_Dblue_Waterfall/z_bg_dblue_waterfall,En_Mushi2/z_en_mushi2,En_Knight/z_en_knight}.c; do
  o=$X/$(basename $f .c).o; [ $o -nt $H/build_full.sh ] || (cd $MM && $CC -c $f -o $o); O="$O $o"; done
# the knight's hit-sphere table is file-local in the game; make the name visible
objcopy --globalize-symbol=sBodyColliderJntSphInit $X/z_en_knight.o
$CC -c full_run.c -o $X/full_run.o
# the sandbox's simple allocator and stubs step aside for the game's real heap and mine
objcopy --weaken-symbol=ZeldaArena_Malloc --weaken-symbol=ZeldaArena_MallocR --weaken-symbol=ZeldaArena_Free --weaken-symbol=Overlay_Load --weaken-symbol=CutsceneManager_IsNext $S/build/o/glue.o $X/glue.o
objcopy --weaken-symbol=gameplay_keep_Skel_014560 --weaken-symbol=gameplay_keep_Anim_0128BC --weaken-symbol=gameplay_keep_Anim_012860 $S/build/o/assets.o $X/assets.o
cp $S/build/stubinc/assets.ld $X/stubinc/
L="$O $X/full_run.o $X/glue.o $X/assets.o $(ls $S/build/o/*.o | grep -vE '/(validate|lead|thinwall|search|t[0-9]*|glue|assets|stubs)\.o$')"
python3 $S/tools/autostub.py $MM $X/stubs.c $L; gcc -m32 -w -O1 -fno-pic -fno-pie -c $X/stubs.c -o $X/stubs.o
gcc -m32 -no-pie -rdynamic -o build/full_run $L $X/stubs.o $X/stubinc/assets.ld -lm -ldl; echo "built build/full_run"
