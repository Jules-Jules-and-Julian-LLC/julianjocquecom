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

for r in mupen64plus-core mupen64plus-rsp-hle mupen64plus-rom; do
  [ -d "$EXT/$r" ] || GIT_LFS_SKIP_SMUDGE=1 git clone --depth 1 "https://github.com/mupen64plus/$r" "$EXT/$r"
done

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
