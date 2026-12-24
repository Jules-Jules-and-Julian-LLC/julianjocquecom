#!/bin/bash
# Builds the c008-0 harness around the real decomp source (read-only). Usage: ./build.sh [MM_DIR]
# Needs gcc-multilib and python3. Output in build/ (git-ignored). At most 2 jobs.
set -e
export LC_ALL=C
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/build; mkdir -p $B/stubinc $B/o
CC="gcc -m32 -std=gnu99 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -fno-strict-aliasing -funsigned-char -fno-builtin -fno-pic -fno-pie -fcommon -fno-stack-protector -g -O1 -w"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h -include $B/limbs.h"
INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
REAL=$(cat $HERE/real_files.txt | grep -v '^#')
python3 $HERE/tools/gen_limbs.py $MM > $B/limbs.h
cd $MM
compile() { # file object extra-flags
  local f=$1 o=$2 i h; shift 2
  [ -f $o ] && [ $o -nt $f ] && [ $o -nt $HERE/build.sh ] && return 0
  local d=$B/decl_$(basename $o .o).h; : > $d
  for i in $(seq 1 80); do      # empty stand-ins for headers that only exist after ROM extraction
    h=$($CC $DEF $INC "$@" -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
  for i in 1 2 3 4 5 6; do      # asset symbols (textures, display lists) the empty headers would have declared
    $CC $DEF $INC "$@" -include $d -fsyntax-only -fmax-errors=0 $f 2>&1 | grep -oE "error: '[A-Za-z0-9_]+' undeclared" | sed -E "s/error: '(.*)' undeclared/\1/" | sort -u > $d.und || true
    [ -s $d.und ] || break
    sed -E 's/(.*)/extern unsigned char \1[];/' $d.und >> $d
  done
  $CC $DEF $INC "$@" -include $d -c $f -o $o
}
OBJS=""
for f in $REAL; do
  o=$B/o/$(basename $f .c).o; OBJS="$OBJS $o"
  compile $f $o & while [ $(jobs -r | wc -l) -ge 2 ]; do wait -n; done
done; wait
for f in $REAL; do [ -f $B/o/$(basename $f .c).o ] || { echo "FAILED to compile $f"; exit 1; }; done
[ $HERE/scenarios.inc -nt $B/o/harness.o ] && rm -f $B/o/harness.o
compile $HERE/harness.c $B/o/harness.o -I$HERE
python3 $HERE/tools/autostub.py $MM $B/stubs.c $OBJS $B/o/harness.o
gcc -m32 -w -O1 -fno-pic -fno-pie -fno-builtin -c $B/stubs.c -o $B/o/stubs.o
gcc -m32 -no-pie -o $B/c008 $OBJS $B/o/harness.o $B/o/stubs.o -lm
echo "built $B/c008"
