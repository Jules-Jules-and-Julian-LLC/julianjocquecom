#!/usr/bin/env bash
# Build everything the emulator fleet needs, from source, headless.
#   ./build.sh            clone (if missing), patch, build, link the host library
# Third-party code lives in $EXT (default /home/user/ext), build products in $EXT/glitch-hunt-emu.
# Uses at most 2 cores.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
EXT="${EXT:-/home/user/ext}"
OUT="${GH_EMU_LIBDIR:-$EXT/glitch-hunt-emu}"
JOBS="${JOBS:-2}"
mkdir -p "$EXT" "$OUT"

# upstream sources, pinned to the commits everything in results/ was measured with (GPL-2.0-or-later)
fetch_at() {   # <repository> <commit>; an existing checkout is left alone
  [ -d "$EXT/$1" ] && return 0
  git init -q "$EXT/$1"
  git -C "$EXT/$1" fetch -q --depth 1 "https://github.com/mupen64plus/$1" "$2"
  git -C "$EXT/$1" checkout -q FETCH_HEAD
}
fetch_at mupen64plus-core    eb403312affbf1e17ad3338367e9a998b2dc90a0
fetch_at mupen64plus-rsp-hle ca44fa35480c337c3c927bfb6fe39c0748180a8e
fetch_at mupen64plus-rom     abd5b15498eb86101c2a56eb49460a264365b3ba

# needs: gcc make nasm pkg-config libsdl2-dev libpng-dev zlib1g-dev (apt-get install -y libsdl2-dev)
python3 "$HERE/patches/apply_patches.py" "$EXT/mupen64plus-core" "$EXT/mupen64plus-rsp-hle"

# core: no on-screen display, no Vulkan, x86-64 "new dynarec" compiled in (interpreters stay selectable)
make -C "$EXT/mupen64plus-core/projects/unix" -j"$JOBS" all OSD=0 NEW_DYNAREC=1 VULKAN=0
make -C "$EXT/mupen64plus-rsp-hle/projects/unix" -j"$JOBS" all APIDIR="$EXT/mupen64plus-core/src/api"

gcc -O2 -fPIC -shared -fvisibility=hidden -Wall -Wextra -o "$OUT/libm64host.so" "$HERE/host/m64host.c" -lpthread -ldl
gcc -O2 -fPIC -shared -fvisibility=hidden -Wall -Wextra -I"$EXT/mupen64plus-core/src/api" \
    -o "$OUT/libm64nullvideo.so" "$HERE/host/m64nullvideo.c"
cp -f "$EXT/mupen64plus-core/projects/unix/libmupen64plus.so.2.0.0" "$OUT/libmupen64plus.so.2"
cp -f "$EXT/mupen64plus-rsp-hle/projects/unix/mupen64plus-rsp-hle.so" "$OUT/"
cp -f "$EXT/mupen64plus-core/data/mupen64plus.ini" "$OUT/"
# the project's own bare-metal plumbing ROM (optional: needs gcc-mips-linux-gnu)
if command -v mips-linux-gnu-gcc >/dev/null; then python3 "$HERE/testrom/mkrom.py" "$OUT/ghtest.z64" 2>&1 | grep -v "warning\|volatile\|\^~\|In function"; else
  echo "mips-linux-gnu-gcc not installed: skipping ghtest.z64 (apt-get install -y gcc-mips-linux-gnu)"; fi
( cd "$EXT/mupen64plus-core" && git rev-parse HEAD ) > "$OUT/core.commit"
( cd "$EXT/mupen64plus-rsp-hle" && git rev-parse HEAD ) > "$OUT/rsp-hle.commit"
ls -la "$OUT"
echo "build ok -> $OUT"
