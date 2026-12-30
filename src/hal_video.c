#include "hal_video.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <string.h>

#define PSP_BUF_WIDTH  512
#define PSP_SCR_WIDTH  480
#define PSP_SCR_HEIGHT 272

static unsigned int __attribute__((aligned(16))) gu_list[262144];
static uint16_t __attribute__((aligned(16))) tex_buffer[256 * 256];

typedef struct {
    unsigned short u, v;
    short x, y, z;
} Vertex;

void hal_video_init(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, gu_list);

    sceGuDrawBuffer(GU_PSM_5551, (void*)0, PSP_BUF_WIDTH);
    sceGuDispBuffer(PSP_SCR_WIDTH, PSP_SCR_HEIGHT, (void*)(PSP_BUF_WIDTH * PSP_SCR_HEIGHT * 2), PSP_BUF_WIDTH);
    sceGuDepthBuffer((void*)(PSP_BUF_WIDTH * PSP_SCR_HEIGHT * 4), PSP_BUF_WIDTH);

    sceGuOffset(2048 - (PSP_SCR_WIDTH / 2), 2048 - (PSP_SCR_HEIGHT / 2));
    sceGuViewport(2048, 2048, PSP_SCR_WIDTH, PSP_SCR_HEIGHT);
    sceGuScissor(0, 0, PSP_SCR_WIDTH, PSP_SCR_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);

    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuEnable(GU_TEXTURE_2D);

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void hal_video_render_frame(const uint16_t* gba_framebuffer, int widescreen) {
    for (int y = 0; y < GBA_HEIGHT; y++) {
        memcpy(&tex_buffer[y * 256], &gba_framebuffer[y * GBA_WIDTH], GBA_WIDTH * sizeof(uint16_t));
    }
    sceKernelDcacheWritebackInvalidateAll();

    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);

    sceGuTexImage(0, 256, 256, 256, tex_buffer);

    Vertex* vertices = (Vertex*)sceGuGetMemory(2 * sizeof(Vertex));
    vertices[0].u = 0;
    vertices[0].v = 0;
    vertices[1].u = GBA_WIDTH;
    vertices[1].v = GBA_HEIGHT;

    if (widescreen) {
        vertices[0].x = 0;
        vertices[0].y = 0;
        vertices[1].x = PSP_SCR_WIDTH;
        vertices[1].y = PSP_SCR_HEIGHT;
    } else {
        vertices[0].x = 36;
        vertices[0].y = 0;
        vertices[1].x = 444;
        vertices[1].y = PSP_SCR_HEIGHT;
    }
    vertices[0].z = 0;
    vertices[1].z = 0;

    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, vertices);

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

void hal_video_shutdown(void) {
    sceGuTerm();
}
