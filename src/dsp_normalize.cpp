#include "dsp.h"

#include <cmath>

namespace voicefx {

class NormalizeDsp : public Dsp {
public:
    explicit NormalizeDsp(int sampleRate) : sampleRate_(sampleRate) {
        envelope_ = 1.0f;
        updateStep();
    }

    void setFloat(int index, float value) override {
        if (index == 0) rampMs_ = value;
        else if (index == 1) threshold_ = value;
        else if (index == 2) maxAmp_ = value;
        updateStep();
    }

    void reset() override { envelope_ = 1.0f; }

    void process(float *buf, int n) override {
        const float step = step_;
        const float threshold = threshold_;
        const float maxAmp = maxAmp_;
        float envelope = envelope_;
        for (int i = 0; i < n; ++i) {
            const float x = buf[i];
            float e = std::fmax(envelope - step, threshold);
            const float a = std::fabs(x);
            if (a > e) e = a;
            envelope = e;
            const float gain = std::fmin(1.0f / e, maxAmp);
            buf[i] = x * gain;
        }
        envelope_ = envelope;
    }

private:
    void updateStep() {
        if (rampMs_ == 0.0f) step_ = 1.0f;
        else step_ = 999.99993896484375f / (rampMs_ * (float)sampleRate_);
    }

    int sampleRate_;
    float rampMs_ = 5000.0f, threshold_ = 0.1f, maxAmp_ = 20.0f;
    float step_ = 1.0f;
    float envelope_ = 1.0f;
};

std::unique_ptr<Dsp> makeNormalize(int sampleRate) {
    return std::unique_ptr<Dsp>(new NormalizeDsp(sampleRate));
}

}
