#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"
#include "rom_loader.h"
#include "menu_bgm.h"
#include "gba_runner.h"

PSP_MODULE_INFO("CastlevaniaAdv", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(18432);
PSP_MAIN_THREAD_STACK_SIZE_KB(512);

static volatile int running = 1;
enum { SCREEN_WARNING = 0, SCREEN_DISCLAIMER, SCREEN_TITLE, SCREEN_CAROUSEL };

int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    running = 0;
    return 0;
}

int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc > 0 && argv[0]) {
        char base_dir[256];
        strncpy(base_dir, argv[0], sizeof(base_dir) - 1);
        base_dir[sizeof(base_dir) - 1] = 0;
        char *slash = strrchr(base_dir, '/');
        if (slash) {
            *slash = 0;
            sceIoChdir(base_dir);
        }
    }

    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);

    scePowerSetClockFrequency(333, 333, 166);
    rom_loader_init();
    hal_input_init();
    hal_video_init();
    menu_bgm_init();

    int screen_state = SCREEN_WARNING, state_timer = 0;
    int selected_game = GAME_COTM, widescreen = 0;
    float slide_offset = 0.0f;
    char status_msg[128] = "";

    menu_bgm_stop();

    while (running) {
        hal_input_poll();
        uint16_t pressed = hal_input_just_pressed();

        if (screen_state == SCREEN_WARNING) {
            float alpha = (state_timer < 25) ? (state_timer / 25.0f) : ((state_timer > 215) ? ((240 - state_timer) / 25.0f) : 1.0f);
            hal_video_render_warning(alpha);
            if (++state_timer >= 240 || (pressed & (GBA_KEY_A | GBA_KEY_START))) {
                screen_state = SCREEN_DISCLAIMER;
                state_timer = 0;
            }
        } else if (screen_state == SCREEN_DISCLAIMER) {
            float alpha = (state_timer < 25) ? (state_timer / 25.0f) : ((state_timer > 305) ? ((330 - state_timer) / 25.0f) : 1.0f);
            hal_video_render_fan_disclaimer(alpha);
            if (++state_timer >= 330 || (pressed & (GBA_KEY_A | GBA_KEY_START))) {
                screen_state = SCREEN_TITLE;
                state_timer = 0;
                menu_bgm_set_game(3); // Musica exata do video na Tela Titulo
            }
        } else if (screen_state == SCREEN_TITLE) {
            hal_video_render_title(state_timer++);
            if (pressed & (GBA_KEY_A | GBA_KEY_START)) {
                menu_bgm_play_sfx(2);
                screen_state = SCREEN_CAROUSEL;
                menu_bgm_set_game(selected_game);
            }
        } else if (screen_state == SCREEN_CAROUSEL) {
            if (pressed & GBA_KEY_RIGHT) {
                selected_game = (selected_game + 1) % GAME_COUNT;
                slide_offset = 1.0f; status_msg[0] = '\0';
                menu_bgm_play_sfx(1);
                menu_bgm_set_game(selected_game);
            }
            if (pressed & GBA_KEY_LEFT) {
                selected_game = (selected_game + GAME_COUNT - 1) % GAME_COUNT;
                slide_offset = -1.0f; status_msg[0] = '\0';
                menu_bgm_play_sfx(1);
                menu_bgm_set_game(selected_game);
            }
            if (pressed & GBA_KEY_SELECT) {
                menu_bgm_play_sfx(1);
                widescreen = !widescreen;
            }
            // Botao Bola (PSP_CTRL_CIRCLE -> PSP_EXTRA_QUICK_R) ou Quadrado volta para a Tela Titulo
            if (pressed & (GBA_KEY_B | PSP_EXTRA_QUICK_R)) {
                menu_bgm_play_sfx(1);
                screen_state = SCREEN_TITLE;
                state_timer = 180;
                menu_bgm_set_game(3);
            }
            if (pressed & GBA_KEY_A) {
                menu_bgm_play_sfx(2);
                if (rom_loader_load((GameIndex)selected_game, status_msg, sizeof(status_msg)) == 0) {
                    menu_bgm_stop();
                    gba_runner_start((GameIndex)selected_game, &widescreen, &running);
                    status_msg[0] = '\0';
                    menu_bgm_set_game(selected_game);
                }
            }
            slide_offset = (slide_offset > 0.01f || slide_offset < -0.01f) ? (slide_offset * 0.72f) : 0.0f;
            hal_video_render_menu(selected_game, slide_offset, widescreen, status_msg);
        }
    }

    menu_bgm_shutdown();
    hal_video_shutdown();
    rom_loader_shutdown();
    sceKernelExitGame();
    return 0;
}
