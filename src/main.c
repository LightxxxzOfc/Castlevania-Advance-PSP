#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"
#include "rom_loader.h"
#include "menu_bgm.h"
#include "gba_runner.h"

PSP_MODULE_INFO("CastlevaniaAdv", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(20480);

static volatile int running = 1;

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
    hal_video_init();
    menu_bgm_init();

    int selected_game = GAME_COTM;
    float slide_offset = 0.0f;
    int widescreen = 0;
    char status_msg[128] = "";

    menu_bgm_set_game(selected_game);

    while (running) {
        hal_input_poll();
        uint16_t pressed = hal_input_just_pressed();

        if (pressed & GBA_KEY_RIGHT) {
            selected_game = (selected_game + 1) % GAME_COUNT;
            slide_offset = 1.0f;
            status_msg[0] = '\0';
            menu_bgm_set_game(selected_game);
        }
        if (pressed & GBA_KEY_LEFT) {
            selected_game = (selected_game + GAME_COUNT - 1) % GAME_COUNT;
            slide_offset = -1.0f;
            status_msg[0] = '\0';
            menu_bgm_set_game(selected_game);
        }
        if (pressed & GBA_KEY_SELECT) {
            widescreen = !widescreen;
        }
        if (pressed & GBA_KEY_A) {
            if (rom_loader_load((GameIndex)selected_game, status_msg, sizeof(status_msg)) == 0) {
                menu_bgm_stop();
                gba_runner_start((GameIndex)selected_game, &widescreen, &running);
                status_msg[0] = '\0';
                menu_bgm_set_game(selected_game);
            }
        }

        if (slide_offset > 0.01f || slide_offset < -0.01f) {
            slide_offset *= 0.72f;
        } else {
            slide_offset = 0.0f;
        }

        hal_video_render_menu(selected_game, slide_offset, widescreen, status_msg);
    }

    menu_bgm_shutdown();
    hal_video_shutdown();
    rom_loader_shutdown();
    sceKernelExitGame();
    return 0;
}
