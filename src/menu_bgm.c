#include "menu_bgm.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>
#include <math.h>

#define BGM_SAMPLES 1024

static volatile int bgm_running = 0;
static volatile int bgm_active = 0;
static volatile int sfx_type = 0;
static volatile int sfx_pos = 0;
static SceUID bgm_thread_id = -1;
static int16_t __attribute__((aligned(64))) mix_buf[2][BGM_SAMPLES * 2];

static SceUID open_universal_wav(void) {
    const char* paths[6] = {
        "audio/theme_title.wav",
        "ms0:/PSP/GAME/CastlevaniaAdv/audio/theme_title.wav",
        "ef0:/PSP/GAME/CastlevaniaAdv/audio/theme_title.wav",
        "audio/theme_aos.wav",
        "ms0:/PSP/GAME/CastlevaniaAdv/audio/theme_aos.wav",
        "ef0:/PSP/GAME/CastlevaniaAdv/audio/theme_aos.wav"
    };
    for (int i = 0; i < 6; i++) {
        SceUID fd = sceIoOpen(paths[i], PSP_O_RDONLY, 0777);
        if (fd >= 0) return fd;
    }
    return -1;
}

static SceOff find_wav_data_offset(SceUID fd) {
    uint8_t hdr[512];
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    int n = sceIoRead(fd, hdr, sizeof(hdr));
    for (int i = 12; i + 8 < n; i++) {
        if (hdr[i] == 'd' && hdr[i+1] == 'a' && hdr[i+2] == 't' && hdr[i+3] == 'a') return (SceOff)(i + 8);
    }
    return 44;
}

static void mix_menu_sfx(int16_t* out, int count) {
    int type = sfx_type;
    if (type == 0) return;
    int pos = sfx_pos, dur = (type == 1) ? 3400 : 8800;
    for (int i = 0; i < count; i++) {
        if (pos >= dur) { sfx_type = 0; break; }
        float t = (float)pos / 44100.0f;
        float env = 1.0f - ((float)pos / (float)dur);
        env *= env;
        float val = (type == 1)
            ? sinf(6.283185f * ((pos < 1250) ? 987.77f : 1318.51f) * t) * env * 8000.0f
            : (sinf(6.283185f * 587.33f * t) + 0.7f * sinf(6.283185f * 880.0f * t) + 0.5f * sinf(6.283185f * 1174.66f * t)) * env * 5800.0f;
        int32_t l = (int32_t)out[i * 2] + (int32_t)val, r = (int32_t)out[i * 2 + 1] + (int32_t)val;
        out[i * 2]     = (l > 32767) ? 32767 : ((l < -32768) ? -32768 : (int16_t)l);
        out[i * 2 + 1] = (r > 32767) ? 32767 : ((r < -32768) ? -32768 : (int16_t)r);
        pos++;
    }
    sfx_pos = pos;
}

static int bgm_worker_thread(SceSize args, void* argp) {
    (void)args; (void)argp;
    int ch = -1, buf_idx = 0;
    SceUID fd = -1;
    SceOff data_offset = 44, total_size = 0;
    float volume = 0.0f;

    while (bgm_running) {
        if (!bgm_active && sfx_type == 0) {
            if (fd >= 0) { sceIoClose(fd); fd = -1; }
            if (ch >= 0) { sceAudioChRelease(ch); ch = -1; }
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
            if (fd < 0) {
                fd = open_universal_wav();
                if (fd >= 0) {
                    total_size = sceIoLseek(fd, 0, PSP_SEEK_END);
                    data_offset = find_wav_data_offset(fd);
                    sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                    volume = 0.0f;
                }
            }
            if (fd >= 0) {
                SceOff rem_bytes = total_size - sceIoLseek(fd, 0, PSP_SEEK_CUR);
                if (rem_bytes < 264600 && total_size > 529200) {
                    float f = (float)rem_bytes / 264600.0f;
                    volume = (f < 0.0f) ? 0.0f : f;
                } else if (volume < 1.0f) {
                    volume += 0.03f;
                    if (volume > 1.0f) volume = 1.0f;
                }
                int bytes_needed = BGM_SAMPLES * 2 * sizeof(int16_t);
                if (sceIoRead(fd, out, bytes_needed) < bytes_needed) {
                    sceIoLseek(fd, data_offset, PSP_SEEK_SET);
                    volume = 0.0f;
                }
                int ivol = (int)(volume * 256.0f);
                for (int i = 0; i < BGM_SAMPLES * 2; i++) out[i] = (int16_t)((out[i] * ivol) >> 8);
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
    bgm_running = 1; bgm_active = 0;
    bgm_thread_id = sceKernelCreateThread("menu_bgm_thread", bgm_worker_thread, 0x18, 0x4000, 0, 0);
    if (bgm_thread_id >= 0) sceKernelStartThread(bgm_thread_id, 0, 0);
}
void menu_bgm_set_game(int game_idx) { (void)game_idx; bgm_active = 1; }
void menu_bgm_play_sfx(int sfx_id) { sfx_pos = 0; sfx_type = sfx_id; }
void menu_bgm_stop(void) { bgm_active = 0; sfx_type = 0; }
void menu_bgm_shutdown(void) {
    bgm_running = 0;
    if (bgm_thread_id >= 0) { sceKernelWaitThreadEnd(bgm_thread_id, NULL); bgm_thread_id = -1; }
}
