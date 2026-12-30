#ifndef HAL_INPUT_H
#define HAL_INPUT_H

#include <stdint.h>

// Máscara de bits exata do registrador KEYINPUT do GBA (0 = pressionado, mas retornamos ativo em 1 aqui)
#define GBA_KEY_A      (1 << 0)
#define GBA_KEY_B      (1 << 1)
#define GBA_KEY_SELECT (1 << 2)
#define GBA_KEY_START  (1 << 3)
#define GBA_KEY_RIGHT  (1 << 4)
#define GBA_KEY_LEFT   (1 << 5)
#define GBA_KEY_UP     (1 << 6)
#define GBA_KEY_DOWN   (1 << 7)
#define GBA_KEY_R      (1 << 8)
#define GBA_KEY_L      (1 << 9)

// Botões extras exclusivos do PSP para atalhos da coletânea
#define PSP_EXTRA_MENU     (1 << 10) // Triângulo: Menu de Pausa / Save State
#define PSP_EXTRA_QUICK_R  (1 << 11) // Quadrado: Atalho rápido de Alma/Arma

void hal_input_init(void);
uint16_t hal_input_poll(void);
uint16_t hal_input_just_pressed(void);

#endif
cat << 'EOF' > src/hal_input.c
#include "hal_input.h"
#include <pspctrl.h>

static uint16_t prev_keys = 0;
static uint16_t curr_keys = 0;

void hal_input_init(void) {
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}

uint16_t hal_input_poll(void) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(&pad, 1);

    prev_keys = curr_keys;
    curr_keys = 0;

    // Mapeamento padrão confortável no PSP: Cruz = A (Pulo), Quadrado = B (Ataque)
    if (pad.Buttons & PSP_CTRL_CROSS)    curr_keys |= GBA_KEY_A;
    if (pad.Buttons & PSP_CTRL_SQUARE)   curr_keys |= GBA_KEY_B;
    if (pad.Buttons & PSP_CTRL_SELECT)   curr_keys |= GBA_KEY_SELECT;
    if (pad.Buttons & PSP_CTRL_START)    curr_keys |= GBA_KEY_START;
    if (pad.Buttons & PSP_CTRL_RIGHT)    curr_keys |= GBA_KEY_RIGHT;
    if (pad.Buttons & PSP_CTRL_LEFT)     curr_keys |= GBA_KEY_LEFT;
    if (pad.Buttons & PSP_CTRL_UP)       curr_keys |= GBA_KEY_UP;
    if (pad.Buttons & PSP_CTRL_DOWN)     curr_keys |= GBA_KEY_DOWN;
    if (pad.Buttons & PSP_CTRL_RTRIGGER) curr_keys |= GBA_KEY_R;
    if (pad.Buttons & PSP_CTRL_LTRIGGER) curr_keys |= GBA_KEY_L;

    // Suporte ao analógico do PSP como direcional opcional
    if (pad.Lx < 64)  curr_keys |= GBA_KEY_LEFT;
    if (pad.Lx > 192) curr_keys |= GBA_KEY_RIGHT;
    if (pad.Ly < 64)  curr_keys |= GBA_KEY_UP;
    if (pad.Ly > 192) curr_keys |= GBA_KEY_DOWN;

    // Atalhos da coletânea
    if (pad.Buttons & PSP_CTRL_TRIANGLE) curr_keys |= PSP_EXTRA_MENU;
    if (pad.Buttons & PSP_CTRL_CIRCLE)   curr_keys |= PSP_EXTRA_QUICK_R;

    return curr_keys;
}

uint16_t hal_input_just_pressed(void) {
    return curr_keys & (~prev_keys);
}
