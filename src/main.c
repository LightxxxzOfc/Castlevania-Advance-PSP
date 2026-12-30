#include <pspkernel.h>
#include <pspctrl.h>
#include <psppower.h>
#include "hal_video.h"

PSP_MODULE_INFO("CastlevaniaAdv", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(20480);

static int running = 1;
static uint16_t test_fb[GBA_WIDTH * GBA_HEIGHT];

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

    hal_video_init();

    SceCtrlData pad;
    int widescreen = 0;
    int frame = 0;

    while (running) {
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_SELECT) {
            widescreen = !widescreen;
            sceKernelDelayThread(200000);
        }

        for (int y = 0; y < GBA_HEIGHT; y++) {
            for (int x = 0; x < GBA_WIDTH; x++) {
                uint16_t r = ((x + frame) >> 3) & 0x1F;
                uint16_t b = ((y + frame) >> 3) & 0x1F;
                test_fb[y * GBA_WIDTH + x] = 0x8000 | (b << 10) | r;
            }
        }

        hal_video_render_frame(test_fb, widescreen);
        frame++;
    }

    hal_video_shutdown();
    sceKernelExitGame();
    return 0;
}
