#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace voicefx {

class ChorusDsp : public Dsp {
public:
    explicit ChorusDsp(int sampleRate) : sampleRate_(sampleRate) {
        fillCosTable(cosTable_);
        targetMix_ = 100.0f;
        targetRate_ = 0.8f;
        targetDepth_ = 3.0f;
        reset();
    }

    void setFloat(int index, float value) override {
        if (index == 0) targetMix_ = value;
        else if (index == 1) targetRate_ = value;
        else if (index == 2) targetDepth_ = value;
    }

    void reset() override {
        writePos_ = 0;
        phase_ = 0.0f;
        if (!ring_.empty()) std::memset(ring_.data(), 0, ring_.size() * sizeof(int16_t));
        appliedDepth_ = targetDepth_;
        appliedMix_ = targetMix_;
        appliedRate_ = targetRate_;
        updateGains();
        depthTarget_ = appliedDepth_ * appliedDepth_ * (0.00001f * (float)sampleRate_);
        depthCurrent_ = depthTarget_;
        voicePhase_[0] = 0.0f;
        voicePhase_[1] = 0.25f;
        voicePhase_[2] = 0.5f;
    }

    void process(float *buf, int n) override {
        if (channelsInit_ != 1) {
            channelsInit_ = 1;
            const int base = (int)((float)sampleRate_ * 120.0f) / 1000;
            const int frames = base + 1;
            frames_ = (frames <= 2) ? 2 : frames;
            ring_.assign((size_t)frames_ + 8, 0);
            reset();
        }
        const bool depthChanged = (appliedDepth_ != targetDepth_);
        if (depthChanged || appliedMix_ != targetMix_ || appliedRate_ != targetRate_) {
            appliedDepth_ = targetDepth_;
            appliedMix_ = targetMix_;
            appliedRate_ = targetRate_;
            updateGains();
            if (depthChanged)
                depthTarget_ = appliedDepth_ * appliedDepth_ * (0.00001f * (float)sampleRate_);
        }

        const int frames = frames_;
        const float framesF = (float)frames;
        uint32_t raw;
        std::memcpy(&raw, &framesF, 4);
        raw -= 1;
        float limit;
        std::memcpy(&limit, &raw, 4);

        int16_t *ring = ring_.data();
        int offset = 0;
        int remaining = n;
        while (remaining > 0) {
            const int pos = writePos_;
            const int chunk = (pos + remaining > frames) ? (frames - pos) : remaining;
            for (int k = 0; k < chunk; ++k) {
                const int32_t q = toInt32(buf[offset + k] * 16384.0f);
                ring[pos + k] = (int16_t)(uint16_t)(uint32_t)q;
            }
            for (int j = 0; j < chunk; ++j) {
                const float target = depthTarget_;
                const float cur = depthCurrent_;
                float next;
                if (!(cur >= (target + -0.03125f))) next = cur + 0.03125f;
                else if (!(cur <= (target + 0.03125f))) next = cur + -0.03125f;
                else next = target;
                depthCurrent_ = next;

                const float total = voicePhase_[0] + phase_;
                const float c = cosLookup(cosTable_, total);
                const float mod = fmaRn(c, 0.5f, -0.5f);
                float delay = fmaRn(mod, next, (float)pos + (float)j);
                if (delay >= 0.0f) {
                    if (delay > limit) delay -= limit;
                } else {
                    delay += limit;
                }
                const int32_t idx0 = toInt32(delay);
                const float frac = delay - std::trunc(delay);
                int idx1 = (idx0 + 1) % frames;
                if (idx1 < 0) idx1 += frames;
                const float in = buf[offset + j];
                const float a = (float)ring[idx0] * kInv16384;
                const float b = (float)ring[idx1] * kInv16384;
                const float diff = fmaRn(-b, kInv16384, a);
                const float interp = fmaRn(diff, frac, a);
                buf[offset + j] = fmaRn(interp, wetGain_[0], in * dryGain_);

                float phase = phase_ + phaseInc_;
                if (phase > 1.0f) phase = phase + -1.0f;
                phase_ = phase;
            }
            offset += chunk;
            remaining -= chunk;
            const int next = pos + chunk;
            writePos_ = (next >= frames) ? 0 : next;
        }
    }

private:
    void updateGains() {
        const float mix = appliedMix_;
        dryGain_ = 200.0f / (mix + 200.0f);
        const float scale = dryGain_ * 0.01f;
        wetGain_[0] = std::fmax(std::fmin(mix + mix, 100.0f), 0.0f) * scale;
        wetGain_[1] = std::fmax(std::fmin(mix * 4.0f + -200.0f, 100.0f), 0.0f) * scale;
        wetGain_[2] = scale * std::fmax(std::fmin(mix * 4.0f + -300.0f, 100.0f), 0.0f);
        phaseInc_ = appliedRate_ / (float)sampleRate_;
    }

    int sampleRate_;
    float targetMix_ = 100.0f, targetRate_ = 0.8f, targetDepth_ = 3.0f;
    float appliedDepth_ = 3.0f, appliedMix_ = 100.0f, appliedRate_ = 0.8f;
    float dryGain_ = 1.0f;
    float wetGain_[3] = {0.0f, 0.0f, 0.0f};
    float phaseInc_ = 0.0f;
    float phase_ = 0.0f;
    float depthTarget_ = 0.0f;
    float depthCurrent_ = 0.0f;
    float voicePhase_[3] = {0.0f, 0.25f, 0.5f};
    int writePos_ = 0;
    int frames_ = 0;
    int channelsInit_ = 0;
    std::vector<int16_t> ring_;
    float cosTable_[8192];
};

std::unique_ptr<Dsp> makeChorus(int sampleRate) {
    return std::unique_ptr<Dsp>(new ChorusDsp(sampleRate));
}

}
