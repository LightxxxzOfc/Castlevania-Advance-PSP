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

sed -i 's|#include "x86/x86_emit.h"|#include "mips/mips_emit.h"|g' "$C/cpu_threaded.c"

# Reduz buffers estaticos de ROM/translation cache do gpSP de 32MB para caber com folga na RAM do PSP
sed -i 's/ROM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/ROM_TRANSLATION_CACHE_SIZE (1024 * 1024 * 2)/g' "$C"/*.h "$C"/*.c 2>/dev/null || true
sed -i 's/RAM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/RAM_TRANSLATION_CACHE_SIZE (1024 * 512)/g' "$C"/*.h "$C"/*.c 2>/dev/null || true
sed -i 's/BIOS_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/BIOS_TRANSLATION_CACHE_SIZE (1024 * 128)/g' "$C"/*.h "$C"/*.c 2>/dev/null || true
sed -i 's/gamepak_rom\[0x2000000\]/gamepak_rom[0x1000000]/g; s/0x2000000/0x1000000/g' "$C"/*.c "$C"/*.h "$C"/libretro/*.c 2>/dev/null || true
