#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <pspkernel.h>

void* map_jit_block(size_t size) {
    if (size > 2 * 1024 * 1024) size = 2 * 1024 * 1024;
    void* p = memalign(64, size);
    if (p) memset(p, 0, size);
    sceKernelDcacheWritebackInvalidateAll();
    sceKernelIcacheInvalidateAll();
    return p;
}

void unmap_jit_block(void* ptr, size_t size) {
    (void)size;
    if (ptr) free(ptr);
}

__attribute__((weak)) void* open_gba_bios_rom(size_t* size) {
    static uint8_t hle_bios[0x4000] __attribute__((aligned(64)));
    static int inited = 0;
    if (!inited) {
        memset(hle_bios, 0, sizeof(hle_bios));
        uint32_t* v = (uint32_t*)hle_bios;
        v[0] = 0xE3A00302;
        v[1] = 0xE12FFF10;
        inited = 1;
    }
    if (size) *size = sizeof(hle_bios);
    return hle_bios;
}

__attribute__((weak)) void transfer_stack_block(void) {}
