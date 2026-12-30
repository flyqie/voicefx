#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace voicefx {

class FlangeDsp : public Dsp {
public:
    explicit FlangeDsp(int sampleRate) : sampleRate_(sampleRate) {
        fillCosTable(cosTable_);
        reset();
    }

    void setFloat(int index, float value) override {
        if (index == 0) targetMix_ = value;
        else if (index == 1) targetDepth_ = value;
        else if (index == 2) targetRate_ = value;
    }

    void reset() override {
        writePos_ = 0;
        if (!ring_.empty()) std::memset(ring_.data(), 0, ring_.size() * sizeof(int16_t));
        appliedDepth_ = targetDepth_;
        appliedMix_ = targetMix_;
        const float wet = appliedMix_ * 0.01f;
        wetGain_ = wet;
        dryGain_ = 1.0f - wet;
        appliedRate_ = targetRate_;
        const float rate = (float)sampleRate_;
        maxDelay_ = std::fmax(appliedDepth_ * appliedDepth_ * (0.02f * rate), 4.0f);
        currentDelay_ = maxDelay_;
        phaseInc_ = appliedRate_ / rate;
    }

    void process(float *buf, int n) override {
        if (channelsInit_ != 1) {
            channelsInit_ = 1;
            const int base = (int)((float)sampleRate_ * 40.0f) / 1000;
            const int frames = base + 1;
            frames_ = (frames <= 2) ? 2 : frames;
            ring_.assign((size_t)frames_ + 8, 0);
            reset();
        }
        if (appliedDepth_ != targetDepth_ || appliedMix_ != targetMix_ || appliedRate_ != targetRate_) {
            const bool depthChanged = (appliedDepth_ != targetDepth_);
            const float rate = (float)sampleRate_;
            appliedDepth_ = targetDepth_;
            appliedMix_ = targetMix_;
            appliedRate_ = targetRate_;
            wetGain_ = appliedMix_ * 0.01f;
            dryGain_ = 1.0f - wetGain_;
            if (depthChanged)
                maxDelay_ = std::fmax(appliedDepth_ * appliedDepth_ * (0.02f * rate), 4.0f);
            phaseInc_ = appliedRate_ / rate;
        }

        const int frames = frames_;
        const float framesF = (float)frames;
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
                float delay;
                if (currentDelay_ <= maxDelay_ + 0.015625f) {
                    delay = maxDelay_;
                    if (currentDelay_ < maxDelay_ - 0.015625f) delay = currentDelay_ + 0.015625f;
                } else {
                    delay = currentDelay_ - 0.015625f;
                }
                currentDelay_ = delay;

                const float c = cosLookup(cosTable_, phase_);
                const float mod = fmaRn(c, 0.5f, -0.5f);
                float readPos = fmaRn(mod, delay, (float)(pos + j));
                if (readPos < 0.0f) readPos += framesF;
                else if (readPos > framesF) readPos -= framesF;
                const int32_t idx0 = toInt32(readPos);
                const float frac = readPos - std::trunc(readPos);
                int idx1 = (idx0 + 1) % frames;
                if (idx1 < 0) idx1 += frames;
                const float in = buf[offset + j];
                const float a = (float)ring[idx0] * kInv16384;
                const float b = (float)ring[idx1] * kInv16384;
                const float diff = fmaRn(b, kInv16384, -a);
                const float interp = fmaRn(diff, frac, a);
                buf[offset + j] = fmaRn(interp, wetGain_, dryGain_ * in);

                float phase = phase_ + phaseInc_;
                if (phase > 1.0f) phase -= 1.0f;
                phase_ = phase;
            }
            offset += chunk;
            remaining -= chunk;
            const int next = pos + chunk;
            writePos_ = (next >= frames) ? 0 : next;
        }
    }

private:
    int sampleRate_;
    float targetMix_ = 50.0f, targetDepth_ = 1.0f, targetRate_ = 0.1f;
    float appliedDepth_ = 1.0f, appliedMix_ = 50.0f, appliedRate_ = 0.1f;
    float wetGain_ = 0.5f, dryGain_ = 0.5f;
    float maxDelay_ = 4.0f, currentDelay_ = 4.0f, phaseInc_ = 0.0f;
    float phase_ = 0.0f;
    int writePos_ = 0;
    int frames_ = 0;
    int channelsInit_ = 0;
    std::vector<int16_t> ring_;
    float cosTable_[8192];
};

std::unique_ptr<Dsp> makeFlange(int sampleRate) {
    return std::unique_ptr<Dsp>(new FlangeDsp(sampleRate));
}

}
