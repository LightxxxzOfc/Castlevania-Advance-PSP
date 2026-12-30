#include "hal_video.h"
#include "rom_loader.h"
#include "assets/backgrounds.h"
#include "assets/logos.h"
#include "assets/font8x8.h"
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
} TexVertex;

typedef struct {
    unsigned int color;
    short x, y, z;
} ColorVertex;

static void gu_draw_rect(int x, int y, int w, int h, unsigned int color) {
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(2 * sizeof(ColorVertex));
    v[0].color = color; v[0].x = x;     v[0].y = y;     v[0].z = 0;
    v[1].color = color; v[1].x = x + w; v[1].y = y + h; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuEnable(GU_TEXTURE_2D);
}

static void gu_draw_text(int x, int y, const char* str, unsigned int color) {
    if (!str) return;
    sceGuDisable(GU_TEXTURE_2D);
    int cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c < 32 || c > 127) c = '?';
        const uint8_t* glyph = font8x8_basic[c - 32];
        for (int row = 0; row < 8; row++) {
            uint8_t bits = glyph[row];
            if (!bits) continue;
            for (int col = 0; col < 8; col++) {
                if (bits & (1 << col)) {
                    ColorVertex* v = (ColorVertex*)sceGuGetMemory(2 * sizeof(ColorVertex));
                    v[0].color = color; v[0].x = cx + col;     v[0].y = y + row;     v[0].z = 0;
                    v[1].color = color; v[1].x = cx + col + 1; v[1].y = y + row + 1; v[1].z = 0;
                    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
                }
            }
        }
        cx += 8;
    }
    sceGuEnable(GU_TEXTURE_2D);
}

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
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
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
    sceGuDisable(GU_BLEND);
    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);

    // 1. Background 480x272 do jogo selecionado
    sceGuTexImage(0, 512, 512, 512, bg_tex);
    TexVertex* bg_v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    bg_v[0].u = 0; bg_v[0].v = 0; bg_v[0].x = 0; bg_v[0].y = 0; bg_v[0].z = 0;
    bg_v[1].u = PSP_SCR_WIDTH; bg_v[1].v = PSP_SCR_HEIGHT;
    bg_v[1].x = PSP_SCR_WIDTH; bg_v[1].y = PSP_SCR_HEIGHT; bg_v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, bg_v);

    // 2. Logo oficial transparente no topo
    sceGuEnable(GU_ALPHA_TEST);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexImage(0, 256, 128, 256, logo_tex);
    TexVertex* lg_v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    lg_v[0].u = 0;   lg_v[0].v = 0;   lg_v[0].x = 112; lg_v[0].y = 22;  lg_v[0].z = 0;
    lg_v[1].u = 256; lg_v[1].v = 128; lg_v[1].x = 368; lg_v[1].y = 142; lg_v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, lg_v);
    sceGuDisable(GU_ALPHA_TEST);

    // 3. Painel escuro semitransparente para leitura nítida dos títulos
    sceGuEnable(GU_BLEND);
    gu_draw_rect(0, 0, 480, 20, 0xB0000000);
    gu_draw_rect(24, 150, 432, 92, 0xB80A0A14);
    gu_draw_rect(0, 248, 480, 24, 0xC8000000);

    // 4. Textos e títulos exatos
    gu_draw_text(16, 6, "CASTLEVANIA ADVANCE COLLECTION  [PT-BR]", 0xFF00D7FF);

    for (int i = 0; i < GAME_COUNT; i++) {
        int ty = 162 + (i * 22);
        if (i == selected_game) {
            gu_draw_rect(32, ty - 4, 416, 16, 0x6600AA55);
            gu_draw_text(40, ty, ">>", 0xFF00FF88);
            gu_draw_text(64, ty, rom_loader_get_title((GameIndex)i), 0xFFFFFFFF);
        } else {
            gu_draw_text(64, ty, rom_loader_get_title((GameIndex)i), 0xFFBBBBBB);
        }
    }

    gu_draw_text(16, 255, "[CIMA/BAIXO] Jogo  [X] Jogar  [SELECT] Tela:", 0xFFFFDD88);
    gu_draw_text(384, 255, widescreen ? "16:9" : "3:2", 0xFF00FF88);

    if (status_msg && status_msg[0] != '\0') {
        gu_draw_text(32, 228, status_msg, 0xFF00FFFF);
    }

    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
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
    sceGuDisable(GU_BLEND);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuTexImage(0, 256, 256, 256, tex_buffer);

    TexVertex* vertices = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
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
