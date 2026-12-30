#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>
#include <cstring>

namespace voicefx {

float ditherLowPass = 9.999999682655225e-21f;

namespace {

class LowPassDsp : public Dsp {
public:
    explicit LowPassDsp(int sampleRate) : sampleRate_(sampleRate) {
        stages_[0] = {1.0f, 0.0f, 0.0f, 1.0f, 0.7653669714927673f, 1.0f};
        stages_[1] = {1.0f, 0.0f, 0.0f, 1.0f, 1.8477590084075928f, 1.0f};
        maxCutoff_ = (float)sampleRate_ * 0.5f + (-10.0f);
        targetCutoff_ = clampCutoff(5000.0f);
        targetRes_ = 1.0f;
        currentRes_ = targetRes_;
        currentCutoff_ = targetCutoff_;
        oldGain_[0] = 1.0f;
        oldGain_[1] = 1.0f;
        std::memset(state_, 0, sizeof(state_));
        computeCoeffs();
    }

    void setFloat(int index, float value) override {
        if (index == 0) targetCutoff_ = clampCutoff(value);
        else if (index == 1) targetRes_ = value;
    }

    void reset() override { std::memset(state_, 0, sizeof(state_)); }

    void process(float *buf, int n) override {
        int offset = 0;
        int remaining = n;
        while (remaining > 0 && (currentRes_ != targetRes_ || currentCutoff_ != targetCutoff_)) {
            if (currentRes_ < targetRes_) {
                currentRes_ += 1.0f;
                if (currentRes_ >= targetRes_) currentRes_ = targetRes_;
            } else if (currentRes_ > targetRes_) {
                currentRes_ -= 1.0f;
                if (currentRes_ <= targetRes_) currentRes_ = targetRes_;
            }
            const float step = fmaRn(currentCutoff_, 0.01f, 10.0f);
            if (currentCutoff_ < targetCutoff_) {
                currentCutoff_ += step;
                if (currentCutoff_ >= targetCutoff_) currentCutoff_ = targetCutoff_;
            } else if (currentCutoff_ > targetCutoff_) {
                currentCutoff_ -= step;
                if (currentCutoff_ <= targetCutoff_) currentCutoff_ = targetCutoff_;
            }
            computeCoeffs();
            processBlock(&buf[offset], 1);
            ++offset;
            --remaining;
        }
        if (remaining <= 0) return;
        if (currentCutoff_ >= maxCutoff_) return;
        if (currentCutoff_ >= 10.0f) {
            processBlock(&buf[offset], remaining);
        } else {
            std::memset(&buf[offset], 0, (size_t)remaining * sizeof(float));
            std::memset(state_, 0, sizeof(state_));
        }
    }

private:
    struct Stage {
        float num0, num1, num2, den0, resonance, den2;
    };

    float clampCutoff(float value) const {
        return (maxCutoff_ > value) ? value : maxCutoff_;
    }

    void computeCoeffs() {
        if (!(currentRes_ >= 1.0f)) return;
        const float rate = (float)sampleRate_;
        const float cutoff =
            ((rate * 0.5f) >= currentCutoff_) ? currentCutoff_ : (rate * 0.5f + (-10.0f));
        const float k = std::tan((cutoff * kPi) / rate);
        const float d = rate * (k + k);
        float total = 1.0f;
        for (int s = 0; s < 2; ++s) {
            const Stage &stage = stages_[s];
            const float A = stage.den2 / (d * d);
            const float B = (stage.resonance / currentRes_) / d;
            const float C = stage.num2 / (d * d);
            const float D = stage.num1 / d;
            const float p0 = (rate * rate) * A;
            const float p1 = (2.0f * rate) * B;
            const float p2 = (rate * rate) * C;
            const float p3 = (2.0f * rate) * D;
            const float q0 = (p1 + stage.den0) + 4.0f * p0;
            const float q1 = (p3 + stage.num0) + 4.0f * p2;
            coef_[s][0] = (2.0f * stage.den0 - 8.0f * p0) / q0;
            coef_[s][1] = (4.0f * p0 + (stage.den0 - p1)) / q0;
            coef_[s][2] = (2.0f * stage.num0 - 8.0f * p2) / q1;
            coef_[s][3] = (4.0f * p2 + (stage.num0 - p3)) / q1;
            const float gain = (1.0f * q1) / q0;
            if (oldGain_[s] != 0.0f) {
                for (int c = 0; c < 32; ++c) {
                    float &v = state_[c * 4 + s];
                    v = (v * gain) / oldGain_[s];
                }
            }
            oldGain_[s] = gain;
            total = gain * total;
        }
        totalGain_ = total;
    }

    void processBlock(float *buf, int n) {
        const float c0 = coef_[0][0], c1 = coef_[0][1], c2 = coef_[0][2], c3 = coef_[0][3];
        const float d0 = coef_[1][0], d1 = coef_[1][1], d2 = coef_[1][2], d3 = coef_[1][3];
        const float gain = totalGain_;
        float z1a = state_[0], z2a = state_[1], z1b = state_[2], z2b = state_[3];
        float dither = ditherLowPass;
        for (int i = 0; i < n; ++i) {
            const float x = buf[i] + dither;
            dither = -dither;
            const float t = fmaRn(c0, z1a, c1 * z2a);
            const float n1 = fmaRn(x, gain, -t);
            const float y1 = fmaRn(c3, z2a, fmaRn(c2, z1a, n1));
            const float y2 = y1 - fmaRn(d1, z2b, d0 * z1b);
            const float out = fmaRn(d3, z2b, fmaRn(d2, z1b, y2));
            z2a = z1a;
            z1a = n1;
            z2b = z1b;
            z1b = y2;
            buf[i] = out;
        }
        ditherLowPass = dither;
        state_[0] = z1a;
        state_[1] = z2a;
        state_[2] = z1b;
        state_[3] = z2b;
    }

    int sampleRate_;
    Stage stages_[2];
    float targetCutoff_ = 5000.0f, targetRes_ = 1.0f;
    float currentRes_ = 1.0f, currentCutoff_ = 5000.0f;
    float maxCutoff_ = 0.0f;
    float oldGain_[2];
    float state_[128];
    float totalGain_ = 1.0f;
    float coef_[2][4];
};

}

std::unique_ptr<Dsp> makeLowPass(int sampleRate) {
    return std::unique_ptr<Dsp>(new LowPassDsp(sampleRate));
}

}
