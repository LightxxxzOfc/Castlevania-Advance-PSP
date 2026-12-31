#!/bin/sh
set -e
C="${1:-core_gba}"
find "$C" -type f \( -name "*.c" -o -name "*.h" -o -name "*.S" \) -exec sed -i 's/\r$//' {} + 2>/dev/null || true

# Garante libretro.h na raiz do core
H=$(find "$C" -name "libretro.h" | head -n 1)
if [ -n "$H" ] && [ "$H" != "$C/libretro.h" ]; then
  cp "$H" "$C/libretro.h"
fi

# Ajusta includes do MIPS Dynarec caso necessário
if [ -f "$C/cpu_threaded.c" ]; then
  sed -i 's|#include "x86/x86_emit.h"|#include "mips/mips_emit.h"|g' "$C/cpu_threaded.c"
fi

# Corrige labels locais com zero a esquerda (01f, 01b, 01:) rejeitados pelo binutils moderno
find "$C" -type f -name "*.S" -exec sed -i -E \
  -e 's/\b0([1-9])([fb])\b/\1\2/g' \
  -e 's/^([[:space:]]*)0([1-9]):/\1\2:/g' {} + 2>/dev/null || true

# Corrige struct antiga pspTime -> ScePspDateTime do PSPSDK moderno
if [ -f "$C/memory.c" ]; then
  sed -i \
    -e 's/\bpspTime\b/ScePspDateTime/g' \
    -e 's/current_time\.minutes/current_time.minute/g' \
    -e 's/current_time\.seconds/current_time.second/g' "$C/memory.c"
fi

# Reduz caches estáticos gigantes para caber com folga na RAM do PSP (64MB)
find "$C" -type f \( -name "*.h" -o -name "*.c" \) -exec sed -i \
  -e 's/ROM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/ROM_TRANSLATION_CACHE_SIZE (1024 * 1024 * 2)/g' \
  -e 's/RAM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/RAM_TRANSLATION_CACHE_SIZE (1024 * 512)/g' \
  -e 's/BIOS_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/BIOS_TRANSLATION_CACHE_SIZE (1024 * 128)/g' {} + 2>/dev/null || true

# Descobre o Makefile correto do TempGBA-libretro
MK="Makefile"
if [ -f "$C/Makefile.libretro" ]; then
  MK="Makefile.libretro"
fi

# Injeta flags de compatibilidade com GCC 14 no Makefile do core
sed -i 's/CFLAGS *+=/CFLAGS += -fcommon -D_GNU_SOURCE -Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-int-conversion /g' "$C/$MK"

make -C "$C" -f "$MK" platform=psp1 clean || true
make -C "$C" -f "$MK" platform=psp1 -j$(nproc) STATIC_LINKING=1
