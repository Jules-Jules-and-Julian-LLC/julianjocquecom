#!/bin/bash
# Builds the c014-0 harness around the real decomp source (read-only). Usage: ./build.sh [MM_DIR] [BUILD_DIR]
# Output: BUILD_DIR/c014 (default build/ next to this script, git-ignored). 1 core, about 20 seconds.
set -e
MM=${1:-/home/user/zeldaret/mm}
HERE=$(cd "$(dirname "$0")" && pwd)
B=${2:-$HERE/build}; mkdir -p $B/stubinc
CC="gcc -m32 -malign-double -funsigned-char -fno-builtin -std=gnu99 -g -O1 -w -fno-common -fno-omit-frame-pointer"
SAN="-fsanitize=address -fsanitize-recover=address"
DEF="-D_LANGUAGE_C -DNON_MATCHING -DF3DEX_GBI_2 -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US -include $MM/include/versions.h"
INC="-I$B/stubinc -I$B -I$MM/include -I$MM/include/libc -I$MM/src -I$MM"
REAL="src/code/z_bgcheck.c src/code/sys_math3d.c src/code/z_lib.c src/code/sys_math_atan.c src/code/z_bg_collect.c src/libultra/gu/sins.c src/libultra/gu/coss.c"
cd $MM
# 1. empty stand-ins for headers that only exist after ROM extraction (message text, asset headers)
for f in $REAL; do
  for i in $(seq 1 60); do
    h=$($CC $DEF $INC -fsyntax-only $f 2>&1 | grep "fatal error" | head -1 | sed -E 's/.*fatal error: ([^:]+): No such file.*/\1/')
    [ -z "$h" ] && break; mkdir -p $B/stubinc/$(dirname $h); : > $B/stubinc/$h
  done
done
# 2. the real game files, compiled unmodified
OBJS=""
for f in $REAL; do
  o=$B/$(basename $f .c).o; $CC $SAN $DEF $INC -c $f -o $o; OBJS="$OBJS $o"
done
# 3. cut the real functions out of z_actor.c (unchanged lines) into build/actor_real.inc
python3 - "$MM/src/code/z_actor.c" > $B/actor_real.inc <<'EOF'
import re, sys
src = open(sys.argv[1]).read().split('\n')
want = ['Actor_SetMovementScale', 'Actor_UpdatePos', 'Actor_UpdateVelocityWithGravity',
        'func_800B761C', 'func_800B7678', 'Actor_UpdateBgCheckInfo']
for name in want:
    start = next(i for i, l in enumerate(src) if re.match(r'^[A-Za-z_0-9\* ]+\b%s\(' % name, l) and not l.rstrip().endswith(';'))
    end = next(i for i in range(start, len(src)) if src[i] == '}')
    print('/* src/code/z_actor.c:%d-%d */' % (start + 1, end + 1))
    print('#line %d "src/code/z_actor.c"' % (start + 1))
    print('\n'.join(src[start:end + 1]))
EOF
$CC $SAN $DEF $INC -c $HERE/harness.c -o $B/harness.o
# 4. stand-ins for everything else the real objects name but this harness never needs
nm $OBJS $B/harness.o | awk '$1=="U"{print $2}' | sort -u > $B/und.txt
nm $OBJS $B/harness.o | awk 'NF==3 && $2 ~ /[TDBRCVW]/{print $3}' | sort -u > $B/def.txt
comm -23 $B/und.txt $B/def.txt | grep -vE '^(__asan|__ubsan|__stack|_GLOBAL|__x86|printf|puts|sprintf|sqrtf|sqrt|floor|calloc|malloc|free|memset|memcpy|nearbyint|bcopy|bzero|exit|abort|putchar)' > $B/need.txt || true
python3 - "$MM" $B/need.txt > $B/stubs.c <<'EOF'
import re, sys
mm, need = sys.argv[1], [l.strip() for l in open(sys.argv[2]) if l.strip()]
funcs = set()
for line in open(mm + '/tools/disasm/n64-us/functions.txt'):
    m = re.match(r'(\w+) = ', line)
    if m: funcs.add(m.group(1))
print('/* generated: stand-ins for game symbols that are NOT part of the harness. A call aborts the run. */')
print('#include <stdio.h>\n#include <stdlib.h>')
for s in need:
    if s in funcs:
        print('void %s() { fprintf(stderr, "UNEXPECTED call into stand-in %s\\n"); abort(); }' % (s, s))
    else:
        print('char %s[4096] __attribute__((aligned(16)));' % s)
EOF
gcc -m32 -w -c $B/stubs.c -o $B/stubs.o
$CC $SAN $OBJS $B/harness.o $B/stubs.o -lm -o $B/c014
echo "built $B/c014 ; stand-ins: $(wc -l < $B/need.txt) ($(tr '\n' ' ' < $B/need.txt))"
