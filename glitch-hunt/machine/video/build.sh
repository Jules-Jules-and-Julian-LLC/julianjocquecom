#!/usr/bin/env bash
# Build the filming variant of the emulator into its own directory; the normal build is only read.
#   ./build.sh
# Third-party code goes to $EXT/glitch-hunt-video-src (nothing upstream is copied into this repository).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
EXT="${EXT:-/home/user/ext}"
BASE="${GH_EMU_BASE:-$EXT/glitch-hunt-emu}"        # the normal build (../emu/build.sh)
OUT="${GH_VIDEO_LIBDIR:-$EXT/glitch-hunt-video}"
SRC="$EXT/glitch-hunt-video-src"
JOBS="${JOBS:-2}"
[ -f "$BASE/libmupen64plus.so.2" ] || "$HERE/../emu/build.sh"
mkdir -p "$SRC" "$OUT/obj"

fetch_at() {   # <owner/repository> <commit>; an existing checkout is left alone
  local d="$SRC/${1#*/}"
  [ -d "$d" ] && return 0
  git init -q "$d"
  git -C "$d" fetch -q --depth 1 "https://github.com/$1" "$2"
  git -C "$d" checkout -q FETCH_HEAD
}
fetch_at ata4/angrylion-rdp-plus           9c8b9ed3e7d7f00dff8bc872ccdd3fba1a3673fc     # RDP + video chip (MAME licence)
fetch_at mupen64plus/mupen64plus-rsp-cxd4  2a4a30094fdb9f593157cfec978c6560212752fd     # RSP interpreter (CC0)

API="$EXT/mupen64plus-core/src/api"
RDP="$SRC/angrylion-rdp-plus/src"
make -s -C "$SRC/mupen64plus-rsp-cxd4/projects/unix" -j"$JOBS" all APIDIR="$API" WARNFLAGS=-w
cp -f "$SRC/mupen64plus-rsp-cxd4/projects/unix/mupen64plus-rsp-cxd4-sse2.so" "$OUT/film-rsp-cxd4.so"

O="-O3 -msse4.1 -fPIC -fvisibility=hidden"
gcc $O -w -I"$RDP" -c "$RDP/core/n64video.c" -o "$OUT/obj/n64video.o" &
g++ $O -w -std=c++14 -I"$RDP" -c "$RDP/core/parallel.cpp" -o "$OUT/obj/parallel.o"
wait $!
gcc $O -Wall -Wextra -I"$RDP" -I"$API" -c "$HERE/m64filmvideo.c" -o "$OUT/obj/m64filmvideo.o"
# same file name as the plugin that draws nothing: emu.py then loads it when GH_EMU_LIBDIR=$OUT
g++ -shared -o "$OUT/libm64nullvideo.so" "$OUT"/obj/{m64filmvideo,n64video,parallel}.o -lpthread -ldl
# everything else is the very same machine code as in the normal build
for f in libmupen64plus.so.2 libm64host.so mupen64plus-rsp-hle.so mupen64plus.ini; do cp -f "$BASE/$f" "$OUT/"; done
echo "filming build ok -> $OUT"
