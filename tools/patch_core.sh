#!/bin/sh
set -e
C="${1:-core_gba}"
find "$C" -type f \( -name "*.c" -o -name "*.h" -o -name "*.S" \) -exec sed -i 's/\r$//' {} + 2>/dev/null || true

H=$(find "$C" -name "libretro.h" | head -n 1)
if [ -n "$H" ] && [ "$H" != "$C/libretro.h" ]; then
  cp "$H" "$C/libretro.h"
fi

sed -i 's/perf_cb\.perf_log();/if (perf_cb.perf_log) perf_cb.perf_log();/g' "$C/libretro.c"

if [ ! -f "$C/bios_data.S" ]; then
  wget -qO "$C/bios_data.S" https://githubusercontent.com || true
fi

python3 - << 'PY'
p = "core_gba/libretro.c"
s = open(p).read()
old = """   if (load_bios(filename_bios) < 0)
   {
     error_msg("Could not load BIOS image file.\\n");
     return false;
   }"""
new = """   if (load_bios(filename_bios) < 0)
   {
     extern u8 open_gba_bios_rom[1024 * 16];
     memcpy(bios_rom, open_gba_bios_rom, 1024 * 16);
     bios_read_protect = 0xe129f000;
   }"""
if old in s:
    open(p, "w").write(s.replace(old, new, 1))
PY

if [ -f "$C/bios_data.S" ] && ! grep -q "bios_data.o" "$C/Makefile"; then
  sed -i 's/mips_stub.o/mips_stub.o bios_data.o/g' "$C/Makefile"
fi

find "$C" -type f -name "*.S" -exec sed -i -E \
  -e 's/\b0([1-9])([fb])\b/\1\2/g' \
  -e 's/^([[:space:]]*)0([1-9]):/\1\2:/g' {} + 2>/dev/null || true

if [ -f "$C/memory.c" ]; then
  sed -i \
    -e 's/\bpspTime\b/ScePspDateTime/g' \
    -e 's/current_time\.minutes/current_time.minute/g' \
    -e 's/current_time\.seconds/current_time.second/g' "$C/memory.c"
fi

find "$C" -type f \( -name "*.h" -o -name "*.c" \) -exec sed -i \
  -e 's/ROM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/ROM_TRANSLATION_CACHE_SIZE (1024 * 1024 * 2)/g' \
  -e 's/RAM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/RAM_TRANSLATION_CACHE_SIZE (1024 * 512)/g' \
  -e 's/BIOS_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/BIOS_TRANSLATION_CACHE_SIZE (1024 * 128)/g' {} + 2>/dev/null || true

sed -i 's/CFLAGS *+=/CFLAGS += -fcommon -D_GNU_SOURCE -Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-int-conversion /g' "$C/Makefile"

make -C "$C" -f Makefile platform=psp1 clean || true
make -C "$C" -f Makefile platform=psp1 -j$(nproc) STATIC_LINKING=1
