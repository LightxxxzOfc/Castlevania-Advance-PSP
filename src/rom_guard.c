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

static void* check(void* p, size_t n) {
    if (!p && n && guard_loading) { guard_failed = n; guard_loading = 0; longjmp(guard_jmp, 1); }
    return p;
}

void* __wrap_malloc(size_t n) { return check(__real_malloc(n), n); }
void* __wrap_calloc(size_t nmemb, size_t size) { return check(__real_calloc(nmemb, size), nmemb * size); }
void* __wrap_realloc(void* ptr, size_t n) { return check(__real_realloc(ptr, n), n); }

void __wrap_free(void* p) {
    if (!p || p == gba_rom_buffer) return;
    __real_free(p);
}

void* memalign_alloc_aligned(size_t n) {
    void* p = check(memalign(64, n), n);
    if (p) memset(p, 0, n);
    return p;
}

void memalign_free(void* p) { __wrap_free(p); }
