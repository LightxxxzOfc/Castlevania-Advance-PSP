#include <pspkernel.h>
#include <psppower.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"
#include "rom_loader.h"
#include "menu_bgm.h"
#include "gba_runner.h"
#include "psp_sys_save.h"
#include "trophies.h"

PSP_MODULE_INFO("CastlevaniaAdv", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(46 * 1024);
PSP_MAIN_THREAD_STACK_SIZE_KB(512);

static volatile int running = 1;
enum { SCREEN_WARNING = 0, SCREEN_DISCLAIMER, SCREEN_TITLE, SCREEN_CAROUSEL, SCREEN_TROPHIES };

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
            chdir(base_dir);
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
    trophies_load();
    int trophy_sel = 0;

    int screen_state = SCREEN_WARNING, state_timer = 0;
    int selected_game = GAME_COTM;
    int widescreen = psp_sys_save_load_widescreen();
    float slide_offset = 0.0f;
    char status_msg[51] = "";
    unsigned long long title_t0 = 0;

    while (running) {
        hal_input_poll();
        uint16_t pressed = hal_input_just_pressed();

        if (screen_state == SCREEN_WARNING) {
            float alpha = (state_timer < 25) ? (state_timer / 25.0f) : ((state_timer > 215) ? ((240 - state_timer) / 25.0f) : 1.0f);
            hal_video_render_warning(alpha);
            sceDisplayWaitVblankStart();
            if (++state_timer >= 240 || (pressed & (GBA_KEY_A | GBA_KEY_START))) {
                screen_state = SCREEN_DISCLAIMER;
                state_timer = 0;
            }
        } else if (screen_state == SCREEN_DISCLAIMER) {
            float alpha = (state_timer < 25) ? (state_timer / 25.0f) : ((state_timer > 305) ? ((330 - state_timer) / 25.0f) : 1.0f);
            hal_video_render_fan_disclaimer(alpha);
            sceDisplayWaitVblankStart();
            if (++state_timer >= 330 || (pressed & (GBA_KEY_A | GBA_KEY_START))) {
                screen_state = SCREEN_TITLE;
                menu_bgm_set_game(3);
                title_t0 = sceKernelGetSystemTimeWide();
            }
        } else if (screen_state == SCREEN_TITLE) {
            unsigned long long elapsed = (unsigned long long)sceKernelGetSystemTimeWide() - title_t0;
            hal_video_render_title((int)(elapsed * 60ULL / 1000000ULL));
            if (pressed & (GBA_KEY_A | GBA_KEY_START)) {
                menu_bgm_play_sfx(2);
                screen_state = SCREEN_CAROUSEL;
                menu_bgm_set_game(selected_game);
            }
        } else if (screen_state == SCREEN_TROPHIES) {
            int n = trophies_count(selected_game);
            if (pressed & GBA_KEY_DOWN) { trophy_sel = (trophy_sel + 1) % n; menu_bgm_play_sfx(1); }
            if (pressed & GBA_KEY_UP)   { trophy_sel = (trophy_sel + n - 1) % n; menu_bgm_play_sfx(1); }
            if (pressed & (GBA_KEY_A | PSP_EXTRA_QUICK_R)) {
                menu_bgm_play_sfx(1);
                screen_state = SCREEN_CAROUSEL;
                continue;
            }
            hal_video_render_trophies(selected_game, trophy_sel);
            sceDisplayWaitVblankStart();
        } else {
            if (pressed & PSP_EXTRA_MENU) {
                menu_bgm_play_sfx(2);
                trophy_sel = 0; slide_offset = 0.0f;
                screen_state = SCREEN_TROPHIES;
                continue;
            }
            if (pressed & GBA_KEY_RIGHT) {
                selected_game = (selected_game + 1) % GAME_COUNT;
                slide_offset = 1.0f; status_msg[0] = '\0';
                menu_bgm_play_sfx(1);
            }
            if (pressed & GBA_KEY_LEFT) {
                selected_game = (selected_game + GAME_COUNT - 1) % GAME_COUNT;
                slide_offset = -1.0f; status_msg[0] = '\0';
                menu_bgm_play_sfx(1);
            }
            if (pressed & GBA_KEY_SELECT) {
                menu_bgm_play_sfx(1);
                widescreen = !widescreen;
                psp_sys_save_write_widescreen(widescreen);
            }
            if (pressed & (GBA_KEY_B | PSP_EXTRA_QUICK_R)) {
                menu_bgm_play_sfx(1);
                screen_state = SCREEN_TITLE;
                title_t0 = (unsigned long long)sceKernelGetSystemTimeWide() - 60000000ULL;
                menu_bgm_set_game(3);
                continue;
            }
            if (pressed & GBA_KEY_A) {
                menu_bgm_play_sfx(2);
                hal_video_free_title();
                if (rom_loader_load((GameIndex)selected_game, status_msg, sizeof(status_msg)) == 0) {
                    hal_video_render_menu(selected_game, 0.0f, widescreen, status_msg);
                    sceKernelDelayThread(200000);
                    menu_bgm_stop();
                    if (gba_runner_start((GameIndex)selected_game, &widescreen, &running, status_msg, sizeof(status_msg)) == 0)
                        status_msg[0] = '\0';
                    menu_bgm_set_game(selected_game);
                }
            }
            slide_offset = (slide_offset > 0.01f || slide_offset < -0.01f) ? (slide_offset * 0.72f) : 0.0f;
            hal_video_render_menu(selected_game, slide_offset, widescreen, status_msg);
            sceDisplayWaitVblankStart();
        }
    }

    menu_bgm_shutdown();
    hal_video_shutdown();
    rom_loader_shutdown();
    return 0;
}
