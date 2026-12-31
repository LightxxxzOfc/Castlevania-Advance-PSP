#!/bin/sh
set -e
C="${1:-core_gba}"
G="$C/src/gba.c"; M="$C/src/memory.c"; L="$C/libretro/libretro.c"
sed -i 's/\r$//' "$C"/src/*.c "$C"/src/*.h "$L"

# ROM: o core usa gba_rom_buffer direto (sem 2a alocação, memset, cópia ou free)
sed -i 's/^uint8_t \*rom = 0;.*/&\nextern uint8_t *gba_rom_buffer;/' "$G"
sed -i 's/rom = (uint8_t \*)memalign_alloc_aligned(0x2000000);/rom = gba_rom_buffer;/' "$G"
sed -i '/memset(rom, 0, 0x2000000);/d; /memalign_free(rom);/d' "$G"
sed -i 's/memcpy(whereToLoad, data, size);/if ((const char *)whereToLoad != data) memcpy(whereToLoad, data, size);/' "$G"

# Limite de 16MB em tudo que toca a ROM
sed -i 's/romSize = 0x2000000;/romSize = 0x1000000;/; s/i < 0x2000000; i+=2/i < 0x1000000; i+=2/' "$G"
sed -i '/if(romSize < 0x1fe2000) {/,/}/d' "$G"
sed -i '/rom/s/0x1FFFFF\([CEF]\)\([])]\)/0xFFFFF\1\2/g; /rom/s/(a) & 0x1ffffff\]/(a) \& 0xffffff]/g' "$G" "$M"
sed -i -E 's/(map\[(8|9|10|12)\]\.mask = )0x1FFFFFF;/\10xFFFFFF;/' "$G"

sed -i 's/useBios = true;/useBios = false;/g' "$C"/src/*.c "$L"
sed -i '/systemColorMap16\[i\]/s/<< *11/<< 0/; /systemColorMap16\[i\]/s/>> *10/>> 10) << 11/; /systemColorMap16\[i\]/s/((i & 0x7c00)/(((i \& 0x7c00)/' "$L"
grep -q 'systemColorMap16\[i\].*<< 11' "$L"
sed -i '/systemColorMap16\[i\]/s/<< *11/<< 0/; /systemColorMap16\[i\]/s/>> *10/>> 10) << 11/; /systemColorMap16\[i\]/s/((i & 0x7c00)/(((i \& 0x7c00)/' "$L"
grep -q 'systemColorMap16\[i\].*<< 11' "$L"
sed -i 's/systemColorMap16\[i\] = ((i & 0x1f) << 11) | (((i & 0x3e0) >> 5) << 6) | ((i & 0x7c00) >> 10);/systemColorMap16[i] = (i \& 0x1f) | (((i \& 0x3e0) >> 5) << 6) | (((i \& 0x7c00) >> 10) << 11);/' "$L"
grep -q '(i & 0x7c00) >> 10) << 11' "$L"

# Converte systemColorMap16 de RGB565 para BGR565 nativo do PSP (zero custo por frame)
python3 -c '
p = "'"$L"'"
t = open(p).read()
old = "systemColorMap16[i] = ((i & 0x1f) << 11) | (((i & 0x3e0) >> 5) << 6) | ((i & 0x7c00) >> 10);"
new = "systemColorMap16[i] = ((i & 0x1f)) | (((i & 0x3e0) >> 5) << 6) | (((i & 0x7c00) >> 10) << 11);"
assert old in t, "systemColorMap16 nao encontrado"
open(p, "w").write(t.replace(old, new))
'


# Falha o build se algum patch não entrou
grep -q 'rom = gba_rom_buffer;' "$G"
grep -q 'extern uint8_t \*gba_rom_buffer;' "$G"
grep -q 'whereToLoad != data' "$G"
grep -q 'map\[12\]\.mask = 0xFFFFFF;' "$G"
! grep -nE 'memset\(rom,|0x1fe209|rom.*0x1FFFFF[CEF]([^F]|$)' "$G" "$M"
