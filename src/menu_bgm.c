#include "menu_bgm.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <math.h>

#define BGM_SAMPLES 4096
#define BLOCK_BYTES (BGM_SAMPLES * 4)
#define RING_BLOCKS 128
#define IO_CHUNK_BYTES 65536
#define LOOP_FADE_BYTES (22050 * 4)

static volatile int bgm_running = 0;
static volatile int bgm_want = 0;
static volatile int bgm_playing = 0;
static volatile int bgm_track = -1;
static volatile int ch_open = 0;
static volatile int sfx_type = 0;
static volatile int sfx_pos = 0;
static volatile unsigned ring_head = 0, ring_tail = 0;
static SceUID out_thread_id = -1, read_thread_id = -1;
static char base_path[192];
static int16_t __attribute__((aligned(64))) ring[RING_BLOCKS][BGM_SAMPLES * 2];
static uint8_t __attribute__((aligned(64))) io_chunk[IO_CHUNK_BYTES];
static int16_t __attribute__((aligned(64))) mix_buf[2][BGM_SAMPLES * 2];

static SceUID open_wav(int track) {
    const char* fname = (track == 3) ? "theme_title.wav" : "theme_awake.wav";
    const char* roots[4] = { base_path, "ms0:/PSP/GAME/CastlevaniaAdv", "ef0:/PSP/GAME/CastlevaniaAdv", "/sdcard/Download/CastlevaniaAdv" };
    char full[256];
    for (int r = 0; r < 4; r++) {
        if (!roots[r][0]) continue;
        snprintf(full, sizeof(full), "%s/audio/%s", roots[r], fname);
        SceUID fd = sceIoOpen(full, PSP_O_RDONLY, 0777);
        if (fd >= 0) return fd;
    }
    return -1;
}

static void parse_wav(SceUID fd, int* offset, int* length, int* rate) {
    uint8_t hdr[512];
    int total = (int)sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    int n = sceIoRead(fd, hdr, sizeof(hdr));
    *offset = 44;
    *length = total - 44;
    *rate = 44100;
    for (int i = 12; i + 8 <= n; i++) {
        int len = hdr[i+4] | (hdr[i+5] << 8) | (hdr[i+6] << 16) | (hdr[i+7] << 24);
        if (memcmp(&hdr[i], "fmt ", 4) == 0 && i + 16 <= n) {
            int sr = hdr[i+12] | (hdr[i+13] << 8) | (hdr[i+14] << 16) | (hdr[i+15] << 24);
            if (sr > 8000 && sr <= 48000) *rate = sr;
        } else if (memcmp(&hdr[i], "data", 4) == 0) {
            *offset = i + 8;
            *length = (len > 0 && len <= total - *offset) ? len : total - *offset;
            break;
        }
    }
    *length &= ~3;
}

static void apply_loop_fade(int16_t* buf, int pos, int len, int step_bytes) {
    for (int i = 0; i < BGM_SAMPLES; i++) {
        int p = pos + i * step_bytes;
        int edge = (p < len - p) ? p : len - p;
        if (edge >= LOOP_FADE_BYTES) continue;
        int g = (edge <= 0) ? 0 : (edge / (LOOP_FADE_BYTES / 256));
        buf[i * 2]     = (int16_t)((buf[i * 2] * g) >> 8);
        buf[i * 2 + 1] = (int16_t)((buf[i * 2 + 1] * g) >> 8);
    }
}

static int reader_thread(SceSize args, void* argp) {
    (void)args; (void)argp;
    SceUID fd = -1;
    int offset = 44, length = 0, pos = 0, rate = 44100, cur_track = -1;

    while (bgm_running) {
        int target = bgm_track;
        if (!bgm_want && !bgm_playing) {
            if (fd >= 0) { sceIoClose(fd); fd = -1; }
            ring_head = ring_tail = 0;
            cur_track = -1;
            sceKernelDelayThread(15000);
            continue;
        }
        if (fd >= 0 && target != cur_track) {
            sceIoClose(fd);
            fd = -1;
            ring_head = ring_tail = 0;
        }
        if (fd < 0) {
            cur_track = target;
            fd = open_wav(cur_track);
            if (fd < 0) { sceKernelDelayThread(150000); continue; }
            parse_wav(fd, &offset, &length, &rate);
            sceIoLseek(fd, offset, PSP_SEEK_SET);
            pos = 0;
        }
        int free_blocks = (int)(RING_BLOCKS - (ring_head - ring_tail));
        if (free_blocks < 16 || length <= 0) {
            sceKernelDelayThread(15000);
            continue;
        }
        int step = (rate <= 24000) ? (BLOCK_BYTES / 2) : BLOCK_BYTES;
        int max_blocks = free_blocks;
        if (max_blocks > (IO_CHUNK_BYTES / step)) max_blocks = IO_CHUNK_BYTES / step;
        int want = max_blocks * step;
        if (want > length - pos) want = length - pos;
        int got = sceIoRead(fd, io_chunk, want);
        if (got <= 0) {
            pos = 0;
            sceIoLseek(fd, offset, PSP_SEEK_SET);
            sceKernelDelayThread(5000);
            continue;
        }
        int off = 0;
        while (off < got && (ring_head - ring_tail) < RING_BLOCKS) {
            int16_t* dst = ring[ring_head % RING_BLOCKS];
            int chunk = (got - off < step) ? (got - off) : step;
            if (rate <= 24000) {
                const int16_t* s = (const int16_t*)(io_chunk + off);
                int pairs = chunk / 4;
                for (int i = 0; i < BGM_SAMPLES / 2; i++) {
                    int16_t l = (i < pairs) ? s[i * 2] : 0;
                    int16_t r = (i < pairs) ? s[i * 2 + 1] : 0;
                    dst[i * 4] = l; dst[i * 4 + 1] = r;
                    dst[i * 4 + 2] = l; dst[i * 4 + 3] = r;
                }
                apply_loop_fade(dst, pos + off, length, 2);
            } else {
                memcpy(dst, io_chunk + off, chunk);
                if (chunk < BLOCK_BYTES) memset((uint8_t*)dst + chunk, 0, BLOCK_BYTES - chunk);
                apply_loop_fade(dst, pos + off, length, 4);
            }
            off += chunk;
            ring_head++;
        }
        pos += got;
        if (pos >= length) {
            pos = 0;
            sceIoLseek(fd, offset, PSP_SEEK_SET);
        }
    }
    if (fd >= 0) sceIoClose(fd);
    return 0;
}

static void mix_menu_sfx(int16_t* out, int count) {
    int type = sfx_type;
    if (type == 0) return;
    int pos = sfx_pos, dur = (type == 1) ? 6800 : 17600;
    for (int i = 0; i < count; i++) {
        if (pos >= dur) { sfx_type = 0; break; }
        float t = (float)pos / 44100.0f, env = 1.0f - ((float)pos / (float)dur);
        env *= env;
        float val = (type == 1)
            ? sinf(6.283185f * ((pos < 2500) ? 987.77f : 1318.51f) * t) * env * 8000.0f
            : (sinf(6.283185f * 587.33f * t) + 0.7f * sinf(6.283185f * 880.0f * t) + 0.5f * sinf(6.283185f * 1174.66f * t)) * env * 5800.0f;
        int32_t l = (int32_t)out[i * 2] + (int32_t)val, r = (int32_t)out[i * 2 + 1] + (int32_t)val;
        out[i * 2]     = (l > 32767) ? 32767 : ((l < -32768) ? -32768 : (int16_t)l);
        out[i * 2 + 1] = (r > 32767) ? 32767 : ((r < -32768) ? -32768 : (int16_t)r);
        pos++;
    }
    sfx_pos = pos;
}

static int output_thread(SceSize args, void* argp) {
    (void)args; (void)argp;
    int ch = -1, idx = 0, vol = 0;

    while (bgm_running) {
        if (bgm_want) bgm_playing = 1;
        if (!bgm_playing && sfx_type == 0) {
            if (ch >= 0) { sceAudioChRelease(ch); ch = -1; }
            ch_open = 0;
            sceKernelDelayThread(15000);
            continue;
        }
        if (ch < 0) {
            ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BGM_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
            if (ch < 0) { sceKernelDelayThread(20000); continue; }
            ch_open = 1;
        }
        int16_t* out = mix_buf[idx];
        memset(out, 0, BGM_SAMPLES * 4);
        if (bgm_playing) {
            int buffered = (int)(ring_head - ring_tail);
            int has = (vol == 0) ? (buffered >= 16) : (buffered > 0);
            if (bgm_want) { if (has && vol < 256) { vol += 16; if (vol > 256) vol = 256; } }
            else { vol -= 32; if (vol < 0) vol = 0; }
            if (has) {
                const int16_t* src = ring[ring_tail % RING_BLOCKS];
                for (int i = 0; i < BGM_SAMPLES * 2; i++) out[i] = (int16_t)((src[i] * vol) >> 8);
                ring_tail++;
            }
            if (!bgm_want && vol == 0) bgm_playing = 0;
        }
        mix_menu_sfx(out, BGM_SAMPLES);
        sceAudioOutputPannedBlocking(ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, out);
        idx ^= 1;
    }
    if (ch >= 0) sceAudioChRelease(ch);
    ch_open = 0;
    return 0;
}

void menu_bgm_init(void) {
    if (bgm_running) return;
    if (!getcwd(base_path, sizeof(base_path))) base_path[0] = 0;
    bgm_running = 1;
    read_thread_id = sceKernelCreateThread("bgm_reader", reader_thread, 0x1E, 0x4000, PSP_THREAD_ATTR_USER, 0);
    if (read_thread_id >= 0) sceKernelStartThread(read_thread_id, 0, 0);
    out_thread_id = sceKernelCreateThread("bgm_output", output_thread, 0x18, 0x4000, PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU, 0);
    if (out_thread_id >= 0) sceKernelStartThread(out_thread_id, 0, 0);
}

void menu_bgm_set_game(int game_idx) {
    bgm_track = (game_idx == 3) ? 3 : 0;
    bgm_want = 1;
}

void menu_bgm_play_sfx(int sfx_id) { sfx_pos = 0; sfx_type = sfx_id; }

void menu_bgm_stop(void) {
    bgm_want = 0;
    for (int i = 0; i < 100 && (ch_open || bgm_playing); i++) sceKernelDelayThread(10000);
    sfx_type = 0;
}

void menu_bgm_shutdown(void) {
    bgm_want = 0;
    bgm_running = 0;
    if (out_thread_id >= 0) { sceKernelWaitThreadEnd(out_thread_id, NULL); out_thread_id = -1; }
    if (read_thread_id >= 0) { sceKernelWaitThreadEnd(read_thread_id, NULL); read_thread_id = -1; }
}
