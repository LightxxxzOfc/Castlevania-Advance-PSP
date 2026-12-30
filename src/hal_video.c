#include "hal_video.h"
#include "rom_loader.h"
#include "assets/backgrounds.h"
#include "assets/logos.h"
#include "assets/font8x8.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <string.h>
#include <math.h>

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

static void gu_draw_arrow(int cx, int cy, int dir) {
    // Desenha seta estilizada roxa/branca nas laterais igual à coletânea da Steam
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(6 * sizeof(ColorVertex));
    // Triângulo externo roxo
    v[0].color = 0xFFEE44AA; v[0].x = cx + (dir * 12); v[0].y = cy;      v[0].z = 0;
    v[1].color = 0xFFAA1166; v[1].x = cx - (dir * 8);  v[1].y = cy - 12; v[1].z = 0;
    v[2].color = 0xFFAA1166; v[2].x = cx - (dir * 8);  v[2].y = cy + 12; v[2].z = 0;
    // Triângulo interno branco brilhante
    v[3].color = 0xFFFFFFFF; v[3].x = cx + (dir * 8);  v[3].y = cy;      v[3].z = 0;
    v[4].color = 0xFFFFCCEE; v[4].x = cx - (dir * 4);  v[4].y = cy - 6;  v[4].z = 0;
    v[5].color = 0xFFFFCCEE; v[5].x = cx - (dir * 4);  v[5].y = cy + 6;  v[5].z = 0;
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 6, 0, v);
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

static const uint16_t* get_card_tex(int idx) {
    int m = ((idx % 3) + 3) % 3;
    if (m == 0) return card_cotm_tex;
    if (m == 1) return card_hod_tex;
    return card_aos_tex;
}

static const uint16_t* get_logo_tex(int idx) {
    int m = ((idx % 3) + 3) % 3;
    if (m == 0) return logo_cotm_tex;
    if (m == 1) return logo_hod_tex;
    return logo_aos_tex;
}

static void draw_game_card(int game_idx, int center_x, int center_y, int w, int h, int is_center) {
    int x0 = center_x - (w / 2);
    int y0 = center_y - (h / 2);

    // Moldura prateada/gótica ao redor do card
    unsigned int border_col = is_center ? 0xFFD8D8E8 : 0xFF666677;
    gu_draw_rect(x0 - 3, y0 - 3, w + 6, h + 6, border_col);
    gu_draw_rect(x0 - 1, y0 - 1, w + 2, h + 2, 0xFF151520);

    // Arte do jogo
    sceGuEnable(GU_TEXTURE_2D);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuTexImage(0, 256, 256, 256, get_card_tex(game_idx));

    TexVertex* v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    v[0].u = 0;   v[0].v = 0;   v[0].x = x0;     v[0].y = y0;     v[0].z = 0;
    v[1].u = 256; v[1].v = 160; v[1].x = x0 + w; v[1].y = y0 + h; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);

    // Escurece os cards laterais para dar profundidade igual à Steam
    if (!is_center) {
        gu_draw_rect(x0, y0, w, h, 0x88050510);
    }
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

void hal_video_render_menu(int selected_game, float slide_offset, int widescreen, const char* status_msg) {
    sceGuStart(GU_DIRECT, gu_list);
    // Fundo azul-marinho/preto gótico idêntico ao menu da Steam
    sceGuClearColor(0xFF140808);
    sceGuClear(GU_COLOR_BUFFER_BIT);

    sceGuEnable(GU_BLEND);

    // Degradê sutil no fundo + linha roxa neon horizontal atrás dos logos
    gu_draw_rect(0, 0, 480, 272, 0xFF160B0C);
    gu_draw_rect(0, 182, 480, 3, 0xFFCC3399);
    gu_draw_rect(0, 185, 480, 2, 0x66881166);

    // Deslocamento animado em pixels (slide_offset varia de -1.0 a +1.0)
    int shift = (int)(slide_offset * 290.0f);

    // Desenha os 3 cards do carrossel (Esquerda, Centro, Direita) + extras durante o deslize
    for (int rel = -2; rel <= 2; rel++) {
        int cx = 240 + (rel * 290) + shift;
        if (cx < -160 || cx > 640) continue;

        // Card central é maior (264x156), laterais são menores (210x124)
        float dist = fabsf((float)(cx - 240) / 290.0f);
        if (dist > 1.0f) dist = 1.0f;
        int w = (int)(264.0f - dist * 54.0f);
        int h = (int)(156.0f - dist * 32.0f);
        int is_center = (dist < 0.25f);

        draw_game_card(selected_game + rel, cx, 102, w, h, is_center);
    }

    // Desenha o Logo oficial transparente sobreposto na base do card em destaque
    int logo_cx = 240 + shift;
    sceGuEnable(GU_ALPHA_TEST);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexImage(0, 256, 128, 256, get_logo_tex(selected_game));
    TexVertex* lg_v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    lg_v[0].u = 0;   lg_v[0].v = 0;   lg_v[0].x = logo_cx - 128; lg_v[0].y = 128; lg_v[0].z = 0;
    lg_v[1].u = 256; lg_v[1].v = 128; lg_v[1].x = logo_cx + 128; lg_v[1].y = 248; lg_v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, lg_v);
    sceGuDisable(GU_ALPHA_TEST);

    // Setas roxas/brancas nas laterais igual na referência
    gu_draw_arrow(36, 102, -1);
    gu_draw_arrow(444, 102, 1);

    // Barra superior discreta
    gu_draw_rect(0, 0, 480, 18, 0xAA000000);
    gu_draw_text(14, 5, "CASTLEVANIA ADVANCE COLLECTION", 0xFFDDDDFF);
    gu_draw_text(388, 5, "[PT-BR]", 0xFF00FF88);

    // Barra inferior de comandos
    gu_draw_rect(0, 252, 480, 20, 0xCC000000);
    gu_draw_text(14, 258, "[< / >] Trocar Jogo   [X] Iniciar   [SELECT] Tela:", 0xFFCCCCCC);
    gu_draw_text(422, 258, widescreen ? "16:9" : "3:2", 0xFF00FF88);

    if (status_msg && status_msg[0] != '\0') {
        gu_draw_rect(40, 234, 400, 16, 0xCC0A0A14);
        gu_draw_text(48, 238, status_msg, 0xFF00FFFF);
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
