#!/bin/sh
set -e
C="${1:-core_gba}"
find "$C" -type f \( -name "*.c" -o -name "*.h" -o -name "*.S" \) -exec sed -i 's/\r$//' {} + 2>/dev/null || true

H=$(find "$C" -name "libretro.h" | head -n 1)
if [ -n "$H" ] && [ "$H" != "$C/libretro.h" ]; then
  cp "$H" "$C/libretro.h"
fi

# 1. Protege perf_cb.perf_log() contra ponteiro nulo
sed -i 's/perf_cb\.perf_log();/if (perf_cb.perf_log) perf_cb.perf_log();/g' "$C/libretro.c"

# 2. Copia a BIOS open-source local (tools/bios_data.S) e injeta fallback em libretro.c sem precisar de Python
cp tools/bios_data.S "$C/bios_data.S" && mkdir -p "$C/bios" && cp tools/open_gba_bios.bin "$C/bios/open_gba_bios.bin"
awk '
/if \(load_bios\(filename_bios\) < 0\)/ {
  print "   if (load_bios(filename_bios) < 0) {"
  print "     extern u8 open_gba_bios_rom[1024 * 16];"
  print "     memcpy(&bios, open_gba_bios_rom, 1024 * 16);"
  print "     bios_read_protect = 0xe129f000;"
  print "   }"
  skip=4
  next
}
skip > 0 { skip--; next }
{ print }
' "$C/libretro.c" > "$C/libretro.c.tmp" && mv "$C/libretro.c.tmp" "$C/libretro.c"

if ! grep -q "bios_data.o" "$C/Makefile"; then
  sed -i 's/mips_stub.o/mips_stub.o bios_data.o/g' "$C/Makefile"
fi

# 3. Corrige labels locais com zero a esquerda (01f, 01b, 01:) rejeitados pelo binutils moderno
find "$C" -type f -name "*.S" -exec sed -i -E \
  -e 's/\b0([1-9])([fb])\b/\1\2/g' \
  -e 's/^([[:space:]]*)0([1-9]):/\1\2:/g' {} + 2>/dev/null || true

# 4. Corrige struct antiga pspTime -> ScePspDateTime do PSPSDK moderno
if [ -f "$C/memory.c" ]; then
  sed -i \
    -e 's/\bpspTime\b/ScePspDateTime/g' \
    -e 's/current_time\.minutes/current_time.minute/g' \
    -e 's/current_time\.seconds/current_time.second/g' "$C/memory.c"
fi

# 5. Reduz caches estáticos para caber na RAM do PSP (64MB)
find "$C" -type f \( -name "*.h" -o -name "*.c" \) -exec sed -i \
  -e 's/ROM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/ROM_TRANSLATION_CACHE_SIZE (1024 * 1024 * 4)/g' \
  -e 's/RAM_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/RAM_TRANSLATION_CACHE_SIZE (1024 * 512)/g' \
  -e 's/BIOS_TRANSLATION_CACHE_SIZE *(1024 \* 1024 \* [0-9]*)/BIOS_TRANSLATION_CACHE_SIZE (1024 * 64)/g' {} + 2>/dev/null || true

sed -i 's/CFLAGS *+=/CFLAGS += -fcommon -D_GNU_SOURCE -Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-int-conversion -O2 -fno-fast-math -fno-omit-frame-pointer -fno-strict-aliasing /g' "$C/Makefile"


echo "void* get_gba_frame_texture(void) { return (void*)GBA_FRAME_TEXTURE; }" >> "$C/libretro.c"
sed -i "s/0x20000/0x40000/g" "$C/libretro.c"

# 6. Protege READ_RAM e READ_GAMEPAK contra dereferencia de ponteiro NULL (corrige crash HoD em 0x000006b6)
if [ -f "$C/memory.c" ]; then
  sed -i 's/read_ram_block = memory_map_read\[read_ram_region\];/read_ram_block = memory_map_read[read_ram_region]; if (!read_ram_block) return 0;/g' "$C/memory.c"
  sed -i 's/return ADDRESS##type(read_rom_block, address & 0x7FFF);/if (!read_rom_block) return 0; return ADDRESS##type(read_rom_block, address \& 0x7FFF);/g' "$C/memory.c"
fi


# 7. Espelha cartucho (8MB -> 32MB) para evitar pagina NULL em 0x088006b6 (corrige crash HoD) e ajusta buffer para 8MB
if [ -f "$C/memory.c" ]; then
  sed -i 's/gamepak_ram_buffer_size = 32 \* 1024 \* 1024;/gamepak_ram_buffer_size = 8 * 1024 * 1024;/g' "$C/memory.c"
  awk '
  /MAP_REGION\(read, 0x8000000, 0x8000000 \+ gamepak_size, 1024, gamepak_rom\);/ {
    print "    u32 base;"
    print "    for (base = 0x8000000; base < 0xE000000; base += gamepak_size) {"
    print "      u32 end = (base + gamepak_size <= 0xE000000) ? (base + gamepak_size) : 0xE000000;"
    print "      MAP_REGION(read, base, end, 1024, gamepak_rom);"
    print "    }"
    skip=5
    next
  }
  skip > 0 { skip--; next }
  { print }
  ' "$C/memory.c" > "$C/memory.c.tmp" && mv "$C/memory.c.tmp" "$C/memory.c"
fi


make -C "$C" -f Makefile platform=psp1 clean || true
make -C "$C" -f Makefile platform=psp1 -j$(nproc) STATIC_LINKING=1
