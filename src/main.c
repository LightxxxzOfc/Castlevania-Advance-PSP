#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"
#include "rom_loader.h"

PSP_MODULE_INFO("CastlevaniaAdv", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(2048);

static int running = 1;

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

    rom_loader_init();
    hal_input_init();
    hal_audio_init();
    hal_video_init();

    int selected_game = GAME_COTM;
    int widescreen = 0;
    char status_msg[128] = "Coloque cotm.gba, hod.gba e aos.gba em /roms";

    while (running) {
        hal_input_poll();
        uint16_t pressed = hal_input_just_pressed();

        if (pressed & GBA_KEY_DOWN) {
            selected_game = (selected_game + 1) % GAME_COUNT;
            status_msg[0] = '\0';
        }
        if (pressed & GBA_KEY_UP) {
            selected_game = (selected_game + GAME_COUNT - 1) % GAME_COUNT;
            status_msg[0] = '\0';
        }
        if (pressed & GBA_KEY_SELECT) {
            widescreen = !widescreen;
        }
        if (pressed & GBA_KEY_A) {
            snprintf(status_msg, sizeof(status_msg), "Carregando ROM PT-BR...");
            hal_video_render_menu(selected_game, widescreen, status_msg);
            rom_loader_load((GameIndex)selected_game, status_msg, sizeof(status_msg));
        }

        hal_video_render_menu(selected_game, widescreen, status_msg);
    }

    hal_audio_shutdown();
    hal_video_shutdown();
    rom_loader_shutdown();
    sceKernelExitGame();
    return 0;
}
