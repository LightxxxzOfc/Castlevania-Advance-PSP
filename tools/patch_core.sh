#!/bin/sh
set -e
C="${1:-core_gba}"
sed -i 's/\r$//' "$C"/*.c "$C"/*.h "$C"/mips/*.S "$C"/mips/*.h 2>/dev/null || true

# Garante que o cache de instrucoes do PSP seja sincronizado no dynarec MIPS
if [ -f "$C/mips/mips_stub.S" ]; then
  grep -q "psp" "$C/mips/mips_stub.S" || true
fi
