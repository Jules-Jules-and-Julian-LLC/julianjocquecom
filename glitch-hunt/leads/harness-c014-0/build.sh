#!/bin/bash
# Builds the c014-0 harness: the game's real player, actor and collision code + a synthetic collision mesh.
# usage: ./build.sh [MM_DIR] [BUILD_DIR]   (needs gcc with -m32 support and python3; 1 core, about half a minute)
# SAN=1 ./build.sh ... adds AddressSanitizer.
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=${2:-$HERE/build}
mkdir -p "$B/stubinc"; B=$(cd "$B" && pwd)
# SSE maths so that floats are rounded to 32 bits after every operation, as on the console
CC="gcc -m32 -msse2 -mfpmath=sse -ffp-contract=off -malign-double -funsigned-char -fno-builtin -fno-strict-aliasing -fwrapv
 -std=gnu99 -g -O1 -w -fno-common -fno-omit-frame-pointer -fno-pic -fno-pie -fno-stack-protector"
[ -n "$SAN" ] && CC="$CC -fsanitize=address -fsanitize-recover=address"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US"
INC="-I$B/stubinc -Iinclude -Iinclude/libc -Isrc -I."
REAL="src/overlays/actors/ovl_player_actor/z_player.c src/code/z_player_lib.c src/code/z_actor.c src/code/z_bgcheck.c
 src/code/z_bg_collect.c src/code/sys_math3d.c src/code/sys_math_atan.c src/code/z_lib.c
 src/code/z_skin_matrix.c src/boot/libc64/math64.c src/libultra/gu/sins.c src/libultra/gu/coss.c
 src/libultra/gu/sinf.c src/libultra/gu/cosf.c src/boot/libc64/qrand.c src/code/sys_math.c"
cd "$MM"
# 1. declaration-only headers for assets that need the ROM
gcc -m32 $DEF $INC -MM -MG $REAL | tr ' \\' '\n\n' | grep '\.h$' | sort -u | while read h; do [ -f "$h" ] || echo "$h"; done \
  | grep -v "^$B" > "$B/missing.txt" || true
[ -s "$B/missing.txt" ] && python3 "$HERE/tools/gen_headers.py" "$MM" "$B/stubinc" $(cat "$B/missing.txt")
# 2. the real game files, unmodified
OBJS=""
for f in $REAL; do o=$B/$(basename $f .c).o; $CC $DEF $INC -c $f -o $o; OBJS="$OBJS $o"; done
# 3. glue, stand-ins, link
$CC $DEF $INC -c "$HERE/harness.c" -o "$B/harness.o"
python3 "$HERE/tools/autostub.py" "$MM" "$B/stubs.c" $OBJS "$B/harness.o"
gcc -m32 -w -g -O1 -fno-pic -fno-pie -fno-builtin -c "$B/stubs.c" -o "$B/stubs.o"
gcc -m32 -no-pie ${SAN:+-fsanitize=address} $OBJS "$B/harness.o" "$B/stubs.o" -lm -o "$B/c014"
echo "built $B/c014"
