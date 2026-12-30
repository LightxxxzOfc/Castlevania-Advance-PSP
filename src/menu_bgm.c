#include "menu_bgm.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>
#include <math.h>

#define BGM_SAMPLES 1024
#define MAX_SECONDS 30
#define MAX_SAMPLES_30S (44100 * MAX_SECONDS)
#define FADE_SAMPLES 44100

static volatile int bgm_running = 0;
static volatile int bgm_active = 0;
static volatile int target_game = 0;
static volatile int sfx_type = 0;
static volatile int sfx_pos = 0;
static int current_game = -1;
static SceUID bgm_thread_id = -1;

static const char* theme_names[4] = {
    "theme_cotm.wav",
    "theme_hod.wav",
    "theme_aos.wav",
    "theme_title.wav"
};

static int16_t __attribute__((aligned(64))) mix_buf[2][BGM_SAMPLES * 2];

static SceUID open_theme_wav(int idx) {
    if (idx < 0 || idx >= 4) return -1;
    const char* prefixes[3] = {
        "audio/",
        "ms0:/PSP/GAME/CastlevaniaAdv/audio/",
        "ef0:/PSP/GAME/CastlevaniaAdv/audio/"
    };
    char path[128];
    for (int p = 0; p < 3; p++) {
        strcpy(path, prefixes[p]);
        strcat(path, theme_names[idx]);
        SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
        if (fd >= 0) return fd;
    }
    return -1;
}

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

static void mix_menu_sfx(int16_t* out, int count) {
    int type = sfx_type;
    if (type == 0) return;
    int pos = sfx_pos;
    int dur = (type == 1) ? 3600 : 9000;
    for (int i = 0; i < count; i++) {
        if (pos >= dur) { sfx_type = 0; break; }
        float t = (float)pos / 44100.0f;
        float env = 1.0f - ((float)pos / (float)dur);
        env *= env;
        float val = 0.0f;
        if (type == 1) {
            float f = (pos < 1300) ? 987.77f : 1318.51f;
            val = sinf(6.283185f * f * t) * env * 8500.0f;
        } else {
            val = (sinf(6.283185f * 587.33f * t) + 0.7f * sinf(6.283185f * 880.0f * t) + 0.5f * sinf(6.283185f * 1174.66f * t)) * env * 6000.0f;
        }
        int32_t l = (int32_t)out[i * 2] + (int32_t)val;
        int32_t r = (int32_t)out[i * 2 + 1] + (int32_t)val;
        out[i * 2]     = (l > 32767) ? 32767 : ((l < -32768) ? -32768 : (int16_t)l);
        out[i * 2 + 1] = (r > 32767) ? 32767 : ((r < -32768) ? -32768 : (int16_t)r);
        pos++;
    }
    sfx_pos = pos;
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
        if (!bgm_active && sfx_type == 0) {
            if (fd >= 0) { sceIoClose(fd); fd = -1; }
            if (ch >= 0) { sceAudioChRelease(ch); ch = -1; }
            current_game = -1;
            volume = 0.0f;
            sceKernelDelayThread(20000);
            continue;
        }

        if (ch < 0) {
            ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BGM_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
            if (ch < 0) { sceKernelDelayThread(20000); continue; }
        }

        int16_t* out = mix_buf[buf_idx];
        memset(out, 0, BGM_SAMPLES * 2 * sizeof(int16_t));

        if (bgm_active) {
            if (current_game != target_game) {
                // Fade-out suave antes de trocar de musica (sem corte seco)
                if (fd >= 0 && volume > 0.02f) {
                    volume -= 0.08f;
                    if (volume < 0.0f) volume = 0.0f;
                } else {
                    if (fd >= 0) { sceIoClose(fd); fd = -1; }
                    current_game = target_game;
                    samples_played = 0;
                    volume = 0.0f;
                    fd = open_theme_wav(current_game);
                    if (fd >= 0) {
                        data_offset = find_wav_data_offset(fd);
                        sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                    }
                }
            } else {
                // Ciclo de 30s com fade-in (1.0s) e fade-out (1.0s) suaves
                if (samples_played >= MAX_SAMPLES_30S) {
                    if (fd >= 0) sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                    samples_played = 0;
                    volume = 0.0f;
                } else if (samples_played > (MAX_SAMPLES_30S - FADE_SAMPLES)) {
                    float rem = (float)(MAX_SAMPLES_30S - samples_played) / (float)FADE_SAMPLES;
                    volume = (rem < 0.0f) ? 0.0f : rem;
                } else if (volume < 1.0f) {
                    volume += 0.04f;
                    if (volume > 1.0f) volume = 1.0f;
                }
            }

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
        }

        mix_menu_sfx(out, BGM_SAMPLES);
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

void menu_bgm_play_sfx(int sfx_id) {
    sfx_pos = 0;
    sfx_type = sfx_id;
}

void menu_bgm_stop(void) {
    bgm_active = 0;
    sfx_type = 0;
}

void menu_bgm_shutdown(void) {
    bgm_running = 0;
    if (bgm_thread_id >= 0) {
        sceKernelWaitThreadEnd(bgm_thread_id, NULL);
        bgm_thread_id = -1;
    }
}
