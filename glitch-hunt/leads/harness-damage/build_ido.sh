#!/bin/sh
# Optional: compile the bottle-content overlays with the decomp's own matching compiler (its Makefile downloads the same
# release into tools/). Gives the console's real instruction words; checked against the US symbol table by overlay_words.py.
set -e
cd "$(dirname "$0")"
MM=${MM:-/home/user/zeldaret/mm}; IDO=${IDO:-/home/user/ext/ido-recomp/7.1}
if [ ! -x $IDO/cc ]; then mkdir -p $IDO; curl -sSfL https://github.com/decompals/ido-static-recomp/releases/download/v1.2/ido-7.1-recomp-linux.tar.gz | tar -xz -C $IDO; fi
mkdir -p build/ido
for a in Obj_Aqua En_Elf En_Fish En_Mushi2 En_Ot En_Dnp En_Zoraegg En_Torch2 Eff_Change; do
  printf '#include "versions.h"\n#include "overlays/actors/ovl_%s/z_%s.c"\n' $a $(echo $a | tr A-Z a-z) > build/ido/$a.c
  $IDO/cc -c -G 0 -non_shared -Xcpluscomm -nostdinc -Wab,-r4300_mul -woff 624,649,838,712,516,513,596,564,594,807,609 -mips2 -O2 -g3 \
    -D_LANGUAGE_C -DF3DEX_GBI_2 -DF3DEX_GBI_PL -DGBI_DOWHILE -D_MIPS_SZLONG=32 -DMM_VERSION=N64_US \
    -Ibuild/stubinc -I$MM/include -I$MM/include/libc -I$MM/src -I$MM -o build/ido/$a.o build/ido/$a.c > build/ido/$a.log 2>&1
  rm build/ido/$a.c
done
python3 gen_ovl_bytes.py "$MM" > build/ovl_bytes.h
python3 overlay_words.py "$MM"
