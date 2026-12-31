#include <pspkernel.h>
#include <malloc.h>
#include <string.h>
#include "rom_guard.h"
#include "rom_loader.h"

jmp_buf guard_jmp;
volatile int guard_loading = 0;
size_t guard_failed = 0;

extern void* __real_malloc(size_t);
extern void* __real_calloc(size_t, size_t);
extern void* __real_realloc(void*, size_t);
extern void __real_free(void*);

#define MAX_KBLOCKS 64
static struct { SceUID uid; void* ptr; size_t sz; } kblocks[MAX_KBLOCKS];

static void* kalloc(size_t n) {
    if (n < 32768) return NULL;
    for (int i = 0; i < MAX_KBLOCKS; i++) {
        if (kblocks[i].ptr == NULL) {
            SceUID uid = sceKernelAllocPartitionMemory(PSP_MEMORY_PARTITION_USER, "core_mem", PSP_SMEM_Low, n, NULL);
            if (uid < 0) return NULL;
            void* p = sceKernelGetBlockHeadAddr(uid);
            kblocks[i].uid = uid;
            kblocks[i].ptr = p;
            kblocks[i].sz = n;
            return p;
        }
    }
    return NULL;
}

static int kfree(void* p) {
    for (int i = 0; i < MAX_KBLOCKS; i++) {
        if (kblocks[i].ptr == p) {
            sceKernelFreePartitionMemory(kblocks[i].uid);
            kblocks[i].uid = -1;
            kblocks[i].ptr = NULL;
            kblocks[i].sz = 0;
            return 1;
        }
    }
    return 0;
}

static void* check(void* p, size_t n) {
    if (!p && n) p = kalloc(n);
    if (!p && n && guard_loading) { guard_failed = n; guard_loading = 0; longjmp(guard_jmp, 1); }
    return p;
}

static int is_rom_request(size_t n) { return guard_loading && gba_rom_buffer && n == MAX_GBA_ROM_SIZE; }

void* __wrap_malloc(size_t n) {
    if (is_rom_request(n)) return gba_rom_buffer;
    void* p = (n >= 65536) ? kalloc(n) : __real_malloc(n);
    if (!p && n) p = __real_malloc(n);
    return check(p, n);
}

void* __wrap_calloc(size_t nmemb, size_t size) {
    size_t n = nmemb * size;
    if (is_rom_request(n)) return gba_rom_buffer;
    void* p = (n >= 65536) ? kalloc(n) : __real_calloc(nmemb, size);
    if (!p && n) p = __real_calloc(nmemb, size);
    if (p && n >= 65536) memset(p, 0, n);
    return check(p, n);
}

void* __wrap_realloc(void* ptr, size_t n) {
    if (ptr == gba_rom_buffer) return gba_rom_buffer;
    for (int i = 0; i < MAX_KBLOCKS; i++) {
        if (kblocks[i].ptr == ptr) {
            void* np = __wrap_malloc(n);
            if (np) {
                size_t cp = (kblocks[i].sz < n) ? kblocks[i].sz : n;
                memcpy(np, ptr, cp);
                kfree(ptr);
            }
            return np;
        }
    }
    return check(__real_realloc(ptr, n), n);
}

void __wrap_free(void* p) {
    if (!p || p == gba_rom_buffer) return;
    if (!kfree(p)) __real_free(p);
}

void* memalign_alloc_aligned(size_t n) {
    if (is_rom_request(n)) return gba_rom_buffer;
    void* p = (n >= 32768) ? kalloc(n) : memalign(64, n);
    if (!p && n) p = memalign(64, n);
    p = check(p, n);
    if (p) memset(p, 0, n);
    return p;
}

void memalign_free(void* p) { __wrap_free(p); }
