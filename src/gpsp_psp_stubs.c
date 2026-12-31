#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* Fallbacks fracos: se o core fornecer os simbolos reais, os do core prevalecem */
__attribute__((weak)) void* open_gba_bios_rom(size_t* size) {
    static uint8_t hle_bios[0x4000] __attribute__((aligned(64)));
    static int inited = 0;
    if (!inited) {
        memset(hle_bios, 0, sizeof(hle_bios));
        /* Vetores ARM basicos: Reset -> jump para ROM 0x08000000 */
        uint32_t* v = (uint32_t*)hle_bios;
        v[0] = 0xE3A00302; /* mov r0, #0x08000000 */
        v[1] = 0xE12FFF10; /* bx r0 */
        inited = 1;
    }
    if (size) *size = sizeof(hle_bios);
    return hle_bios;
}

__attribute__((weak)) void transfer_stack_block(void) {}
