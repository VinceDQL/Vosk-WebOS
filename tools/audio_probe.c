#include <stdio.h>
#include <stdlib.h>
#include <alsa/asoundlib.h>

int main() {
    snd_pcm_t *handle;
    snd_pcm_uframes_t frames = 1024;
    signed char *buffer = malloc(frames * 2);  // 16-bit mono
    int rc;

    rc = snd_pcm_open(&handle, "hw:0,10", SND_PCM_STREAM_CAPTURE, 0);
    if (rc < 0) {
        fprintf(stderr, "ALSA open failed: %s\n", snd_strerror(rc));
        return 1;
    }

    rc = snd_pcm_set_params(handle,
        SND_PCM_FORMAT_S16_LE,
        SND_PCM_ACCESS_RW_INTERLEAVED,
        1,      // channels
        16000,  // rate
        1,      // software resampler
        32768); // period size in usec

    if (rc < 0) {
        fprintf(stderr, "ALSA set_params failed: %s\n", snd_strerror(rc));
        snd_pcm_close(handle);
        return 1;
    }

    printf("Capturing 10 seconds of audio...\n");
    for (int i = 0; i < 160; i++) {
        snd_pcm_sframes_t n = snd_pcm_readi(handle, buffer, frames);
        if (n < 0) {
            n = snd_pcm_recover(handle, n, 0);
            if (n < 0) {
                fprintf(stderr, "Read failed: %s\n", snd_strerror(n));
                break;
            }
        }
        printf("Frame %d: %d samples\n", i, (int)n);
    }

    snd_pcm_close(handle);
    free(buffer);
    printf("Done\n");
    return 0;
}