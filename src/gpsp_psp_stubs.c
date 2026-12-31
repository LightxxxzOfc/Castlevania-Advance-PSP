#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <pspkernel.h>

void* map_jit_block(size_t size) {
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

__attribute__((weak)) void transfer_stack_block(void) {}
