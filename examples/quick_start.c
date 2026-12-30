#include "voicefx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const int rate = 22050;
    const int frames = rate * 2;
    const double pi = 3.14159265358979323846;

    float *in = (float *)malloc(sizeof(float) * (size_t)frames);
    if (!in) return 1;
    for (int i = 0; i < frames; ++i)
        in[i] = (float)(0.4 * sin(2.0 * pi * 220.0 * (double)i / (double)rate));

    float *out = NULL;
    int outFrames = 0;
    int rc = voicefx_process(1003, in, frames, rate, NULL, &out, &outFrames);
    if (rc != VOICEFX_OK) {
        fprintf(stderr, "voicefx_process failed: %s\n", voicefx_error_string(rc));
        free(in);
        return 1;
    }

    printf("effect 1003 (%s): %d frames @ %d Hz -> %d frames\n",
           voicefx_effect_name(1003), frames, rate, outFrames);

    voicefx_free(out);
    free(in);
    return 0;
}
