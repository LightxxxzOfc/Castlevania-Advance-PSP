/* titulo por streaming: 1 frame por vez, sem alocar 20MB */
#define T_BYTES (320*180*2)
static uint16_t __attribute__((aligned(64))) title_tex[512*180];
static uint16_t __attribute__((aligned(64))) title_raw[320*180];
static SceUID title_fd = -1;
static int title_ram_frames = 0, title_tried = 0, title_cur = -1, last_ws = 0;

static const uint16_t* get_title_frame_ptr(int idx) {
    if (title_fd < 0 && !title_tried) {
        const char* paths[4] = { "audio/title_anim.bin",
            "ms0:/PSP/GAME/CastlevaniaAdv/audio/title_anim.bin",
            "ef0:/PSP/GAME/CastlevaniaAdv/audio/title_anim.bin",
            "/sdcard/Download/CastlevaniaAdv/audio/title_anim.bin" };
        title_tried = 1;
        for (int i = 0; i < 4 && title_fd < 0; i++) title_fd = sceIoOpen(paths[i], PSP_O_RDONLY, 0777);
        if (title_fd >= 0) title_ram_frames = (int)(sceIoLseek(title_fd, 0, PSP_SEEK_END) / T_BYTES);
    }
    if (title_fd < 0 || title_ram_frames <= 0) return NULL;
    if (idx >= title_ram_frames) idx = title_ram_frames - 1;
    if (idx < 0) idx = 0;
    if (idx != title_cur) {
        sceIoLseek(title_fd, (SceOff)idx * T_BYTES, PSP_SEEK_SET);
        if (sceIoRead(title_fd, title_raw, T_BYTES) == T_BYTES) {
            for (int y = 0; y < 180; y++) memcpy(&title_tex[y * 512], &title_raw[y * 320], 640);
            sceKernelDcacheWritebackRange(title_tex, sizeof(title_tex));
            title_cur = idx;
        }
    }
    return title_cur >= 0 ? title_tex : NULL;
}

void hal_video_free_title(void) {
    if (title_fd >= 0) sceIoClose(title_fd);
    title_fd = -1; title_ram_frames = 0; title_tried = 0; title_cur = -1;
}

static void draw_last_frame(void) {
    sceGuDisable(GU_BLEND);
    sceGuClearColor(0xFF000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5551, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuTexImage(0, 256, 256, 256, tex_buffer);
    sceGuTexFlush();
    TexVertex* v = (TexVertex*)sceGuGetMemory(2 * sizeof(TexVertex));
    v[0].u = 0; v[0].v = 0; v[0].x = last_ws ? 12 : 48; v[0].y = 0; v[0].z = 0;
    v[1].u = GBA_WIDTH; v[1].v = GBA_HEIGHT; v[1].x = last_ws ? 468 : 432; v[1].y = PSP_SCR_HEIGHT; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuEnable(GU_BLEND);
}

