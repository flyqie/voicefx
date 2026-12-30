#include "dsp.h"
#include "dsp_common.h"

#include <cmath>

namespace voicefx {

class LimiterDsp : public Dsp {
public:
    explicit LimiterDsp(int sampleRate) : sampleRate_(sampleRate) {
        for (int i = 0; i < 32; ++i) envelope_[i] = 1.0f;
        updateCoef();
    }

    void setFloat(int index, float value) override {
        if (index == 0) {
            releaseMs_ = value;
        } else if (index == 1) {
            ceiling_ = dbToLinear(value);
        } else if (index == 2) {
            maxGain_ = dbToLinear(value);
        }
        updateCoef();
    }

    void setBool(int, bool) override {}

    void reset() override {
        for (int i = 0; i < 32; ++i) envelope_[i] = 1.0f;
    }

    void process(float *buf, int n) override {
        float envelope = envelope_[0];
        const float coef = coef_;
        const float ceiling = ceiling_;
        const float maxGain = maxGain_;
        for (int i = 0; i < n; ++i) {
            const float x = buf[i];
            float e = envelope * coef;
            const float a = std::fabs(x);
            if (a > e) e = a;
            envelope = e;
            const float gain = std::fmin(ceiling / e, maxGain);
            buf[i] = gain * x;
        }
        envelope_[0] = envelope;
    }

private:
    void updateCoef() {
        const float releaseSeconds = releaseMs_ * 0.001f;
        coef_ = releaseSeconds / (1.0f / (float)sampleRate_ + releaseSeconds);
    }

    int sampleRate_;
    float releaseMs_ = 100.0f, ceiling_ = 1.0f, maxGain_ = 3.981071710586548f;
    float coef_ = 0.0f;
    float envelope_[32];
};

std::unique_ptr<Dsp> makeLimiter(int sampleRate) {
    return std::unique_ptr<Dsp>(new LimiterDsp(sampleRate));
}

}
