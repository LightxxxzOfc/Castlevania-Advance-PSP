#include "hal_video.h"
#include "rom_loader.h"
#include "assets/backgrounds.h"
#include "assets/logos.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspdebug.h>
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
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuEnable(GU_TEXTURE_2D);

    sceGuAlphaFunc(GU_GREATER, 0, 0xFF);

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    pspDebugScreenInitEx((void*)(0x44000000), PSP_DISPLAY_PIXEL_FORMAT_5551, 0);
}

void hal_video_render_menu(int selected_game, int widescreen, const char* status_msg) {
    const uint16_t* bg_tex = bg_cotm_tex;
    const uint16_t* logo_tex = logo_cotm_tex;

    if (selected_game == GAME_HOD) {
        bg_tex = bg_hod_tex;
        logo_tex = logo_hod_tex;
    } else if (selected_game == GAME_AOS) {
        bg_tex = bg_aos_tex;
        logo_tex = logo_aos_tex;
    }

    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);

    sceGuEnable(GU_TEXTURE_2D);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);

    // 1. Desenha o Background 480x272 do jogo selecionado
    sceGuTexImage(0, 512, 512, 512, bg_tex);
    Vertex* bg_v = (Vertex*)sceGuGetMemory(2 * sizeof(Vertex));
    bg_v[0].u = 0; bg_v[0].v = 0; bg_v[0].x = 0; bg_v[0].y = 0; bg_v[0].z = 0;
    bg_v[1].u = PSP_SCR_WIDTH; bg_v[1].v = PSP_SCR_HEIGHT;
    bg_v[1].x = PSP_SCR_WIDTH; bg_v[1].y = PSP_SCR_HEIGHT; bg_v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, bg_v);

    // 2. Desenha o Logo oficial com transparência (Alpha Test) centralizado no topo
    sceGuEnable(GU_ALPHA_TEST);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexImage(0, 256, 128, 256, logo_tex);
    Vertex* lg_v = (Vertex*)sceGuGetMemory(2 * sizeof(Vertex));
    lg_v[0].u = 0;   lg_v[0].v = 0;   lg_v[0].x = 112; lg_v[0].y = 18;  lg_v[0].z = 0;
    lg_v[1].u = 256; lg_v[1].v = 128; lg_v[1].x = 368; lg_v[1].y = 146; lg_v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, lg_v);
    sceGuDisable(GU_ALPHA_TEST);

    sceGuFinish();
    sceGuSync(0, 0);

    // 3. Desenha o título exato e o seletor da trilogia
    void* draw_vram = (void*)(0x44000000 + (uintptr_t)sceGuSwapBuffers());
    pspDebugScreenSetOffset((int)((uintptr_t)draw_vram - 0x44000000));
    pspDebugScreenEnableBackColor(0);

    pspDebugScreenSetXY(2, 1);
    pspDebugScreenSetTextColor(0x0000D7FF);
    pspDebugScreenPrintf("CASTLEVANIA ADVANCE COLLECTION  [PT-BR]");

    for (int i = 0; i < GAME_COUNT; i++) {
        pspDebugScreenSetXY(4, 20 + (i * 2));
        if (i == selected_game) {
            pspDebugScreenSetTextColor(0x0000FF88);
            pspDebugScreenPrintf(">> %s <<", rom_loader_get_title((GameIndex)i));
        } else {
            pspDebugScreenSetTextColor(0x00CCCCCC);
            pspDebugScreenPrintf("   %s", rom_loader_get_title((GameIndex)i));
        }
    }

    pspDebugScreenSetXY(2, 28);
    pspDebugScreenSetTextColor(0x0088DDFF);
    pspDebugScreenPrintf("[CIMA/BAIXO] Escolher  [X] Iniciar  [SELECT] Tela: %s",
                           widescreen ? "16:9" : "3:2");

    if (status_msg && status_msg[0] != '\0') {
        pspDebugScreenSetXY(2, 31);
        pspDebugScreenSetTextColor(0x0000FFFF);
        pspDebugScreenPrintf("%s", status_msg);
    }

    sceDisplayWaitVblankStart();
}

void hal_video_render_frame(const uint16_t* gba_framebuffer, int widescreen) {
    for (int y = 0; y < GBA_HEIGHT; y++) {
        memcpy(&tex_buffer[y * 256], &gba_framebuffer[y * GBA_WIDTH], GBA_WIDTH * sizeof(uint16_t));
    }
    sceKernelDcacheWritebackInvalidateAll();

    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);

    sceGuDisable(GU_ALPHA_TEST);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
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
