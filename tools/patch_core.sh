#!/bin/sh
set -e
C="${1:-core_gba}"
sed -i 's/\r$//' "$C"/*.c "$C"/*.h "$C"/mips/*.S "$C"/mips/*.h 2>/dev/null || true

H=$(find "$C" -name "libretro.h" | head -n 1)
if [ -n "$H" ] && [ "$H" != "$C/libretro.h" ]; then
  cp "$H" "$C/libretro.h"
elif [ -z "$H" ]; then
  wget -qO "$C/libretro.h" https://githubusercontent.com
fi

# Impede fallback para x86_emit.h no cpu_threaded.c
sed -i 's|#include "x86/x86_emit.h"|#include "mips/mips_emit.h"|g' "$C/cpu_threaded.c"
grep -n -C 5 "mips_emit" "$C/common.h" "$C/cpu_threaded.c" | head -n 40 || true
