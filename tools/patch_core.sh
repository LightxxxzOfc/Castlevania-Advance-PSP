#!/bin/sh
set -e
C="${1:-core_gba}"
sed -i 's/\r$//' "$C"/*.c "$C"/*.h "$C"/mips/*.S "$C"/mips/*.h 2>/dev/null || true

# Garante que libretro.h esteja na raiz de core_gba
H=$(find "$C" -name "libretro.h" | head -n 1)
if [ -n "$H" ] && [ "$H" != "$C/libretro.h" ]; then
  cp "$H" "$C/libretro.h"
elif [ -z "$H" ]; then
  wget -qO "$C/libretro.h" https://githubusercontent.com
fi
test -f "$C/libretro.h"
