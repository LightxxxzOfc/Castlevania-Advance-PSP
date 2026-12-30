#include "gba_runner.h"
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"
#include <pspkernel.h>
#include <string.h>
#include <stdio.h>
#include <malloc.h>

extern void retro_init(void);
extern void retro_deinit(void);
extern void retro_reset(void);
extern void retro_run(void);
extern int  retro_load_game(const void* game_info);
extern void retro_unload_game(void);
extern void* retro_get_memory_data(unsigned id);
extern size_t retro_get_memory_size(unsigned id);
extern void retro_set_video_refresh(void (*cb)(const void*, unsigned, unsigned, size_t));
extern void retro_set_audio_sample(void (*cb)(int16_t, int16_t));
extern void retro_set_audio_sample_batch(size_t (*cb)(const int16_t*, size_t));
extern void retro_set_input_poll(void (*cb)(void));
extern void retro_set_input_state(int16_t (*cb)(unsigned, unsigned, unsigned, unsigned));
extern void retro_set_environment(int (*cb)(unsigned, void*));

#define RETRO_MEMORY_SAVE_RAM 0

typedef struct {
    const char* path;
    const void* data;
    size_t size;
    const char* meta;
} RetroGameInfo;

static int current_widescreen = 0;
static uint16_t frame_conv[GBA_WIDTH * GBA_HEIGHT];

static void on_video_refresh(const void* data, unsigned width, unsigned height, size_t pitch) {
    if (!data) return;
    const uint16_t* src = (const uint16_t*)data;
    int stride = (int)(pitch / 2);
    for (unsigned y = 0; y < GBA_HEIGHT && y < height; y++) {
        const uint16_t* row = src + (y * stride);
        uint16_t* dst = &frame_conv[y * GBA_WIDTH];
        for (unsigned x = 0; x < GBA_WIDTH && x < width; x++) {
            uint16_t c = row[x];
            uint16_t r = (c >> 11) & 0x1F;
            uint16_t g = (c >> 6)  & 0x1F;
            uint16_t b = c & 0x1F;
            dst[x] = 0x8000 | (b << 10) | (g << 5) | r;
        }
    }
    hal_video_render_frame(frame_conv, current_widescreen);
}

static void on_audio_sample(int16_t left, int16_t right) {
    int16_t pair[2] = { left, right };
    hal_audio_push_samples(pair, 1);
}

static size_t on_audio_batch(const int16_t* data, size_t frames) {
    if (data && frames > 0) hal_audio_push_samples(data, (int)frames);
    return frames;
}

static void on_input_poll(void) { hal_input_poll(); }

static int16_t on_input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)device; (void)index;
    if (port != 0) return 0;
    uint16_t k = hal_input_poll();
    switch (id) {
        case 0: return (k & GBA_KEY_B) ? 1 : 0;
        case 8: return (k & GBA_KEY_A) ? 1 : 0;
        case 2: return (k & GBA_KEY_SELECT) ? 1 : 0;
        case 3: return (k & GBA_KEY_START) ? 1 : 0;
        case 4: return (k & GBA_KEY_UP) ? 1 : 0;
        case 5: return (k & GBA_KEY_DOWN) ? 1 : 0;
        case 6: return (k & GBA_KEY_LEFT) ? 1 : 0;
        case 7: return (k & GBA_KEY_RIGHT) ? 1 : 0;
        case 10: return (k & GBA_KEY_L) ? 1 : 0;
        case 11: return (k & GBA_KEY_R) ? 1 : 0;
        default: return 0;
    }
}

static int on_environment(unsigned cmd, void* data) {
    unsigned base_cmd = cmd & 0xFFFF;
    if (base_cmd == 10 && data) { *(int*)data = 2; return 1; }
    if (base_cmd == 3 && data)  { *(int*)data = 1; return 1; }
    if ((base_cmd == 9 || base_cmd == 31) && data) { *(const char**)data = "."; return 1; }
    return 0;
}

static void load_sram(GameIndex game) {
    void* sram = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t sz = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!sram || sz == 0) return;
    SceUID fd = sceIoOpen(rom_loader_get_save_path(game), PSP_O_RDONLY, 0777);
    if (fd >= 0) { sceIoRead(fd, sram, sz); sceIoClose(fd); }
}

static void save_sram(GameIndex game) {
    void* sram = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t sz = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!sram || sz == 0) return;
    sceIoMkdir("saves", 0777);
    SceUID fd = sceIoOpen(rom_loader_get_save_path(game), PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, sram, sz); sceIoClose(fd); }
}

void gba_runner_start(GameIndex game, int* widescreen_flag, volatile int* app_running) {
    current_widescreen = *widescreen_flag;
    sceKernelDelayThread(50000);
    hal_audio_init();

    retro_set_environment(on_environment);
    retro_set_video_refresh(on_video_refresh);
    retro_set_audio_sample(on_audio_sample);
    retro_set_audio_sample_batch(on_audio_batch);
    retro_set_input_poll(on_input_poll);
    retro_set_input_state(on_input_state);
    retro_init();

    RetroGameInfo info;
    info.path = "game.gba";
    info.data = gba_rom_buffer;
    info.size = gba_rom_loaded_size;
    info.meta = NULL;

    int ok = retro_load_game(&info);
    rom_loader_shutdown();

    if (!ok) {
        retro_deinit();
        hal_audio_shutdown();
        return;
    }

    load_sram(game);
    int save_counter = 0;

    while (*app_running) {
        uint16_t just = hal_input_just_pressed();
        if (just & PSP_EXTRA_MENU) { save_sram(game); break; }
        if ((hal_input_poll() & GBA_KEY_L) && (just & GBA_KEY_SELECT)) {
            *widescreen_flag = !(*widescreen_flag);
            current_widescreen = *widescreen_flag;
        }
        retro_run();
        if (++save_counter >= 600) { save_sram(game); save_counter = 0; }
    }

    save_sram(game);
    retro_unload_game();
    retro_deinit();
    hal_audio_shutdown();
}

void* memalign_alloc_aligned(size_t boundary, size_t size) { return memalign(boundary, size); }
void memalign_free(void* ptr) { free(ptr); }
