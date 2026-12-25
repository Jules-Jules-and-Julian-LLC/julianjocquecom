#!/bin/bash
# Builds the tatl-time-stop harness: the game's own Tatl zones (Elf_Msg, Elf_Msg3, Elf_Msg4 + Elf_Msg5), Tatl, Link, Epona, door, hookshot,
# actor, collision, clock and cutscene-manager code in a MADE-UP room.
# usage: ./build.sh [MM_DIR]   (needs gcc -m32 and python3; under a minute, 1 job; MM_DIR is only read)
# build.sh, glue.c, sim.c, sim.h and tools/ started as copies of ../harness-milk-bar-door.
set -e
export LC_ALL=C
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build; mkdir -p $B/stubinc $B/o
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -Dmalloc=game_malloc -Dfree=game_free -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$HERE -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
A=src/overlays/actors
REAL="$A/ovl_Elf_Msg/z_elf_msg.c $A/ovl_Elf_Msg3/z_elf_msg3.c $A/ovl_Elf_Msg4/z_elf_msg4.c $A/ovl_Elf_Msg5/z_elf_msg5.c $A/ovl_En_Elf/z_en_elf.c
 $A/ovl_En_Horse/z_en_horse.c $A/ovl_Arms_Hook/z_arms_hook.c src/overlays/actors/ovl_En_Door/z_en_door.c src/code/z_schedule.c src/code/z_kaleido_setup.c src/code/z_horse.c src/code/z_skin.c src/overlays/actors/ovl_player_actor/z_player.c src/code/z_eventmgr.c
 src/code/z_bgcheck.c src/code/z_actor.c src/code/z_lib.c src/code/sys_math.c src/code/sys_math3d.c src/code/sys_math_atan.c
 src/code/sys_matrix.c src/code/z_player_lib.c src/code/z_collision_check.c src/code/z_collision_btltbls.c src/code/z_skelanime.c
 src/code/z_bg_item.c src/code/z_bg_collect.c src/code/z_common_data.c src/code/z_olib.c src/code/listalloc.c
 src/code/z_inventory.c src/code/z_player_call.c src/code/z_skin_matrix.c src/code/object_table.c src/boot/libc64/math64.c
 src/boot/libc64/qrand.c src/libultra/gu/sins.c src/libultra/gu/coss.c src/libultra/gu/sinf.c src/libultra/gu/cosf.c"
[ -f $B/assets.c ] && [ $B/assets.c -nt $HERE/tools/gen_assets.py ] || { python3 $HERE/tools/gen_assets.py $MM $B; python3 $HERE/tools/gen_icon_headers.py $MM $B/stubinc; }
# the door schedules, compiled by the decompilation's own schedule compiler
D=src/overlays/actors/ovl_En_Door; mkdir -p $B/stubinc/$D $B/py
python3 -c "import colorama" 2>/dev/null || printf 'def init(*a, **k): pass\nclass _C:\n    def __getattr__(self, n): return ""\nFore = Style = Back = _C()\n' > $B/py/colorama.py
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=$B/py python3 $MM/tools/buildtools/schc.py -o $B/stubinc/$D/scheduleScripts.schl.inc $MM/$D/scheduleScripts.schl
# single functions from files that are too big to build whole: cut out of the source at build time, unchanged
fn() { awk -v s="$2" 'index($0, s) == 1 && !p {p=1} p{print} /^}/{if(p){exit}}' $MM/$1; }
{ echo '#include "global.h"'; echo 'u8 sEnvIsTimeStopped;'
  fn src/code/z_message.c "u8 Message_GetState("; fn src/code/z_message.c "bool Message_ShouldAdvance("; fn src/code/z_message.c "void Message_CloseTextbox("
  fn src/code/z_play.c "bool Play_InCsMode("; fn src/code/z_kankyo.c "void Environment_UpdateTime("
  fn src/code/z_parameter.c "s32 Health_ChangeBy("; sed -n '/sExtraItemBases\[\] = {/,/^};/p' $MM/src/code/z_parameter.c; fn src/code/z_parameter.c "u8 Item_CheckObtainabilityImpl("; fn src/code/z_parameter.c "u8 Item_CheckObtainability("
  for f in "s16 Play_CreateSubCamera(" "s16 Play_GetActiveCamId(" "s32 Play_ChangeCameraStatus(" "void Play_ClearCamera(" "Camera* Play_GetCamera(" "void Play_CopyCamera(" \
   "void Play_SetRespawnData(" "void Play_SetupRespawnPoint(" "void func_80169ECC(" "void func_80169EFC(" "void func_80169FDC("; do fn src/code/z_play.c "$f"; done
  sed -n '/^s16 sPlayerCsIdToCsCamId/,/^};/p' $MM/src/code/z_play.c; fn src/code/z_play.c "void Play_AssignPlayerCsIdsFromScene("; } > $B/extract.c
cd $MM
for f in $REAL; do
  o=$B/o/$(basename $f .c).o
  [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && continue
  for i in $(seq 1 30); do   # empty stand-ins for headers that only exist after ROM extraction
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; echo "stand-in header: $h"; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  $CC $DEF $INC -c $f -o $o
done
$CC $DEF $INC -c $B/assets.c -o $B/o/assets.o
$CC $DEF $INC -c $B/extract.c -o $B/o/extract.o
for f in glue sim tatl; do $CC $DEF $INC -c $HERE/$f.c -o $B/o/$f.o; done
OBJS=$(for f in $REAL; do echo $B/o/$(basename $f .c).o; done)
MINE="$B/o/assets.o $B/o/extract.o $B/o/glue.o $B/o/sim.o $B/o/tatl.o"
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $MINE
gcc -m32 -w -O1 -fno-pic -fno-pie -c $B/stubs.c -o $B/o/stubs.o
gcc -m32 -no-pie -o $B/tatl $OBJS $MINE $B/o/stubs.o $B/stubinc/assets.ld -lm
echo "built $B/tatl"
