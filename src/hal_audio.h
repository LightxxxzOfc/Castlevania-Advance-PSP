#ifndef HAL_AUDIO_H
#define HAL_AUDIO_H

#include <stdint.h>

// GBA opera nativamente em ~32768 Hz; o PSP exige saída hardware em 44100 Hz
#define PSP_AUDIO_FREQ 44100
#define AUDIO_BUFFER_SAMPLES 1024

void hal_audio_init(void);
void hal_audio_shutdown(void);
void hal_audio_push_samples(const int16_t* stereo_samples, int num_samples);

#endif
cat << 'EOF' > src/hal_audio.c
#include "hal_audio.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>

static int audio_channel = -1;
static int16_t __attribute__((aligned(64))) audio_buf[2][AUDIO_BUFFER_SAMPLES * 2];
static int current_buf = 0;

void hal_audio_init(void) {
    audio_channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AUDIO_BUFFER_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
}

void hal_audio_push_samples(const int16_t* stereo_samples, int num_samples) {
    if (audio_channel < 0 || !stereo_samples) return;

    int count = (num_samples > AUDIO_BUFFER_SAMPLES) ? AUDIO_BUFFER_SAMPLES : num_samples;
    memcpy(audio_buf[current_buf], stereo_samples, count * 2 * sizeof(int16_t));

    if (count < AUDIO_BUFFER_SAMPLES) {
        memset(&audio_buf[current_buf][count * 2], 0, (AUDIO_BUFFER_SAMPLES - count) * 2 * sizeof(int16_t));
    }

    sceAudioOutputPannedBlocking(audio_channel, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, audio_buf[current_buf]);
    current_buf ^= 1;
}

void hal_audio_shutdown(void) {
    if (audio_channel >= 0) {
        sceAudioChRelease(audio_channel);
        audio_channel = -1;
    }
}
