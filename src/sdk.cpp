#include "voicefx.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

#include "voicefx_internal.h"

struct voicefx_ctx {
    voicefx::Engine *eng;
};

namespace {

int copyResult(const std::vector<float> &result, float **out, int *out_frames) {
    float *buf = (float *)std::malloc(result.size() * sizeof(float) + 1);
    if (!buf) return VOICEFX_ERR_NO_MEMORY;
    if (!result.empty()) std::memcpy(buf, result.data(), result.size() * sizeof(float));
    *out = buf;
    *out_frames = (int)result.size();
    return VOICEFX_OK;
}

}

extern "C" {

const char *voicefx_version(void) { return VOICEFX_VERSION_STRING; }

const char *voicefx_error_string(int code) {
    switch (code) {
        case VOICEFX_OK: return "ok";
        case VOICEFX_ERR_INVALID_ARG: return "invalid argument";
        case VOICEFX_ERR_NO_MEMORY: return "allocation failed";
        case VOICEFX_ERR_NOT_SUPPORTED: return "unknown effect";
        default: return "unknown error";
    }
}

voicefx_ctx *voicefx_create(int out_sample_rate, int block_size) {
    if (out_sample_rate <= 0 || block_size <= 0) return nullptr;
    voicefx_ctx *c = new (std::nothrow) voicefx_ctx();
    if (!c) return nullptr;
    c->eng = new (std::nothrow) voicefx::Engine(out_sample_rate, block_size);
    if (!c->eng) {
        delete c;
        return nullptr;
    }
    return c;
}

void voicefx_destroy(voicefx_ctx *ctx) {
    if (!ctx) return;
    delete ctx->eng;
    delete ctx;
}

int voicefx_set_effect(voicefx_ctx *ctx, int effect_id, int source_sample_rate) {
    if (!ctx || !ctx->eng) return VOICEFX_ERR_INVALID_ARG;
    if (source_sample_rate <= 0) return VOICEFX_ERR_INVALID_ARG;
    return ctx->eng->setEffect(effect_id, source_sample_rate) ? VOICEFX_OK : VOICEFX_ERR_NOT_SUPPORTED;
}

int voicefx_set_bgm(voicefx_ctx *ctx, const float *pcm, int frames, int sample_rate) {
    if (!ctx || !ctx->eng) return VOICEFX_ERR_INVALID_ARG;
    if (frames < 0 || sample_rate < 0) return VOICEFX_ERR_INVALID_ARG;
    if (frames == 0 || pcm == nullptr) {
        ctx->eng->clearBgm();
    } else {
        ctx->eng->setBgm(pcm, frames, sample_rate);
    }
    return VOICEFX_OK;
}

int voicefx_set_ir(const float *pcm, int frames, int sample_rate) {
    if (frames < 0 || sample_rate < 0) return VOICEFX_ERR_INVALID_ARG;
    voicefx::setConvolutionIr(pcm, frames, sample_rate);
    return VOICEFX_OK;
}

int voicefx_reset_ir(void) {
    voicefx::resetConvolutionIr();
    return VOICEFX_OK;
}

int voicefx_render(voicefx_ctx *ctx, const float *in, int in_frames, float **out, int *out_frames) {
    if (!ctx || !ctx->eng || !out || !out_frames) return VOICEFX_ERR_INVALID_ARG;
    *out = nullptr;
    *out_frames = 0;
    if (in_frames < 0) return VOICEFX_ERR_INVALID_ARG;
    if (in_frames > 0 && !in) return VOICEFX_ERR_INVALID_ARG;
    std::vector<float> result;
    ctx->eng->render(in, in_frames, result);
    return copyResult(result, out, out_frames);
}

int voicefx_process(int effect_id, const float *in, int in_frames, int in_sample_rate,
                const voicefx_options *options, float **out, int *out_frames) {
    if (!out || !out_frames) return VOICEFX_ERR_INVALID_ARG;
    *out = nullptr;
    *out_frames = 0;
    if (in_frames < 0 || in_sample_rate <= 0) return VOICEFX_ERR_INVALID_ARG;
    if (in_frames > 0 && !in) return VOICEFX_ERR_INVALID_ARG;
    const voicefx::EffectInfo *info = voicefx::findEffect(effect_id);
    if (!info) return VOICEFX_ERR_NOT_SUPPORTED;

    const int out_rate = (options && options->out_sample_rate > 0) ? options->out_sample_rate : in_sample_rate;
    const int block = (options && options->block_size > 0) ? options->block_size : VOICEFX_DEFAULT_BLOCK_SIZE;
    const bool pad = !(options && options->no_pad);

    if (options && options->ir_pcm && options->ir_frames > 0 && options->ir_sample_rate > 0)
        voicefx::setConvolutionIr(options->ir_pcm, options->ir_frames, options->ir_sample_rate);
    else
        voicefx::resetConvolutionIr();

    voicefx_ctx *ctx = voicefx_create(out_rate, block);
    if (!ctx) return VOICEFX_ERR_NO_MEMORY;
    if (options && options->bgm_pcm && options->bgm_frames > 0 && options->bgm_sample_rate > 0)
        ctx->eng->setBgm(options->bgm_pcm, options->bgm_frames, options->bgm_sample_rate);
    else if (options && options->no_bgm)
        ctx->eng->clearBgm();
    const int rc = voicefx_set_effect(ctx, effect_id, in_sample_rate);
    if (rc != VOICEFX_OK) {
        voicefx_destroy(ctx);
        return rc;
    }

    int total = in_frames;
    if (pad) total += info->padSeconds * in_sample_rate;
    std::vector<float> input((size_t)total, 0.0f);
    if (in_frames > 0) std::memcpy(input.data(), in, sizeof(float) * (size_t)in_frames);

    std::vector<float> result;
    ctx->eng->render(input.data(), total, result);
    voicefx_destroy(ctx);
    return copyResult(result, out, out_frames);
}

void voicefx_free(void *p) { std::free(p); }

int voicefx_effect_count(void) { return (int)voicefx::allEffects().size(); }

int voicefx_effect_id_at(int index) {
    const auto &t = voicefx::allEffects();
    if (index < 0 || index >= (int)t.size()) return -1;
    return t[(size_t)index].id;
}

int voicefx_effect_info_at(int index, voicefx_effect_info *info) {
    if (!info) return VOICEFX_ERR_INVALID_ARG;
    const auto &t = voicefx::allEffects();
    if (index < 0 || index >= (int)t.size()) return VOICEFX_ERR_INVALID_ARG;
    const voicefx::EffectInfo &e = t[(size_t)index];
    const voicefx::MusicScore *score = voicefx::findMusicScore(e.id);
    info->id = e.id;
    info->name = e.name;
    info->channels = e.channels;
    info->pad_seconds = e.padSeconds;
    info->is_reverse = e.reverse ? 1 : 0;
    info->is_music = e.music ? 1 : 0;
    info->bgm = score ? score->track : nullptr;
    return VOICEFX_OK;
}

const char *voicefx_effect_name(int effect_id) { return voicefx::effectName(effect_id); }

int voicefx_effect_channels(int effect_id) {
    const voicefx::EffectInfo *e = voicefx::findEffect(effect_id);
    return e ? e->channels : 0;
}

int voicefx_effect_pad_seconds(int effect_id) {
    const voicefx::EffectInfo *e = voicefx::findEffect(effect_id);
    return e ? e->padSeconds : 0;
}

int voicefx_effect_is_reverse(int effect_id) {
    const voicefx::EffectInfo *e = voicefx::findEffect(effect_id);
    return (e && e->reverse) ? 1 : 0;
}

int voicefx_effect_is_music(int effect_id) {
    const voicefx::EffectInfo *e = voicefx::findEffect(effect_id);
    return (e && e->music) ? 1 : 0;
}

const char *voicefx_effect_bgm(int effect_id) {
    const voicefx::MusicScore *sc = voicefx::findMusicScore(effect_id);
    return sc ? sc->track : nullptr;
}

}
