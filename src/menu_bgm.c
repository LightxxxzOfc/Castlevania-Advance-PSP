#include "menu_bgm.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>

#define BGM_SAMPLES 1024
#define MAX_SECONDS 30
#define MAX_SAMPLES_30S (44100 * MAX_SECONDS)

static volatile int bgm_running = 0;
static volatile int bgm_active = 0;
static volatile int target_game = 0;
static int current_game = -1;
static SceUID bgm_thread_id = -1;

static const char* theme_paths[3] = {
    "audio/theme_cotm.wav",
    "audio/theme_hod.wav",
    "audio/theme_aos.wav"
};

static int16_t __attribute__((aligned(64))) mix_buf[2][BGM_SAMPLES * 2];

static SceOff find_wav_data_offset(SceUID fd) {
    uint8_t hdr[512];
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    int n = sceIoRead(fd, hdr, sizeof(hdr));
    for (int i = 12; i + 8 < n; i++) {
        if (hdr[i] == 'd' && hdr[i+1] == 'a' && hdr[i+2] == 't' && hdr[i+3] == 'a') {
            return (SceOff)(i + 8);
        }
    }
    return 44;
}

static int bgm_worker_thread(SceSize args, void* argp) {
    (void)args; (void)argp;
    int ch = -1;
    SceUID fd = -1;
    SceOff data_offset = 44;
    uint32_t samples_played = 0;
    float volume = 0.0f;
    int buf_idx = 0;

    while (bgm_running) {
        if (!bgm_active) {
            if (fd >= 0) { sceIoClose(fd); fd = -1; }
            if (ch >= 0) { sceAudioChRelease(ch); ch = -1; }
            current_game = -1;
            volume = 0.0f;
            sceKernelDelayThread(30000);
            continue;
        }

        if (ch < 0) {
            ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BGM_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
            if (ch < 0) {
                sceKernelDelayThread(30000);
                continue;
            }
        }

        if (current_game != target_game) {
            if (fd >= 0 && volume > 0.05f) {
                volume -= 0.15f;
                if (volume < 0.0f) volume = 0.0f;
            } else {
                if (fd >= 0) { sceIoClose(fd); fd = -1; }
                current_game = target_game;
                samples_played = 0;
                volume = 0.0f;
                if (current_game >= 0 && current_game < 3) {
                    fd = sceIoOpen(theme_paths[current_game], PSP_O_RDONLY, 0777);
                    if (fd >= 0) {
                        data_offset = find_wav_data_offset(fd);
                        sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                    }
                }
            }
        } else {
            if (samples_played >= MAX_SAMPLES_30S) {
                if (fd >= 0) sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                samples_played = 0;
                volume = 0.0f;
            } else if (samples_played > (MAX_SAMPLES_30S - 66150)) {
                float rem = (float)(MAX_SAMPLES_30S - samples_played) / 66150.0f;
                volume = (rem < 0.0f) ? 0.0f : rem;
            } else if (volume < 1.0f) {
                volume += 0.08f;
                if (volume > 1.0f) volume = 1.0f;
            }
        }

        int16_t* out = mix_buf[buf_idx];
        memset(out, 0, BGM_SAMPLES * 2 * sizeof(int16_t));

        if (fd >= 0) {
            int bytes_needed = BGM_SAMPLES * 2 * sizeof(int16_t);
            int r = sceIoRead(fd, out, bytes_needed);
            if (r < bytes_needed) {
                sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                samples_played = 0;
                volume = 0.0f;
            } else {
                samples_played += BGM_SAMPLES;
            }

            int ivol = (int)(volume * 256.0f);
            for (int i = 0; i < BGM_SAMPLES * 2; i++) {
                out[i] = (int16_t)((out[i] * ivol) >> 8);
            }
        }

        sceAudioOutputPannedBlocking(ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out);
        buf_idx ^= 1;
    }

    if (fd >= 0) sceIoClose(fd);
    if (ch >= 0) sceAudioChRelease(ch);
    return 0;
}

void menu_bgm_init(void) {
    if (bgm_running) return;
    bgm_running = 1;
    bgm_active = 0;
    bgm_thread_id = sceKernelCreateThread("menu_bgm_thread", bgm_worker_thread, 0x18, 0x4000, 0, 0);
    if (bgm_thread_id >= 0) sceKernelStartThread(bgm_thread_id, 0, 0);
}

void menu_bgm_set_game(int game_idx) {
    target_game = game_idx;
    bgm_active = 1;
}

void menu_bgm_stop(void) {
    bgm_active = 0;
}

void menu_bgm_shutdown(void) {
    bgm_running = 0;
    if (bgm_thread_id >= 0) {
        sceKernelWaitThreadEnd(bgm_thread_id, NULL);
        bgm_thread_id = -1;
    }
}
