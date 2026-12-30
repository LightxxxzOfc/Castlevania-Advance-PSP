#include <pspkernel.h>
#include <pspdebug.h>
#include <psppower.h>
#include <stdio.h>
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"

PSP_MODULE_INFO("CastlevaniaAdv", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(20480);

static int running = 1;
static int selected_game = 0;
static int widescreen = 0;

static const char* game_titles[3] = {
    "1. Castlevania: Circle of the Moon (2001)",
    "2. Castlevania: Harmony of Dissonance (2002)",
    "3. Castlevania: Aria of Sorrow (2003)"
};

int exit_callback(int arg1, int arg2, void *common) {
    running = 0;
    return 0;
}

int callback_thread(SceSize args, void *argp) {
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

int main(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);

    scePowerSetClockFrequency(333, 333, 166);

    hal_input_init();
    hal_audio_init();

    // Inicializa tela de debug limpa para o Launcher inicial
    pspDebugScreenInit();

    while (running) {
        hal_input_poll();
        uint16_t pressed = hal_input_just_pressed();

        if (pressed & GBA_KEY_DOWN) {
            selected_game = (selected_game + 1) % 3;
        }
        if (pressed & GBA_KEY_UP) {
            selected_game = (selected_game + 2) % 3;
        }
        if (pressed & GBA_KEY_SELECT) {
            widescreen = !widescreen;
        }

        pspDebugScreenSetXY(0, 2);
        pspDebugScreenSetTextColor(0x0000D7FF); // Dourado Castlevania
        pspDebugScreenPrintf("  =====================================================\n");
        pspDebugScreenPrintf("       CASTLEVANIA ADVANCE COLLECTION - PSP EDITION\n");
        pspDebugScreenPrintf("  =====================================================\n\n");

        pspDebugScreenSetTextColor(0x00CCCCCC);
        pspDebugScreenPrintf("  Selecione o titulo para iniciar:\n\n");

        for (int i = 0; i < 3; i++) {
            if (i == selected_game) {
                pspDebugScreenSetTextColor(0x0000FF00);
                pspDebugScreenPrintf("   >> %s <<\n\n", game_titles[i]);
            } else {
                pspDebugScreenSetTextColor(0x00FFFFFF);
                pspDebugScreenPrintf("      %s\n\n", game_titles[i]);
            }
        }

        pspDebugScreenSetXY(0, 18);
        pspDebugScreenSetTextColor(0x0088CCFF);
        pspDebugScreenPrintf("  [CIMA/BAIXO] Escolher Jogo   [X] Iniciar   [SELECT] Tela: %s\n",
                               widescreen ? "WIDESCREEN (16:9)" : "ORIGINAL (3:2)");

        if (pressed & GBA_KEY_A) {
            pspDebugScreenSetXY(3, 21);
            pspDebugScreenSetTextColor(0x0000FFFF);
            pspDebugScreenPrintf("Modulo selecionado: %s (Aguardando integracao do core...)", game_titles[selected_game]);
        }

        sceKernelDelayThread(16000);
    }

    hal_audio_shutdown();
    sceKernelExitGame();
    return 0;
}
