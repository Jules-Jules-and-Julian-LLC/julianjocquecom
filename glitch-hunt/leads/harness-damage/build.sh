#!/bin/sh
# Build the damage-overwrite harness: the game's real C, compiled as BIG-ENDIAN 32-bit MIPS (same byte order and
# struct layout as the console) and run under qemu-mips. No ROM and no game data are used.
# needs: gcc-mips-linux-gnu, qemu-user, python3
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}
B=build
mkdir -p $B/stubinc/text
[ -d $B/stubinc/assets ] || python3 gen_headers.py "$MM" $B/stubinc
for h in message_data message_data_staff; do echo "/* empty stand-in: message text needs the ROM */" > $B/stubinc/text/$h.h; done
mkdir -p $B/stubinc/assets/overlays/ovl_Oceff_Wipe5
echo 'Vtx gOceff5Vtx[22]; Gfx gOceff5DL[8]; AnimatedMaterial gOceff5TexAnim[1];' > $B/stubinc/assets/overlays/ovl_Oceff_Wipe5/ovl_Oceff_Wipe5.c
CC="mips-linux-gnu-gcc -EB -mabi=32 -march=mips32r2 -mno-abicalls -fno-pic -G0 -funsigned-char -fno-builtin -fno-stack-protector -fno-strict-aliasing -fwrapv -fno-common -fno-inline -std=gnu99 -g -O1 -w"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
INC="-I$B/stubinc -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
A=src/overlays/actors
SRC="src/boot/libc64/__osMalloc.c src/code/z_malloc.c src/code/z_collision_check.c src/code/z_actor.c src/code/z_lib.c
 src/code/sys_math3d.c src/code/sys_matrix.c src/code/z_skelanime.c src/code/z_player_lib.c
 $A/ovl_En_M_Thunder/z_en_m_thunder.c $A/ovl_Obj_Aqua/z_obj_aqua.c $A/ovl_En_Elf/z_en_elf.c $A/ovl_En_Boom/z_en_boom.c
 $A/ovl_En_Arrow/z_en_arrow.c $A/ovl_En_Fish/z_en_fish.c $A/ovl_En_Mushi2/z_en_mushi2.c $A/ovl_En_Ot/z_en_ot.c
 $A/ovl_En_Dnp/z_en_dnp.c $A/ovl_En_Zoraegg/z_en_zoraegg.c $A/ovl_En_Torch2/z_en_torch2.c $A/ovl_Eff_Change/z_eff_change.c
 $A/ovl_Obj_Hugebombiwa/z_obj_hugebombiwa.c $A/ovl_Obj_Hamishi/z_obj_hamishi.c $A/ovl_Obj_Bombiwa/z_obj_bombiwa.c
 $A/ovl_Obj_Snowball/z_obj_snowball.c $A/ovl_Boss_Hakugin/z_boss_hakugin.c $A/ovl_Boss_03/z_boss_03.c
 $A/ovl_En_Knight/z_en_knight.c $A/ovl_Bg_Dblue_Waterfall/z_bg_dblue_waterfall.c $A/ovl_Obj_Syokudai/z_obj_syokudai.c
 $A/ovl_Oceff_Wipe5/z_oceff_wipe5.c"
OBJS=""
for s in $SRC; do
  o=$B/$(basename $s .c).o; OBJS="$OBJS $o"
  [ $o -nt $MM/$s ] && [ $o -nt build.sh ] || $CC $DEF $INC -c $MM/$s -o $o
done
# file-static functions/data the harness calls directly keep their real code; only their visibility changes
OC=mips-linux-gnu-objcopy
$OC --redefine-sym sJntSphInit=Goht_sJntSphInit --globalize-symbol=Goht_sJntSphInit --redefine-sym sDamageTable=Goht_sDamageTable --globalize-symbol=Goht_sDamageTable $B/z_boss_hakugin.o $B/g_goht.o
$OC --redefine-sym sBodyJntSphInit=Gyorg_sBodyJntSphInit --globalize-symbol=Gyorg_sBodyJntSphInit --redefine-sym sHeadJntSphInit=Gyorg_sHeadJntSphInit --globalize-symbol=Gyorg_sHeadJntSphInit $B/z_boss_03.o $B/g_gyorg.o
$OC --globalize-symbol=sBodyColliderJntSphInit $B/z_en_knight.o $B/g_knight.o
OBJS=$(echo $OBJS | sed "s#$B/z_boss_hakugin.o#$B/g_goht.o#; s#$B/z_boss_03.o#$B/g_gyorg.o#; s#$B/z_en_knight.o#$B/g_knight.o#")
./build_ido.sh > $B/overlay_words.txt
$CC $DEF $INC -c harness.c -o $B/harness.o
# everything still undefined becomes a stand-in: functions return 0, data is zero-filled. List: build/standins.txt
mips-linux-gnu-ld -r -o $B/all.o $B/harness.o $OBJS -z muldefs
mips-linux-gnu-nm -u $B/all.o | awk '{print $2}' | grep -vE '^(__gnu_local_gp|_gp_disp|printf|exit|memset|memcpy|memmove|strtol|atoi|sinf|cosf|sqrtf|sin|cos|atan2f|fflush|stdout|setvbuf|strcmp|strlen|memcmp|sprintf|strcpy|floorf|fabsf|atan2|signal|__sigsetjmp|siglongjmp)$' > $B/standins.txt
{
  echo '.set noreorder'; echo '.text'; echo 'standin_ret0: move $2,$0'; echo ' mtc1 $0,$f0'; echo ' jr $31'; echo ' move $3,$0'
  grep -vE '^(g[A-Z]|object_|_ovl_|_link_|gameplay_|ovl_|s[A-Z]|D_|k[A-Z])' $B/standins.txt | sed 's/.*/.globl &\n.set &, standin_ret0/'
  echo '.data'; echo '.balign 16'; echo 'standin_zero: .space 4096'
  grep -E '^(g[A-Z]|object_|_ovl_|_link_|gameplay_|ovl_|s[A-Z]|D_|k[A-Z])' $B/standins.txt | sed 's/.*/.globl &\n&: .half 20,0\n .word standin_zero,standin_zero,0\n .space 1008/'
} > $B/standins.s
mips-linux-gnu-as -EB -mabi=32 -mips32r2 $B/standins.s -o $B/standins.o
mips-linux-gnu-gcc -EB -mabi=32 -static -no-pie -Wl,-z,muldefs -Wl,--no-warn-mismatch -o $B/harness $B/all.o $B/standins.o -lm
echo "built $B/harness ($(wc -l < $B/standins.txt) stand-in symbols, listed in $B/standins.txt)"
