#include "voicefx.h"
#include "../src/pitch_fft.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static int gFailures = 0;
#define CHECK(cond, ...) do { \
    if (!(cond)) { std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } \
} while (0)

static std::vector<float> makeTestSignal(int sr, int frames) {
    std::vector<float> v((size_t)frames);
    uint32_t seed = 12345;
    for (int i = 0; i < frames; ++i) {
        const double t = (double)i / (double)sr;
        const double s = 0.35 * std::sin(2.0 * 3.14159265358979 * 220.0 * t)
                       + 0.15 * std::sin(2.0 * 3.14159265358979 * 660.0 * t);
        seed = seed * 1664525u + 1013904223u;
        const double n = ((double)(seed >> 8) / 16777216.0 - 0.5) * 0.05;
        v[(size_t)i] = (float)(s + n);
    }
    return v;
}

static bool allFinite(const float *p, int n) {
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(p[i])) return false;
    return true;
}

static double rms(const float *p, int from, int to) {
    if (to <= from) return 0.0;
    double acc = 0.0;
    for (int i = from; i < to; ++i) acc += (double)p[i] * (double)p[i];
    return std::sqrt(acc / (double)(to - from));
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const int sr = 8000;
    const int frames = sr * 2;
    std::vector<float> sig = makeTestSignal(sr, frames);
    const int block = 1024;

    int tested = 0;
    const int nEffects = voicefx_effect_count();
    for (int ei = 0; ei < nEffects; ++ei) {
        const int id = voicefx_effect_id_at(ei);
        voicefx_ctx *ctx = voicefx_create(sr, block);
        CHECK(ctx != nullptr, "voicefx_create");
        if (!ctx) continue;

        std::vector<float> bgm;
        if (voicefx_effect_is_music(id)) {
            bgm.assign((size_t)sr * 3, 0.0f);
            for (size_t i = 0; i < bgm.size(); ++i)
                bgm[i] = (float)(0.2 * std::sin(2.0 * 3.14159265358979 * 110.0 * (double)i / (double)sr));
            voicefx_set_bgm(ctx, bgm.data(), (int)bgm.size(), sr);
            CHECK(voicefx_effect_bgm(id) != nullptr, "music effect %d has bgm asset", id);
        }
        if (id == 1039 || id == 1040 || id == 1045) {
            std::vector<float> ir((size_t)sr / 2);
            for (size_t i = 0; i < ir.size(); ++i)
                ir[i] = (float)(std::exp(-(double)i / (double)sr * 10.0) * 0.3 * std::sin((double)i * 0.7));
            voicefx_set_ir(ir.data(), (int)ir.size(), sr);
        }

        int rc = voicefx_set_effect(ctx, id, sr);
        CHECK(rc == VOICEFX_OK, "set_effect(%d) rc=%d", id, rc);
        if (rc != VOICEFX_OK) { voicefx_destroy(ctx); continue; }

        std::vector<float> in = sig;
        const int pad = voicefx_effect_pad_seconds(id);
        in.resize(in.size() + (size_t)pad * (size_t)sr, 0.0f);

        float *out = nullptr;
        int outFrames = 0;
        rc = voicefx_render(ctx, in.data(), (int)in.size(), &out, &outFrames);
        CHECK(rc == VOICEFX_OK, "render(%d) rc=%d", id, rc);
        CHECK(out != nullptr && outFrames > 0, "effect %d produced no output", id);
        CHECK(outFrames % block == 0, "effect %d output %d not multiple of block %d", id, outFrames, block);
        if (out && outFrames > 0) {
            CHECK(allFinite(out, outFrames), "effect %d produced non-finite samples", id);
            const double level = rms(out, 0, outFrames);
            const double head = rms(out, 0, std::min(outFrames, sr));
            const bool hpSilentAt8k = (id == 1012 || id == 1046);
            if (!hpSilentAt8k)
        CHECK(level > 1e-4 || head > 1e-4, "effect %d is silent (rms=%g)", id, level);
            CHECK(level < 5.0, "effect %d is unexpectedly loud (rms=%g)", id, level);
        }
        std::printf("effect %7d %-28s out=%7d frames (%6.2f s) rms=%.4f\n", id, voicefx_effect_name(id),
                    outFrames, (double)outFrames / (double)sr, out ? rms(out, 0, outFrames) : 0.0);
        voicefx_free(out);
        voicefx_destroy(ctx);
        ++tested;
    }
    CHECK(tested > 50, "too few effects tested: %d", tested);

    {
        voicefx_ctx *ctx = voicefx_create(sr, block);
        CHECK(voicefx_set_effect(ctx, 1001, sr) == VOICEFX_OK, "set_effect(1001)");
        float *out = nullptr;
        int outFrames = 0;
        CHECK(voicefx_render(ctx, sig.data(), (int)sig.size(), &out, &outFrames) == VOICEFX_OK, "render(1001)");
        CHECK(outFrames == 17 * block, "effect 1001 length %d != %d", outFrames, 17 * block);
        double err = 0.0;
        for (int i = 0; i < frames; ++i) err += std::fabs(out[i] - sig[(size_t)i]);
        err /= frames;
        CHECK(err < 1e-3, "effect 1001 passthrough error %g", err);
        CHECK(std::fabs(out[frames + 10]) < 1e-6f, "effect 1001 tail not silent");
        voicefx_free(out);
        voicefx_destroy(ctx);
    }

        {
        voicefx_ctx *ctx = voicefx_create(sr, block);
        CHECK(voicefx_set_effect(ctx, 1008, sr) == VOICEFX_OK, "set_effect(1008)");
        float *out = nullptr;
        int outFrames = 0;
        CHECK(voicefx_render(ctx, sig.data(), (int)sig.size(), &out, &outFrames) == VOICEFX_OK, "render(1008)");
        CHECK(outFrames == 17 * block, "effect 1008 length %d != %d", outFrames, 17 * block);
        CHECK(std::fabs(out[0] - sig[(size_t)frames - 1]) < 0.1f, "1008 first sample %g vs %g", out[0], sig[(size_t)frames - 1]);
        CHECK(std::fabs(out[frames - 1] - sig[0]) < 0.1f, "1008 last sample %g vs %g", out[frames - 1], sig[0]);
        voicefx_free(out);
        voicefx_destroy(ctx);
    }

        {
        voicefx_ctx *ctx = voicefx_create(sr, block);
        CHECK(voicefx_set_effect(ctx, 1005, sr) == VOICEFX_OK, "set_effect(1005)");
        float *out = nullptr;
        int outFrames = 0;
        CHECK(voicefx_render(ctx, sig.data(), (int)sig.size(), &out, &outFrames) == VOICEFX_OK, "render(1005)");
            CHECK(outFrames == 9 * block, "effect 1005 length %d != %d", outFrames, 9 * block);
        voicefx_free(out);
        voicefx_destroy(ctx);
    }

        {
        voicefx_ctx *ctx = voicefx_create(22050, 1024);
        CHECK(voicefx_set_effect(ctx, 1047, 22050) == VOICEFX_OK, "set_effect(1047)");
        std::vector<float> in(22050, 0.0f);
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = (float)(0.3 * std::sin(2.0 * 3.14159265358979 * 440.0 * (double)i / 22050.0));
        float *out = nullptr;
        int outFrames = 0;
        CHECK(voicefx_render(ctx, in.data(), (int)in.size(), &out, &outFrames) == VOICEFX_OK, "render(1047)");
        const double level = rms(out, 0, outFrames);
        std::printf("vocoder 1047 rms=%.4f (out %d)\n", level, outFrames);
        CHECK(level > 1e-3, "vocoder output too quiet: %g", level);
        voicefx_free(out);
        voicefx_destroy(ctx);
    }

    {
        static float cosTab[8192];
        for (int i = 0; i < 8192; ++i) cosTab[i] = std::cos((float)i * 0.0001917476038215682f);
        auto cosLookup = [&](float x) {
            int v = (int)(x * 32768.0f); if (v < 0) v = -v;
            uint32_t idx = (uint32_t)v & 0x7FFFu;
            switch (idx >> 13) {
                case 0: return cosTab[idx];
                case 1: return -cosTab[0x3FFF - idx];
                case 2: return -cosTab[idx - 0x4000];
                default: return cosTab[idx ^ 0x7FFF];
            }
        };
        const int sizes[] = {256, 512, 1024, 2048, 4096};
        for (int N : sizes) {
            std::vector<float> tw((size_t)(N / 2), 0.0f);
            const int q = N >> 2;
            tw[0] = 1.0f; tw[1] = 0.0f;
            tw[(size_t)q] = cosTab[4096]; tw[(size_t)q + 1] = cosTab[4096];
            for (int pairIndex = 2; pairIndex < q; pairIndex += 2) {
                const float x = ((float)pairIndex * 0.125f) / (float)q;
                const float c = cosLookup(x), sn = cosLookup(x + -0.25f);
                tw[(size_t)pairIndex] = c; tw[(size_t)pairIndex + 1] = sn;
                tw[(size_t)(N / 2 - pairIndex)] = sn; tw[(size_t)(N / 2 - pairIndex) + 1] = c;
            }
            std::vector<int> scratch(4096, 0);
            voicefx::pitch_fft::digitReversePlain(tw.data(), N / 2, scratch.data());
            std::vector<float> orig((size_t)(2 * N)), d((size_t)(2 * N));
            uint32_t st = 999u + (uint32_t)N;
            for (int i = 0; i < 2 * N; ++i) {
                st = st * 1664525u + 1013904223u;
                orig[(size_t)i] = ((float)(int32_t)st) * (1.0f / 2147483648.0f);
            }
            d = orig;
            voicefx::pitch_fft::forward(d.data(), tw.data(), scratch.data(), N);
            voicefx::pitch_fft::inverse(d.data(), tw.data(), scratch.data(), N);
            double maxErr = 0.0, maxIn = 0.0;
            for (int i = 0; i < 2 * N; ++i) {
                const double e = std::fabs((double)d[(size_t)i] - (double)N * (double)orig[(size_t)i]);
                if (e > maxErr) maxErr = e;
                if (std::fabs((double)N * orig[(size_t)i]) > maxIn) maxIn = std::fabs((double)N * orig[(size_t)i]);
            }
            CHECK(maxErr <= 1e-4 * maxIn, "pitch_fft roundtrip N=%d relErr=%g", N, maxErr / maxIn);
        }
    }

        CHECK(voicefx_effect_channels(1040) == 2, "channels(1040)");
    CHECK(voicefx_effect_channels(1045) == 3, "channels(1045)");
    CHECK(voicefx_effect_pad_seconds(1022) == 3, "pad(1022)");
    CHECK(voicefx_effect_pad_seconds(2005) == 3, "pad(2005)");
    CHECK(voicefx_effect_pad_seconds(1002) == 0, "pad(1002)");
    CHECK(voicefx_effect_is_reverse(1008) == 1, "reverse(1008)");
    CHECK(voicefx_effect_pad_seconds(2006) == 0, "pad(2006)");
    CHECK(voicefx_effect_pad_seconds(2008) == 0, "pad(2008)");
    CHECK(std::strcmp(voicefx_effect_bgm(2001), "track_01") == 0, "bgm(2001)");
    CHECK(std::strcmp(voicefx_effect_bgm(2009), "track_09") == 0, "bgm(2009)");
    CHECK(voicefx_set_effect(nullptr, 0, sr) == VOICEFX_ERR_INVALID_ARG, "null ctx");

    {
        std::vector<float> in(8000, 0.0f);
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = (float)(0.3 * std::sin(2.0 * 3.14159265358979 * 440.0 * (double)i / 8000.0));
        float *streamOut = nullptr;
        int streamFrames = 0;
        voicefx_ctx *ctx = voicefx_create(8000, 256);
        CHECK(ctx != nullptr, "sdk stream create");
        CHECK(voicefx_set_effect(ctx, 1003, 8000) == VOICEFX_OK, "sdk stream set_effect(1003)");
        std::vector<float> padded = in;
        padded.resize(padded.size() + (size_t)voicefx_effect_pad_seconds(1003) * 8000, 0.0f);
        CHECK(voicefx_render(ctx, padded.data(), (int)padded.size(), &streamOut, &streamFrames) == VOICEFX_OK,
              "sdk stream render(1003)");
        voicefx_destroy(ctx);

        float *procOut = nullptr;
        int procFrames = 0;
        voicefx_options opts{};
        opts.out_sample_rate = 8000;
        opts.block_size = 256;
        CHECK(voicefx_process(1003, in.data(), (int)in.size(), 8000, &opts, &procOut, &procFrames) == VOICEFX_OK,
              "voicefx_process(1003)");
        CHECK(procFrames == streamFrames, "voicefx_process length %d vs %d", procFrames, streamFrames);
        if (procFrames == streamFrames && procOut && streamOut) {
            bool same = true;
            for (int i = 0; i < procFrames; ++i)
                if (procOut[i] != streamOut[i]) { same = false; break; }
            CHECK(same, "voicefx_process differs from streaming render");
        }
        voicefx_free(procOut);
        voicefx_free(streamOut);

        voicefx_options noPad{};
        noPad.no_pad = 1;
        noPad.block_size = 256;
        float *npOut = nullptr;
        int npFrames = 0;
        CHECK(voicefx_process(1003, in.data(), (int)in.size(), 8000, &noPad, &npOut, &npFrames) == VOICEFX_OK,
              "voicefx_process no_pad");
        CHECK(npFrames > 0 && npFrames < procFrames, "voicefx_process no_pad length %d", npFrames);
        voicefx_free(npOut);

        CHECK(voicefx_process(9999, in.data(), (int)in.size(), 8000, nullptr, &procOut, &procFrames) == VOICEFX_ERR_NOT_SUPPORTED,
              "voicefx_process unknown id");
        CHECK(procOut == nullptr && procFrames == 0, "voicefx_process failure output");
        CHECK(std::strcmp(voicefx_error_string(VOICEFX_ERR_NOT_SUPPORTED), "unknown effect") == 0, "error_string unsupported");
        CHECK(std::strcmp(voicefx_error_string(VOICEFX_OK), "ok") == 0, "error_string ok");

        voicefx_effect_info info{};
        bool foundInfo = false;
        for (int i = 0; i < nEffects; ++i) {
            if (voicefx_effect_info_at(i, &info) != VOICEFX_OK) continue;
            if (info.id == 2001) {
                foundInfo = true;
                CHECK(info.name && std::strcmp(info.name, "vf_music_01") == 0, "info name");
                CHECK(info.is_music == 1, "info music flag");
                CHECK(info.bgm && std::strcmp(info.bgm, "track_01") == 0, "info bgm");
                CHECK(info.channels == 1, "info channels");
            }
        }
        CHECK(foundInfo, "effect info for 2001");
        CHECK(voicefx_effect_info_at(-1, &info) == VOICEFX_ERR_INVALID_ARG, "effect info negative index");
        CHECK(voicefx_effect_info_at(nEffects, &info) == VOICEFX_ERR_INVALID_ARG, "effect info out of range");
        CHECK(voicefx_effect_info_at(0, nullptr) == VOICEFX_ERR_INVALID_ARG, "effect info null");
        CHECK(voicefx_reset_ir() == VOICEFX_OK, "reset_ir");
    }

    {
        std::vector<float> silence(8192, 0.0f);
        voicefx_ctx *ctx = voicefx_create(22050, 1024);
        CHECK(ctx != nullptr, "builtin bgm ctx");
        CHECK(voicefx_set_effect(ctx, 2001, 22050) == VOICEFX_OK, "builtin bgm set_effect");
        float *out = nullptr;
        int outFrames = 0;
        CHECK(voicefx_render(ctx, silence.data(), (int)silence.size(), &out, &outFrames) == VOICEFX_OK,
              "builtin bgm render");
        const double builtinLevel = rms(out, 0, outFrames);
        CHECK(builtinLevel > 1e-3, "builtin bgm silent (rms=%g)", builtinLevel);
        voicefx_free(out);
        voicefx_destroy(ctx);

        voicefx_options noBgm{};
        noBgm.no_bgm = 1;
        float *plain = nullptr;
        int plainFrames = 0;
        CHECK(voicefx_process(2001, silence.data(), (int)silence.size(), 22050, &noBgm, &plain, &plainFrames) == VOICEFX_OK,
              "no_bgm process");
        CHECK(rms(plain, 0, plainFrames) < 1e-6, "no_bgm not silent (rms=%g)", rms(plain, 0, plainFrames));
        voicefx_free(plain);

        float *proc = nullptr;
        int procFrames = 0;
        CHECK(voicefx_process(2001, silence.data(), (int)silence.size(), 22050, nullptr, &proc, &procFrames) == VOICEFX_OK,
              "builtin bgm process");
        CHECK(rms(proc, 0, procFrames) > 1e-3, "builtin bgm process silent (rms=%g)", rms(proc, 0, procFrames));
        voicefx_free(proc);
    }

    if (gFailures == 0) {
        std::printf("ALL TESTS PASSED (%d effects rendered)\n", tested);
        return 0;
    }
    std::printf("%d FAILURE(S)\n", gFailures);
    return 1;
}
