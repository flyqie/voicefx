#include "voicefx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float *makeTone(int rate, int frames, double freq, double amp) {
    const double pi = 3.14159265358979323846;
    float *pcm = (float *)malloc(sizeof(float) * (size_t)frames);
    if (!pcm) return NULL;
    for (int i = 0; i < frames; ++i)
        pcm[i] = (float)(amp * sin(2.0 * pi * freq * (double)i / (double)rate));
    return pcm;
}

static int renderEffect(int effect, int rate, int block, const float *bgm, int bgmFrames) {
    voicefx_ctx *ctx = voicefx_create(rate, block);
    if (!ctx) return 1;

    if (bgm && bgmFrames > 0) voicefx_set_bgm(ctx, bgm, bgmFrames, rate);

    int rc = voicefx_set_effect(ctx, effect, rate);
    if (rc != VOICEFX_OK) {
        fprintf(stderr, "voicefx_set_effect(%d) failed: %s\n", effect, voicefx_error_string(rc));
        voicefx_destroy(ctx);
        return 1;
    }

    const int inFrames = rate * 2;
    const int pad = voicefx_effect_pad_seconds(effect);
    const int total = inFrames + pad * rate;
    float *in = makeTone(rate, inFrames, 220.0, 0.4);
    float *padded = (float *)calloc((size_t)total, sizeof(float));
    if (!in || !padded) {
        free(in);
        free(padded);
        voicefx_destroy(ctx);
        return 1;
    }
    memcpy(padded, in, sizeof(float) * (size_t)inFrames);

    float *out = NULL;
    int outFrames = 0;
    rc = voicefx_render(ctx, padded, total, &out, &outFrames);
    if (rc == VOICEFX_OK) {
        printf("effect %6d %-24s channels=%d pad=%ds -> %d frames\n",
               effect, voicefx_effect_name(effect), voicefx_effect_channels(effect), pad, outFrames);
        voicefx_free(out);
    }

    free(in);
    free(padded);
    voicefx_destroy(ctx);
    return rc == VOICEFX_OK ? 0 : 1;
}

int main(void) {
    const int rate = 22050;
    const int block = 1024;

    printf("effects: %d\n", voicefx_effect_count());
    for (int i = 0; i < voicefx_effect_count(); ++i) {
        voicefx_effect_info info;
        if (voicefx_effect_info_at(i, &info) == VOICEFX_OK)
            printf("  %7d  %-28s ch=%d pad=%ds%s\n", info.id, info.name,
                   info.channels, info.pad_seconds, info.bgm ? "  music" : "");
    }

    int failed = renderEffect(1015, rate, block, NULL, 0);

    const int bgmFrames = rate * 3;
    float *bgm = makeTone(rate, bgmFrames, 110.0, 0.2);
    if (bgm) {
        failed |= renderEffect(2001, rate, block, bgm, bgmFrames);
        free(bgm);
    }
    return failed;
}
