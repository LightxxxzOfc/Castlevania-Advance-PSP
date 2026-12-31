#include "gba_runner.h"
#include "hal_video.h"
#include "hal_audio.h"
#include "hal_input.h"
#include "trophies.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <malloc.h>

typedef struct {
    const char* path;
    const void* data;
    size_t size;
    const char* meta;
} RetroGameInfo;

typedef struct {
    struct { unsigned base_width, base_height, max_width, max_height; float aspect_ratio; } geometry;
    struct { double fps; double sample_rate; } timing;
} RetroAvInfo;

typedef void (*RetroLogFn)(int level, const char* fmt, ...);
typedef struct { RetroLogFn log; } RetroLogCallback;

extern void retro_init(void);
extern void retro_deinit(void);
extern void retro_run(void);
extern void retro_reset(void);
extern bool retro_load_game(const RetroGameInfo* info);
extern void retro_unload_game(void);
extern void retro_get_system_av_info(RetroAvInfo* info);
extern void* retro_get_memory_data(unsigned id);
extern size_t retro_get_memory_size(unsigned id);
extern void retro_set_video_refresh(void (*cb)(const void*, unsigned, unsigned, size_t));
extern void retro_set_audio_sample(void (*cb)(int16_t, int16_t));
extern void retro_set_audio_sample_batch(size_t (*cb)(const int16_t*, size_t));
extern void retro_set_input_poll(void (*cb)(void));
extern void retro_set_input_state(int16_t (*cb)(unsigned, unsigned, unsigned, unsigned));
extern void retro_set_environment(bool (*cb)(unsigned, void*));
extern char gba_rom_found_path[];

#define RETRO_MEMORY_SAVE_RAM   0
#define RETRO_MEMORY_SYSTEM_RAM 2

static int current_widescreen = 0;
static uint16_t __attribute__((aligned(64))) frame_conv[256 * GBA_HEIGHT];
static uint16_t keys_now = 0;
static char core_error[64];

static void core_log(int level, const char* fmt, ...) {
    if (level < 3) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(core_error, sizeof(core_error), fmt, ap);
    va_end(ap);
    core_error[strcspn(core_error, "\r\n")] = 0;
}

static void on_video_refresh(const void* data, unsigned width, unsigned height, size_t pitch) {
    (void)width; (void)height;
    if (!data) return;
    int stride = (int)(pitch / 2);
    const uint16_t* src = (const uint16_t*)data;
    for (int y = 0; y < GBA_HEIGHT; y++) {
        const uint32_t* s32 = (const uint32_t*)(src + y * stride);
        uint32_t* d32 = (uint32_t*)(frame_conv + y * 256);
        for (int x = 0; x < GBA_WIDTH / 2; x++) {
            uint32_t v = s32[x];
            d32[x] = ((v & 0x001F001Fu) << 11) | (v & 0x07E007E0u) | ((v >> 11) & 0x001F001Fu);
        }
    }
    hal_video_render_frame(frame_conv, current_widescreen);
}

static int16_t out_block[AUDIO_BUFFER_SAMPLES * 2];
static int out_count = 0;
static uint32_t rs_step = 0x10000, rs_phase = 0;
static int16_t rs_prev_l = 0, rs_prev_r = 0;

static void resample_push(int16_t l, int16_t r) {
    while (rs_phase < 0x10000) {
        int f = (int)(rs_phase >> 2);
        out_block[out_count * 2]     = (int16_t)(rs_prev_l + (((l - rs_prev_l) * f) >> 14));
        out_block[out_count * 2 + 1] = (int16_t)(rs_prev_r + (((r - rs_prev_r) * f) >> 14));
        if (++out_count >= AUDIO_BUFFER_SAMPLES) {
            hal_audio_push_samples(out_block, AUDIO_BUFFER_SAMPLES);
            out_count = 0;
        }
        rs_phase += rs_step;
    }
    rs_phase -= 0x10000;
    rs_prev_l = l;
    rs_prev_r = r;
}

static void on_audio_sample(int16_t left, int16_t right) { resample_push(left, right); }

static size_t on_audio_batch(const int16_t* data, size_t frames) {
    if (data) {
        for (size_t i = 0; i < frames; i++) resample_push(data[i * 2], data[i * 2 + 1]);
    }
    return frames;
}

static void on_input_poll(void) { keys_now = hal_input_poll(); }

static int16_t on_input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)device; (void)index;
    if (port != 0) return 0;
    uint16_t k = keys_now;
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

static bool on_environment(unsigned cmd, void* data) {
    if (!data) return false;
    switch (cmd) {
        case 15: {
            struct { const char* key; const char* value; } *v = data;
            if (v->key && !strcmp(v->key, "gpsp_frameskip")) { v->value = "0"; return true; }
            if (v->key && !strcmp(v->key, "gpsp_bios")) { v->value = "auto"; return true; }
            if (v->key && !strcmp(v->key, "gpsp_boot_mode")) { v->value = "game"; return true; }
            if (v->key && !strcmp(v->key, "gpsp_drc")) { v->value = "enabled"; return true; }
            return false;
        }
        case 16: *(bool*)data = false; return true;
        case 3:  *(bool*)data = true; return true;
        case 10: return true;
        case 9:
        case 31: *(const char**)data = "."; return true;
        case 27: ((RetroLogCallback*)data)->log = core_log; return true;
        default: return false;
    }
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
    SceUID fd = sceIoOpen(rom_loader_get_save_path(game), PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, sram, sz); sceIoClose(fd); }
}

int gba_runner_start(GameIndex game, int* widescreen_flag, volatile int* app_running, char* msg, size_t msg_len) {
    hal_video_free_title();
    current_widescreen = *widescreen_flag;
    core_error[0] = 0;

    retro_set_environment(on_environment);
    retro_set_video_refresh(on_video_refresh);
    retro_set_audio_sample(on_audio_sample);
    retro_set_audio_sample_batch(on_audio_batch);
    retro_set_input_poll(on_input_poll);
    retro_set_input_state(on_input_state);

    char rom_dir[256];
    const char* rom_base = gba_rom_found_path;
    const char* slash = strrchr(gba_rom_found_path, '/');
    if (slash) {
        size_t dlen = (size_t)(slash - gba_rom_found_path);
        if (dlen >= sizeof(rom_dir)) dlen = sizeof(rom_dir) - 1;
        memcpy(rom_dir, gba_rom_found_path, dlen);
        rom_dir[dlen] = 0;
        chdir(rom_dir);
        sceIoChdir(rom_dir);
    }
    RetroGameInfo info = { gba_rom_found_path, gba_rom_buffer, gba_rom_loaded_size, NULL };

    /* O gpSP aloca blocos de 1 MB ate malloc falhar; guarda uma folga para o resto. */
    void* reserve = malloc(2 * 1024 * 1024);
    retro_init();
    free(reserve);

    if (!retro_load_game(&info)) {
        if (core_error[0])
            snprintf(msg, msg_len, "Core: %.43s", core_error);
        else
            snprintf(msg, msg_len, "Erro: retro_load_game recusou a ROM");
        retro_deinit();
        rom_loader_shutdown();
        return -1;
    }

    RetroAvInfo av;
    memset(&av, 0, sizeof(av));
    retro_get_system_av_info(&av);
    double rate = (av.timing.sample_rate > 8000.0) ? av.timing.sample_rate : 32000.0;
    rs_step = (uint32_t)(rate * 65536.0 / (double)PSP_AUDIO_FREQ);
    rs_phase = 0; out_count = 0; rs_prev_l = rs_prev_r = 0;

    hal_audio_init();
    load_sram(game);
    trophies_session_start((int)game,
                           (const uint8_t*)retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM),
                           retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM),
                           gba_rom_buffer, gba_rom_loaded_size);
    hal_video_reset_overlays();

    uint16_t last_keys = 0xFFFF;
    keys_now = 0;

    int paused = 0;
    int pause_yes = 1;

    while (*app_running) {
        if (!paused) {
            retro_run();
            static int tf = 0; if ((++tf & 3) == 0) trophies_frame();
            uint16_t just = keys_now & ~last_keys;
            last_keys = keys_now;

            if ((keys_now & GBA_KEY_START) && (keys_now & GBA_KEY_SELECT) &&
                (just & (GBA_KEY_START | GBA_KEY_SELECT))) {
                paused = 1;
                pause_yes = 1;
                continue;
            }
        } else {
            uint16_t k = hal_input_poll();
            uint16_t just = k & ~last_keys;
            last_keys = k;

            if (just & (GBA_KEY_LEFT | GBA_KEY_RIGHT)) {
                pause_yes = !pause_yes;
            }
            if (just & (GBA_KEY_B | PSP_EXTRA_QUICK_R)) {
                paused = 0;
                continue;
            }
            if (just & GBA_KEY_A) {
                if (pause_yes) {
                    save_sram(game);
                    break;
                } else {
                    paused = 0;
                    continue;
                }
            }
            sceDisplayWaitVblankStart();
            hal_video_render_pause_prompt(pause_yes);
        }
    }

    save_sram(game);
    retro_unload_game();
    retro_deinit();
    hal_audio_shutdown();
    rom_loader_shutdown();
    return 0;
}
