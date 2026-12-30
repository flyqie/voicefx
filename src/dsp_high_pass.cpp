#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>
#include <cstring>

namespace voicefx {

float ditherHighPass = 9.999999682655225e-21f;

namespace {

class HighPassDsp : public Dsp {
public:
    explicit HighPassDsp(int sampleRate) : sampleRate_(sampleRate) {
        maxCutoff_ = (float)sampleRate_ * 0.5f + (-10.0f);
        targetCutoff_ = clampCutoff(5000.0f);
        targetRes_ = 1.0f;
        currentRes_ = targetRes_;
        currentCutoff_ = targetCutoff_;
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
        if (currentCutoff_ < 2.0f) return;
        if (currentCutoff_ < maxCutoff_) {
            processBlock(&buf[offset], remaining);
        } else {
            std::memset(&buf[offset], 0, (size_t)remaining * sizeof(float));
            std::memset(state_, 0, sizeof(state_));
        }
    }

private:
    float clampCutoff(float value) const {
        return (maxCutoff_ > value) ? value : maxCutoff_;
    }

    void computeCoeffs() {
        const float angle = (currentCutoff_ * kTwoPi) / (float)sampleRate_;
        const float sn = std::sin(angle);
        const float cs = std::cos(angle);
        const float alpha = sn / (currentRes_ + currentRes_);
        a1_ = cs * -2.0f;
        b0_ = (cs + 1.0f) * 0.5f;
        b1_ = -(cs + 1.0f);
        b2_ = b0_;
        a0_ = alpha + 1.0f;
        a2_ = 1.0f - alpha;
    }

    void processBlock(float *buf, int n) {
        float x1 = state_[0], x2 = state_[32], y1 = state_[64], y2 = state_[96];
        float dither = ditherHighPass;
        for (int i = 0; i < n; ++i) {
            const float x = buf[i] + dither;
            dither = -dither;
            const float num = fmaRn(x2, b2_, fmaRn(x1, b1_, b0_ * x));
            const float den = fmaRn(y2, a2_, y1 * a1_);
            const float y = (num - den) / a0_;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            buf[i] = y;
        }
        ditherHighPass = dither;
        state_[0] = x1;
        state_[32] = x2;
        state_[64] = y1;
        state_[96] = y2;
    }

    int sampleRate_;
    float targetCutoff_ = 5000.0f, targetRes_ = 1.0f;
    float currentCutoff_ = 5000.0f, maxCutoff_ = 0.0f, currentRes_ = 1.0f;
    float state_[128];
    float a0_ = 1.0f, a1_ = 0.0f, a2_ = 0.0f, b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f;
};

}

std::unique_ptr<Dsp> makeHighPass(int sampleRate) {
    return std::unique_ptr<Dsp>(new HighPassDsp(sampleRate));
}

}
