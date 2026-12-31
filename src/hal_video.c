#include <stdlib.h>
#include <malloc.h>
#include "hal_video.h"
#include "rom_loader.h"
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

static unsigned int __attribute__((aligned(16))) gu_list[262144];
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
                    v[0].color = color; v[0].x = cx + col * sx;       v[0].y = y + row * sy;       v[0].z = 0;
                    v[1].color = color; v[1].x = cx + (col + 1) * sx; v[1].y = y + (row + 1) * sy; v[1].z = 0;
                    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
                }
            }
        }
        cx += 8 * sx;
    }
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
    const uint32_t* raw[3] = { logo_cotm_tex, logo_hod_tex, logo_aos_tex };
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
    return (m == 0) ? card_cotm_tex : ((m == 1) ? card_hod_tex : card_aos_tex);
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
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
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

static uint16_t* title_ram_pool = NULL;
static int title_ram_frames = 0;
static int title_ram_tried = 0;

static const uint16_t* get_title_frame_ptr(int idx) {
    if (!title_ram_pool && !title_ram_tried) {
        title_ram_tried = 1;
        const char* paths[4] = {
            "audio/title_anim.bin",
            "ms0:/PSP/GAME/CastlevaniaAdv/audio/title_anim.bin",
            "ef0:/PSP/GAME/CastlevaniaAdv/audio/title_anim.bin",
            "/sdcard/Download/CastlevaniaAdv/audio/title_anim.bin"
        };
        SceUID fd = -1;
        for (int i = 0; i < 4; i++) {
            fd = sceIoOpen(paths[i], PSP_O_RDONLY, 0777);
            if (fd >= 0) break;
        }
        if (fd >= 0) {
            SceOff sz = sceIoLseek(fd, 0, PSP_SEEK_END);
            sceIoLseek(fd, 0, PSP_SEEK_SET);
            size_t frame_bytes = 256 * 144 * sizeof(uint16_t);
            if (sz >= (SceOff)frame_bytes) {
                title_ram_pool = (uint16_t*)memalign(64, (size_t)sz);
                if (title_ram_pool) {
                    size_t total = 0;
                    uint8_t* dst = (uint8_t*)title_ram_pool;
                    while (total < (size_t)sz) {
                        int got = sceIoRead(fd, dst + total, (SceSize)((size_t)sz - total));
                        if (got <= 0) break;
                        total += (size_t)got;
                    }
                    size_t total_px = total / sizeof(uint16_t);
                    for (size_t p = 0; p < total_px; p++) title_ram_pool[p] |= 0x8000;
                    title_ram_frames = (int)(total / frame_bytes);
                    sceKernelDcacheWritebackInvalidateAll();
                }
            }
            sceIoClose(fd);
        }
    }
    if (title_ram_pool && title_ram_frames > 0) {
        if (idx < 0) idx = 0;
        if (idx >= title_ram_frames) idx = title_ram_frames - 1;
        return title_ram_pool + ((size_t)idx * 256 * 144);
    }
    return NULL;
}

void hal_video_free_title(void) {
    if (title_ram_pool) {
        free(title_ram_pool);
        title_ram_pool = NULL;
    }
    title_ram_frames = 0;
    title_ram_tried = 0;
}

void hal_video_render_title(int timer) {
    int max_f = (title_ram_frames > 0) ? title_ram_frames : TITLE_FRAME_COUNT;
    int anim_end = (max_f > 2) ? ((max_f - 2) * 5) : 0;
    int frame_idx = (max_f > 0) ? (max_f - 1) : 0;
    if (timer < anim_end) {
        frame_idx = timer / 5;
    } else if (max_f >= 2) {
        frame_idx = (((timer - anim_end) / 20) % 2 == 0) ? (max_f - 1) : (max_f - 2);
    }

    const uint16_t* frame_ptr = get_title_frame_ptr(frame_idx);

    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF0E0614);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);

    if (frame_ptr) {
        sceGuEnable(GU_TEXTURE_2D);
        sceGuTexMode(GU_PSM_5551, 0, 0, 0);
        sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
        sceGuTexImage(0, 256, 256, 256, frame_ptr);
        sceGuTexFlush();

        TexVertex* tv = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
        tv[0].u = 0;   tv[0].v = 0;   tv[0].x = 0;   tv[0].y = 0;   tv[0].z = 0;
        tv[1].u = 256; tv[1].v = 144; tv[1].x = 480; tv[1].y = 272; tv[1].z = 0;
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, tv);
        if ((timer / 24) % 2 == 0) {
            gu_draw_text_centered(216, "PRESS ANY BUTTON", 0xFFFFFFFF, 1, 1);
        }
        gu_draw_text(14, 256, "Ver. 1.0.0", 0xFFCCCCCC);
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
    gu_draw_text(18,  258, widescreen ? "[SELECT] Tela: Full" : "[SELECT] Tela: 4:3", 0xFFCCCCCC);
    gu_draw_text(204, 258, "[X] Jogar", 0xFFFFFFFF);
    gu_draw_text(320, 258, "[O] Tela Inicial", 0xFFCCCCCC);

    if (status_msg && status_msg[0] != 0) {
        gu_draw_rect(40, 226, 400, 18, 0xDD0A0A14);
        gu_draw_text_centered(231, status_msg, 0xFF00FFFF, 1, 1);
    }

    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

void hal_video_draw_gadget(int soul_type, int unlocked, const char* drop_name) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuEnable(GU_BLEND);
    gu_draw_rect(6, 6, 172, 26, 0xCC10101C);
    gu_draw_rect(6, 6, 172, 2, 0xFFCC3399);
    unsigned int orb_col = (soul_type == 1) ? 0xFFEE6622 : ((soul_type == 2) ? 0xFF22CCEE : ((soul_type == 3) ? 0xFFDD44CC : 0xFF3333EE));
    gu_draw_rect(12, 13, 12, 12, 0xFFFFFFFF);
    gu_draw_rect(14, 15, 8, 8, orb_col);
    gu_draw_text(30, 15, unlocked ? drop_name : "???", unlocked ? 0xFFFFFFFF : 0xFFAAAAAA);
    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
}

void hal_video_draw_achievement(const char* title, const char* desc) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuEnable(GU_BLEND);
    gu_draw_rect(250, 8, 222, 34, 0xE0141022);
    gu_draw_rect(250, 8, 222, 2, 0xFF00D7FF);
    gu_draw_text(258, 13, title, 0xFF00D7FF);
    gu_draw_text(258, 26, desc, 0xFFFFFFFF);
    sceGuDisable(GU_BLEND);
    sceGuFinish();
    sceGuSync(0, 0);
}

void hal_video_render_pause_prompt(int selected_yes) {
    sceGuStart(GU_DIRECT, gu_list);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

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

void hal_video_render_frame(const uint16_t* gba_framebuffer, int widescreen) {
    for (int y = 0; y < GBA_HEIGHT; y++) {
        memcpy(&tex_buffer[y * 256], &gba_framebuffer[y * GBA_WIDTH], GBA_WIDTH * sizeof(uint16_t));
    }
    sceKernelDcacheWritebackRange(tex_buffer, 256 * GBA_HEIGHT * sizeof(uint16_t));
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);
    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuTexImage(0, 256, 256, 256, tex_buffer);
    sceGuTexFlush();

    TexVertex* vertices = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    vertices[0].u = 0; vertices[0].v = 0;
    vertices[1].u = GBA_WIDTH; vertices[1].v = GBA_HEIGHT;
    vertices[0].x = widescreen ? 12 : 48; vertices[0].y = 0;
    vertices[1].x = widescreen ? 468 : 432; vertices[1].y = PSP_SCR_HEIGHT;
    vertices[0].z = 0; vertices[1].z = 0;

    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, vertices);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuSwapBuffers();
}

void hal_video_shutdown(void) { sceGuTerm(); }
