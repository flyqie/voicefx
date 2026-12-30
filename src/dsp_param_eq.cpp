#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>
#include <cstring>

namespace voicefx {

class ParamEqDsp : public Dsp {
public:
    explicit ParamEqDsp(int sampleRate) : sampleRate_(sampleRate) {
        std::memset(state_, 0, sizeof(state_));
        appliedFreq_ = targetFreq_;
        appliedBw_ = targetBw_;
        appliedGainDb_ = targetGainDb_;
        linGain_ = std::exp2(kDbToExp * appliedGainDb_);
        updateCoeffs();
    }

    void setFloat(int index, float value) override {
        if (index == 0) {
            const float limit = (float)sampleRate_ * 0.5f + (-100.0f);
            targetFreq_ = std::fmin(limit, value);
        } else if (index == 1) {
            targetBw_ = value;
        } else if (index == 2) {
            targetGainDb_ = value;
        }
    }

    void reset() override {
        std::memset(state_, 0, sizeof(state_));
    }

    void process(float *buf, int n) override {
        if (appliedFreq_ != targetFreq_ || appliedBw_ != targetBw_ || appliedGainDb_ != targetGainDb_) {
            appliedFreq_ = targetFreq_;
            appliedBw_ = targetBw_;
            appliedGainDb_ = targetGainDb_;
            linGain_ = std::exp2(kDbToExp * appliedGainDb_);
            updateCoeffs();
        }
        const float invA0 = 1.0f / a0_;
        const float a1 = a1_, a2 = a2_, b0 = b0_, b1 = b1_, b2 = b2_;
        float x1 = state_[0], x2 = state_[1], y1 = state_[2], y2 = state_[3];
        for (int i = 0; i < n; ++i) {
            const float in = buf[i];
            float t1 = x2 * b2;
            float t2 = y2 * a2;
            t2 = fmaRn(y1, a1, t2);
            t1 = fmaRn(x1, b1, t1);
            const float t = t1 - t2;
            x2 = x1;
            x1 = in;
            const float u = fmaRn(in, b0, t);
            const float y = u * invA0;
            y2 = y1;
            y1 = y;
            buf[i] = y;
        }
        state_[0] = x1;
        state_[1] = x2;
        state_[2] = y1;
        state_[3] = y2;
    }

private:
    void updateCoeffs() {
        const float angle = (appliedFreq_ * kTwoPi) / (float)sampleRate_;
        const float sn = std::sin(angle);
        const float cs = std::cos(angle);
        a1_ = cs * -2.0f;
        b1_ = a1_;
        const float alpha = (appliedBw_ * 0.5f) * sn;
        const float scaled = alpha * linGain_;
        b0_ = scaled + 1.0f;
        b2_ = 1.0f - scaled;
        const float divided = alpha / linGain_;
        a0_ = divided + 1.0f;
        a2_ = 1.0f - divided;
    }

    int sampleRate_;
    float targetFreq_ = 8000.0f, targetBw_ = 1.0f, targetGainDb_ = 0.0f;
    float appliedFreq_ = 8000.0f, appliedBw_ = 1.0f, appliedGainDb_ = 0.0f;
    float linGain_ = 1.0f;
    float a0_ = 1.0f, a1_ = 0.0f, a2_ = 0.0f, b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f;
    float state_[128];
};

std::unique_ptr<Dsp> makeParamEq(int sampleRate) {
    return std::unique_ptr<Dsp>(new ParamEqDsp(sampleRate));
}

}
