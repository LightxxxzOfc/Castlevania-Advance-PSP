#include <stdlib.h>
#include <malloc.h>
#include "hal_video.h"
#include "rom_loader.h"
#include "trophies.h"
#include <stdio.h>
#include "assets/backgrounds.h"
#include "assets/logos.h"
#include "assets/title_screen.h"
#include "assets/font8x8.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <string.h>
#include <math.h>

#define PSP_BUF_WIDTH  512
#define PSP_SCR_WIDTH  480
#define PSP_SCR_HEIGHT 272

static unsigned int __attribute__((aligned(16))) gu_list[65536];
static uint16_t __attribute__((aligned(64))) tex_buffer[256 * 256];
static uint32_t __attribute__((aligned(64))) clean_logos[3][256 * 128];
static int logos_cleaned = 0;

typedef struct { unsigned short u, v; short x, y, z; } TexVertex;
typedef struct { unsigned int color; short x, y, z; } ColorVertex;

static unsigned int apply_alpha(unsigned int color, float alpha) {
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    unsigned int a = (unsigned int)(((color >> 24) & 0xFF) * alpha);
    return (a << 24) | (color & 0x00FFFFFF);
}

static void gu_draw_rect(int x, int y, int w, int h, unsigned int color) {
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(2 * sizeof(ColorVertex));
    v[0].color = color; v[0].x = x;     v[0].y = y;     v[0].z = 0;
    v[1].color = color; v[1].x = x + w; v[1].y = y + h; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuEnable(GU_TEXTURE_2D);
}

static void gu_draw_grad_rect(int x, int y, int w, int h, unsigned int top_col, unsigned int bot_col) {
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(4 * sizeof(ColorVertex));
    v[0].color = top_col; v[0].x = x;     v[0].y = y;     v[0].z = 0;
    v[1].color = top_col; v[1].x = x + w; v[1].y = y;     v[1].z = 0;
    v[2].color = bot_col; v[2].x = x;     v[2].y = y + h; v[2].z = 0;
    v[3].color = bot_col; v[3].x = x + w; v[3].y = y + h; v[3].z = 0;
    sceGuDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 4, 0, v);
    sceGuEnable(GU_TEXTURE_2D);
}

static void gu_draw_text_scale(int x, int y, const char* str, unsigned int color, int sx, int sy) {
    if (!str) return;
    int pixels = 0;
    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c < 32 || c > 127) c = '?';
        for (int row = 0; row < 8; row++)
            pixels += __builtin_popcount((uint8_t)font8x8_basic[c - 32][row]);
    }
    if (!pixels) return;
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(pixels * 2 * sizeof(ColorVertex));
    int n = 0, cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c < 32 || c > 127) c = '?';
        for (int row = 0; row < 8; row++) {
            uint8_t bits = (uint8_t)font8x8_basic[c - 32][row];
            for (int col = 0; col < 8; col++) {
                if (!(bits & (1 << col))) continue;
                v[n].color = color; v[n].x = cx + col * sx;       v[n].y = y + row * sy;       v[n].z = 0; n++;
                v[n].color = color; v[n].x = cx + (col + 1) * sx; v[n].y = y + (row + 1) * sy; v[n].z = 0; n++;
            }
        }
        cx += 8 * sx;
    }
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, v);
    sceGuEnable(GU_TEXTURE_2D);
}

static void gu_draw_text(int x, int y, const char* str, unsigned int color) { gu_draw_text_scale(x, y, str, color, 1, 1); }

static void gu_draw_text_centered(int y, const char* str, unsigned int color, int sx, int sy) {
    if (!str) return;
    gu_draw_text_scale((PSP_SCR_WIDTH - ((int)strlen(str) * 8 * sx)) / 2, y, str, color, sx, sy);
}

static void gu_draw_arrow(int cx, int cy, int dir) {
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(9 * sizeof(ColorVertex));
    v[0].color = 0xFFCC4488; v[0].x = cx + (dir * 16); v[0].y = cy;      v[0].z = 0;
    v[1].color = 0xFF771144; v[1].x = cx - (dir * 10); v[1].y = cy - 14; v[1].z = 0;
    v[2].color = 0xFF771144; v[2].x = cx - (dir * 10); v[2].y = cy + 14; v[2].z = 0;
    v[3].color = 0xFFFFFFFF; v[3].x = cx + (dir * 11); v[3].y = cy;      v[3].z = 0;
    v[4].color = 0xFFFFDDEE; v[4].x = cx - (dir * 6);  v[4].y = cy - 8;  v[4].z = 0;
    v[5].color = 0xFFFFDDEE; v[5].x = cx - (dir * 6);  v[5].y = cy + 8;  v[5].z = 0;
    v[6].color = 0xFF281224; v[6].x = cx - (dir * 2);  v[6].y = cy;      v[6].z = 0;
    v[7].color = 0xFF281224; v[7].x = cx - (dir * 11); v[7].y = cy - 9;  v[7].z = 0;
    v[8].color = 0xFF281224; v[8].x = cx - (dir * 11); v[8].y = cy + 9;  v[8].z = 0;
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 9, 0, v);
    sceGuEnable(GU_TEXTURE_2D);
}

static void gu_draw_bat(int cx, int cy, int s) {
    sceGuDisable(GU_TEXTURE_2D);
    ColorVertex* v = (ColorVertex*)sceGuGetMemory(9 * sizeof(ColorVertex));
    unsigned int col = 0xFFBB3377;
    v[0].color = col; v[0].x = cx;          v[0].y = cy - 3 * s; v[0].z = 0;
    v[1].color = col; v[1].x = cx - 3 * s;  v[1].y = cy + 3 * s; v[1].z = 0;
    v[2].color = col; v[2].x = cx + 3 * s;  v[2].y = cy + 3 * s; v[2].z = 0;
    v[3].color = col; v[3].x = cx - 2 * s;  v[3].y = cy;         v[3].z = 0;
    v[4].color = col; v[4].x = cx - 12 * s; v[4].y = cy - 5 * s; v[4].z = 0;
    v[5].color = col; v[5].x = cx - 8 * s;  v[5].y = cy + 4 * s; v[5].z = 0;
    v[6].color = col; v[6].x = cx + 2 * s;  v[6].y = cy;         v[6].z = 0;
    v[7].color = col; v[7].x = cx + 12 * s; v[7].y = cy - 5 * s; v[7].z = 0;
    v[8].color = col; v[8].x = cx + 8 * s;  v[8].y = cy + 4 * s; v[8].z = 0;
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 9, 0, v);
    sceGuEnable(GU_TEXTURE_2D);
}

static void prepare_clean_logos(void) {
    if (logos_cleaned) return;
    const uint32_t* raw[3] = { logo_cotm_tex, logo_aos_tex, logo_hod_tex };
    for (int g = 0; g < 3; g++) {
        for (int i = 0; i < 256 * 128; i++) {
            uint32_t p = raw[g][i];
            uint32_t a = (p >> 24) & 0xFF;
            uint32_t r = p & 0xFF;
            uint32_t gr = (p >> 8) & 0xFF;
            uint32_t b = (p >> 16) & 0xFF;
            if (a < 0x80 || (r < 32 && gr < 32 && b < 32)) {
                clean_logos[g][i] = 0x00000000;
            } else {
                clean_logos[g][i] = 0xFF000000 | (b << 16) | (gr << 8) | r;
            }
        }
    }
    sceKernelDcacheWritebackRange(clean_logos, sizeof(clean_logos));
    logos_cleaned = 1;
}

static const uint16_t* get_card_tex(int idx) {
    int m = ((idx % 3) + 3) % 3;
    return (m == 0) ? card_cotm_tex : ((m == 1) ? card_aos_tex : card_hod_tex);
}

static const uint32_t* get_logo_tex(int idx) {
    prepare_clean_logos();
    int m = ((idx % 3) + 3) % 3;
    return (const uint32_t*)(0x40000000 | (uintptr_t)clean_logos[m]);
}

static void draw_game_card(int game_idx, int center_x, int center_y, int w, int h, int is_center) {
    int x0 = center_x - (w / 2), y0 = center_y - (h / 2);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_ALPHA_TEST);
    gu_draw_rect(x0 - 3, y0 - 3, w + 6, h + 6, is_center ? 0xFFD0D8E8 : 0xFF555E70);
    gu_draw_rect(x0 - 1, y0 - 1, w + 2, h + 2, is_center ? 0xFF444C5C : 0xFF222630);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_DECAL, GU_TCC_RGB);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexImage(0, 256, 256, 256, get_card_tex(game_idx));
    sceGuTexFlush();
    TexVertex* v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    v[0].u = 0;   v[0].v = 0;   v[0].x = x0;     v[0].y = y0;     v[0].z = 0;
    v[1].u = 256; v[1].v = 256; v[1].x = x0 + w; v[1].y = y0 + h; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    if (!is_center) {
        sceGuEnable(GU_BLEND);
        gu_draw_rect(x0, y0, w, h, 0x88040814);
        sceGuDisable(GU_BLEND);
    }
}

void hal_video_init(void) {
    prepare_clean_logos();
    sceKernelDcacheWritebackRange(tex_buffer, 256 * GBA_HEIGHT * sizeof(uint16_t));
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
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void hal_video_render_warning(float alpha) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuEnable(GU_BLEND);
    unsigned int t_col = apply_alpha(0xFFFFFFFF, alpha);
    unsigned int b_col = apply_alpha(0xFFDDDDDD, alpha);
    gu_draw_text_centered(72,  "Aviso", t_col, 2, 2);
    gu_draw_text_centered(110, "Jogue em um ambiente bem iluminado e mantenha", b_col, 1, 1);
    gu_draw_text_centered(124, "a maior distancia possivel da tela.", b_col, 1, 1);
    gu_draw_text_centered(144, "Em casos raros, luzes piscantes podem causar", b_col, 1, 1);
    gu_draw_text_centered(158, "fadiga ocular, dores de cabeca ou tonturas.", b_col, 1, 1);
    gu_draw_text_centered(178, "Se sentir qualquer sintoma, pare de jogar", b_col, 1, 1);
    gu_draw_text_centered(192, "imediatamente e consulte um medico.", b_col, 1, 1);
    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

void hal_video_render_fan_disclaimer(float alpha) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuEnable(GU_BLEND);
    unsigned int ac_col = apply_alpha(0xFF55CCFF, alpha);
    unsigned int wh_col = apply_alpha(0xFFFFFFFF, alpha);
    unsigned int gr_col = apply_alpha(0xFFCCCCCC, alpha);
    unsigned int yt_col = apply_alpha(0xFF4444FF, alpha);
    gu_draw_rect(36, 38, 408, 1, apply_alpha(0xFF555566, alpha));
    gu_draw_text_centered(48,  "PROJETO FEITO DE FA PARA FA", ac_col, 1, 1);
    gu_draw_rect(36, 62, 408, 1, apply_alpha(0xFF555566, alpha));
    gu_draw_text_centered(78,  "Este port foi desenvolvido sem custo nenhum,", wh_col, 1, 1);
    gu_draw_text_centered(92,  "feito de fa para fa, sem fins lucrativos.", wh_col, 1, 1);
    gu_draw_text_centered(116, "Todos os direitos das obras, marcas e personagens", gr_col, 1, 1);
    gu_draw_text_centered(130, "pertencem a Konami, Nintendo e PlayStation.", gr_col, 1, 1);
    gu_draw_text_centered(158, "Se voce gostou e quer apoiar os proximos ports,", wh_col, 1, 1);
    gu_draw_text_centered(172, "deixe o like e inscreva-se no canal do criador", wh_col, 1, 1);
    gu_draw_text_centered(186, "no YouTube, pois ajuda muito:", wh_col, 1, 1);
    gu_draw_text_centered(210, "YouTube: @LightxzSSS", yt_col, 2, 2);
    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

#include "title_stream.inc"

void hal_video_render_title(int timer) {
    get_title_frame_ptr(title_cur < 0 ? 0 : title_cur);
    int max_f = (title_ram_frames > 0) ? title_ram_frames : TITLE_FRAME_COUNT;
    int hold = (max_f > 32) ? (max_f - 30) : (max_f - 1);
    int frame_idx = (timer * 3) / 10;
    if (frame_idx > hold) frame_idx = hold;

    const uint16_t* frame_ptr = get_title_frame_ptr(frame_idx);

    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF0E0614);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);

    if (frame_ptr) {
        sceGuEnable(GU_TEXTURE_2D);
        sceGuTexMode(GU_PSM_5551, 0, 0, 0);
        sceGuTexFunc(GU_TFX_DECAL, GU_TCC_RGB);
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
        sceGuTexImage(0, 512, 256, 512, frame_ptr);
        sceGuTexFlush();

        TexVertex* tv = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
        tv[0].u = 0;   tv[0].v = 0;   tv[0].x = 0;   tv[0].y = 0;   tv[0].z = 0;
        tv[1].u = 320; tv[1].v = 180; tv[1].x = 480; tv[1].y = 272; tv[1].z = 0;
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, tv);
    } else {
        gu_draw_grad_rect(0, 0, 480, 272, 0xFF180814, 0xFF481822);
        gu_draw_text_centered(76,  "Castlevania", 0xFFF4F6FF, 3, 3);
        gu_draw_text_centered(116, "ADVANCE COLLECTION", 0xFF66CCFF, 2, 2);
        if ((timer / 24) % 2 == 0) {
            gu_draw_text_centered(192, "PRESS ANY BUTTON", 0xFFFFFFFF, 1, 1);
        }
        gu_draw_text(14, 256, "Ver. 1.0.0", 0xFFCCCCCC);
    }

    if (timer < 15) {
        sceGuEnable(GU_BLEND);
        gu_draw_rect(0, 0, 480, 272, apply_alpha(0xFF000000, 1.0f - (timer / 15.0f)));
        sceGuDisable(GU_BLEND);
    }

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

void hal_video_render_menu(int selected_game, float slide_offset, int widescreen, const char* status_msg) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF1A0A08);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_ALPHA_TEST);

    gu_draw_grad_rect(0, 0, 480, 140, 0xFF280D08, 0xFF682812);
    gu_draw_grad_rect(0, 140, 480, 132, 0xFF682812, 0xFF1A0A08);
    sceGuEnable(GU_BLEND);
    gu_draw_rect(0, 32, 480, 26, 0x22AA5528);
    gu_draw_rect(30, 58, 420, 22, 0x28CC7738);
    sceGuDisable(GU_BLEND);

    gu_draw_rect(128, 12, 224, 1, 0xFF66AADD);
    gu_draw_rect(148, 36, 184, 1, 0xFF5588BB);
    gu_draw_bat(118, 22, 1);
    gu_draw_bat(362, 22, 1);
    gu_draw_text_centered(14, "ADVANCE", 0xFF1A1008, 2, 2);
    gu_draw_text_centered(13, "ADVANCE", 0xFF66CCFF, 2, 2);
    gu_draw_text_centered(31, "COLLECTION", 0xFF101018, 1, 1);
    gu_draw_text_centered(30, "COLLECTION", 0xFFF0F4FF, 1, 1);

    int shift = (int)(slide_offset * 250.0f);
    for (int rel = -1; rel <= 1; rel++) {
        int cx = 240 + (rel * 250) + shift;
        if (cx < -160 || cx > 640) continue;
        float dist = fabsf((float)(cx - 240) / 250.0f);
        if (dist > 1.0f) dist = 1.0f;
        int w = (int)(236.0f - dist * 54.0f);
        int h = (int)(134.0f - dist * 32.0f);
        draw_game_card(selected_game + rel, cx, 120, w, h, dist < 0.25f);
    }

    int logo_cx = 240 + shift;
    sceGuEnable(GU_ALPHA_TEST);
    sceGuAlphaFunc(GU_GREATER, 0x40, 0xFF);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexImage(0, 256, 128, 256, get_logo_tex(selected_game));
    sceGuTexFlush();

    TexVertex* lg_v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    lg_v[0].u = 0;   lg_v[0].v = 0;   lg_v[0].x = logo_cx - 112; lg_v[0].y = 140; lg_v[0].z = 0;
    lg_v[1].u = 256; lg_v[1].v = 128; lg_v[1].x = logo_cx + 112; lg_v[1].y = 242; lg_v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, lg_v);

    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);

    gu_draw_arrow(82, 120, -1);
    gu_draw_arrow(398, 120, 1);

    sceGuEnable(GU_BLEND);
    gu_draw_rect(0, 252, 480, 20, 0xBB08060C);
    gu_draw_text(6,   258, widescreen ? "[SELECT] Full" : "[SELECT] 4:3", 0xFFCCCCCC);
    gu_draw_text(118, 258, "[X] Jogar", 0xFFFFFFFF);
    gu_draw_text(200, 258, "[TRIANGULO] Trofeus", 0xFF00D7FF);
    gu_draw_text(362, 258, "[O] Inicio", 0xFFCCCCCC);

    if (status_msg && status_msg[0] != 0) {
        gu_draw_rect(40, 226, 400, 18, 0xDD0A0A14);
        gu_draw_text_centered(231, status_msg, 0xFF00FFFF, 1, 1);
    }

    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

static char gad_text[24], ach_title[32], ach_desc[40];
static int gad_type;
static unsigned long long gad_t0, ach_t0;

static unsigned long long now_us(void) { return (unsigned long long)sceKernelGetSystemTimeWide(); }

void hal_video_reset_overlays(void) { gad_t0 = 0; ach_t0 = 0; }

void hal_video_draw_gadget(int soul_type, int unlocked, const char* drop_name) {
    gad_type = soul_type;
    snprintf(gad_text, sizeof(gad_text), "%s", unlocked ? drop_name : "???");
    gad_t0 = now_us();
}

void hal_video_draw_achievement(const char* title, const char* desc) {
    snprintf(ach_title, sizeof(ach_title), "%s", title);
    snprintf(ach_desc, sizeof(ach_desc), "%s", desc);
    ach_t0 = now_us();
}

static void gu_draw_cup(int x, int y, unsigned int col) {
    gu_draw_rect(x + 3, y,      12, 9, col);
    gu_draw_rect(x,     y + 1,   3, 5, col);
    gu_draw_rect(x + 15, y + 1,  3, 5, col);
    gu_draw_rect(x + 7, y + 9,   4, 5, col);
    gu_draw_rect(x + 4, y + 14, 10, 3, col);
}

static void draw_overlays(void) {
    unsigned long long t = now_us();
    int show_gad = gad_t0 && t - gad_t0 < 2500000ULL;
    int show_ach = ach_t0 && t - ach_t0 < 4000000ULL;
    if (!show_gad && !show_ach) return;
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_TEXTURE_2D);
    if (show_gad) {
        unsigned int orb = (gad_type == 1) ? 0xFFEE6622 : ((gad_type == 2) ? 0xFF22CCEE :
                           ((gad_type == 3) ? 0xFFDD44CC : 0xFF3333EE));
        gu_draw_rect(5, 239, 174, 28, orb);
        gu_draw_rect(6, 240, 172, 26, 0xFF10101C);
        gu_draw_rect(12, 247, 12, 12, 0xFFFFFFFF);
        gu_draw_rect(14, 249, 8, 8, orb);
        gu_draw_text(30, 250, gad_text, 0xFFFFFFFF);
    }
    if (show_ach) {
        int ms = (int)((t - ach_t0) / 1000ULL);
        int off = 0;
        if (ms < 250) off = (250 - ms) * 290 / 250;
        else if (ms > 3750) off = (ms - 3750) * 290 / 250;
        int x = 190 + off;
        gu_draw_rect(x - 1, 7, 286, 38, 0xFF00D7FF);
        gu_draw_rect(x, 8, 284, 36, 0xFF141022);
        gu_draw_cup(x + 5, 17, 0xFF00D7FF);
        gu_draw_text(x + 27, 15, ach_title, 0xFF00D7FF);
        gu_draw_text(x + 27, 30, ach_desc, 0xFFFFFFFF);
    }
}

void hal_video_render_trophies(int game, int selected) {
    const int rows = 5;
    int n = trophies_count(game);
    int top = selected - rows / 2;
    if (top > n - rows) top = n - rows;
    if (top < 0) top = 0;

    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF1A0A08);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);

    char line[64];
    gu_draw_text_centered(8, rom_loader_get_title((GameIndex)game), 0xFF66CCFF, 1, 1);
    snprintf(line, sizeof(line), "TROFEUS  %d / %d", trophies_unlocked_count(game), n);
    gu_draw_text_centered(22, line, 0xFFFFFFFF, 1, 1);

    for (int r = 0; r < rows && top + r < n; r++) {
        int i = top + r, y = 38 + r * 43;
        const TrophyStamp* st = trophies_stamp(game, i);
        gu_draw_rect(16, y, 448, 40, i == selected ? 0xFF5A2A48 : 0xFF2A1620);
        if (i == selected) gu_draw_rect(16, y, 3, 40, 0xFF00D7FF);
        gu_draw_cup(28, y + 11, st->unlocked ? 0xFF00D7FF : 0xFF555058);
        if (st->unlocked) {
            gu_draw_text(56, y + 5, trophies_title(game, i), 0xFF00D7FF);
            gu_draw_text(56, y + 17, trophies_desc(game, i), 0xFFFFFFFF);
            snprintf(line, sizeof(line), "%02d/%02d/%04d %02d:%02d:%02d",
                     st->day, st->month, st->year, st->hour, st->minute, st->second);
            gu_draw_text(56, y + 29, line, 0xFF99CC99);
        } else {
            char lnum[24];
            snprintf(lnum, sizeof(lnum), "#%02d  ???", i + 1);
            gu_draw_text(56, y + 9, lnum, 0xFF888890);
            gu_draw_text(56, y + 23, "Trofeu bloqueado", 0xFF666670);
        }
    }
    if (n > rows) {
        int bar_h = 212 * rows / n;
        int bar_y = 38 + (212 - bar_h) * selected / (n - 1);
        gu_draw_rect(468, 38, 4, 212, 0xFF2A1620);
        gu_draw_rect(468, bar_y, 4, bar_h, 0xFF00D7FF);
    }
    gu_draw_text_centered(258, "[CIMA/BAIXO] Navegar   [O/X] Voltar", 0xFFCCCCCC, 1, 1);

    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

void hal_video_render_pause_prompt(int selected_yes) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    draw_last_frame();
    gu_draw_rect(0, 0, 480, 272, 0x9905050A);
    gu_draw_rect(76, 86, 328, 100, 0xF0141020);
    gu_draw_rect(76, 86, 328, 2, 0xFF66CCFF);
    gu_draw_rect(76, 184, 328, 2, 0xFF66CCFF);
    gu_draw_rect(76, 86, 2, 100, 0xFF66CCFF);
    gu_draw_rect(402, 86, 2, 100, 0xFF66CCFF);

    gu_draw_text_centered(104, "Deseja voltar para a selecao de jogos?", 0xFFFFFFFF, 1, 1);

    gu_draw_rect(132, 134, 88, 26, selected_yes ? 0xFFCC3377 : 0xFF282236);
    gu_draw_text(164, 143, "Sim", selected_yes ? 0xFFFFFFFF : 0xFFAAAAAA);

    gu_draw_rect(260, 134, 88, 26, !selected_yes ? 0xFFCC3377 : 0xFF282236);
    gu_draw_text(292, 143, "Nao", !selected_yes ? 0xFFFFFFFF : 0xFFAAAAAA);

    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

static uint16_t color_lut5551[65536];
static int lut_ready = 0;

static void init_vivid_lut(void) {
    if (lut_ready) return;
    for (int i = 0; i < 65536; i++) {
        float r = (i & 0x1F) / 31.0f;
        float g = ((i >> 5) & 0x1F) / 31.0f;
        float b = ((i >> 10) & 0x1F) / 31.0f;
        r = powf(r, 1.16f);
        g = powf(g, 1.16f);
        b = powf(b, 1.16f);
        float lum = 0.299f * r + 0.587f * g + 0.114f * b;
        r = lum + (r - lum) * 1.18f;
        g = lum + (g - lum) * 1.18f;
        b = lum + (b - lum) * 1.18f;
        r = r < 0.0f ? 0.0f : (r > 0.96f ? 0.96f : r);
        g = g < 0.0f ? 0.0f : (g > 0.96f ? 0.96f : g);
        b = b < 0.0f ? 0.0f : (b > 0.96f ? 0.96f : b);
        uint16_t nr = (uint16_t)(r * 31.0f + 0.5f);
        uint16_t ng = (uint16_t)(g * 31.0f + 0.5f);
        uint16_t nb = (uint16_t)(b * 31.0f + 0.5f);
        color_lut5551[i] = 0x8000u | (nb << 10) | (ng << 5) | nr;
    }
    lut_ready = 1;
}

void hal_video_render_frame(const uint16_t* gba_framebuffer, int widescreen) {
    last_ws = widescreen;
    /* Usa VRAM livre apos os dois framebuffers de 32-bit (0x44000000 + 2 * 512 * 272 * 4 = 0x44110000) */
    uint16_t* vram_tex = (uint16_t*)0x44110000;
    int psm = GU_PSM_5650;
    if (gba_framebuffer) {
        const uint32_t* s32 = (const uint32_t*)gba_framebuffer;
        uint32_t* d32 = (uint32_t*)vram_tex;
        int words = (256 * GBA_HEIGHT) / 2;
        for (int i = 0; i < words; i++) d32[i] = s32[i];
    } else {
        extern void* get_gba_frame_texture(void);
        const uint16_t* raw = (const uint16_t*)get_gba_frame_texture();
        init_vivid_lut();
        const uint16_t* lut = color_lut5551;
        for (int y = 0; y < GBA_HEIGHT; y++) {
            const uint16_t* srow = raw + (y << 8);
            uint32_t* drow32 = (uint32_t*)(vram_tex + (y << 8));
            for (int x = 0; x < GBA_WIDTH; x += 4) {
                drow32[x >> 1]       = (uint32_t)lut[srow[x]]     | ((uint32_t)lut[srow[x + 1]] << 16);
                drow32[(x >> 1) + 1] = (uint32_t)lut[srow[x + 2]] | ((uint32_t)lut[srow[x + 3]] << 16);
            }
        }
        psm = GU_PSM_5551;
    }

    int x0 = widescreen ? 12 : 48;
    int x1 = widescreen ? 468 : 432;

    sceGuStart(GU_DIRECT, gu_list);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_TEXTURE_2D);
    /* Limpa apenas as bordas laterais pretas em vez de gastar banda limpando os 480x272 pixels */
    gu_draw_rect(0, 0, x0, PSP_SCR_HEIGHT, 0xFF000000);
    gu_draw_rect(x1, 0, PSP_SCR_WIDTH - x1, PSP_SCR_HEIGHT, 0xFF000000);

    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(psm, 0, 0, 0);
    sceGuTexFunc(GU_TFX_DECAL, GU_TCC_RGB);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexImage(0, 256, 256, 256, vram_tex);
    sceGuTexFlush();

    TexVertex* vertices = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    vertices[0].u = 0; vertices[0].v = 0;
    vertices[1].u = GBA_WIDTH; vertices[1].v = GBA_HEIGHT;
    vertices[0].x = x0; vertices[0].y = 0;
    vertices[1].x = x1; vertices[1].y = PSP_SCR_HEIGHT;
    vertices[0].z = 0; vertices[1].z = 0;

    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, vertices);

    draw_overlays();
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

void hal_video_shutdown(void) { sceGuTerm(); }
