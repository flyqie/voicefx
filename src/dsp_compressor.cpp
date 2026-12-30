#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>
#include <cstring>

namespace voicefx {

class CompressorDsp : public Dsp {
public:
    explicit CompressorDsp(int sampleRate) : sampleRate_(sampleRate) {
        std::memset(envelopeFast_, 0, sizeof(envelopeFast_));
        std::memset(envelopeSlow_, 0, sizeof(envelopeSlow_));
        dirty_ = true;
    }

    void setFloat(int index, float value) override {
        switch (index) {
            case 0: targetThreshold_ = value; break;
            case 1: targetRatio_ = value; break;
            case 2: targetAttack_ = value; break;
            case 3: targetRelease_ = value; break;
            case 4: targetMakeup_ = value; break;
            default: break;
        }
    }

    void setInt(int index, int value) override {
        if (index == 5) sidechain_ = value;
    }

    void setBool(int index, bool value) override {
        if (index == 6) targetLinked_ = value ? 1 : 0;
    }

    void reset() override {
        std::memset(envelopeFast_, 0, sizeof(envelopeFast_));
        std::memset(envelopeSlow_, 0, sizeof(envelopeSlow_));
    }

    void process(float *buf, int n) override {
        if (appliedThreshold_ != targetThreshold_ || dirty_) {
            appliedThreshold_ = targetThreshold_;
            thresholdSq_ = std::exp2(kDbToExpSq * appliedThreshold_);
            invThresholdSq_ = 1.0f / thresholdSq_;
        }
        if (appliedRatio_ != targetRatio_ || dirty_) {
            appliedRatio_ = targetRatio_;
            ratioExponent_ = (0.5f / appliedRatio_) + (-0.5f);
        }
        if (appliedLinked_ != targetLinked_ || dirty_) appliedLinked_ = targetLinked_;
        if (appliedAttack_ != targetAttack_ || dirty_) {
            appliedAttack_ = targetAttack_;
            const float samples = (appliedAttack_ * 0.001f) * (float)sampleRate_;
            const float e = std::exp(-3.111269950866699f / samples);
            attackCoef_ = 1.0f - e;
        }
        if (appliedRelease_ != targetRelease_ || dirty_) {
            appliedRelease_ = targetRelease_;
            const float samples = (appliedRelease_ * 0.001f) * (float)sampleRate_;
            const float e = std::exp(-3.111269950866699f / samples);
            releaseCoef_ = 1.0f - e;
        }
        if (appliedMakeup_ != targetMakeup_ || dirty_) {
            appliedMakeup_ = targetMakeup_;
            makeupLin_ = dbToLinear(appliedMakeup_);
        }
        dirty_ = false;

        float fast = envelopeFast_[0];
        float slow = envelopeSlow_[0];
        const float thresholdSq = thresholdSq_;
        const float invThresholdSq = invThresholdSq_;
        const float ratioExponent = ratioExponent_;
        const float attackCoef = attackCoef_;
        const float releaseCoef = releaseCoef_;
        const float makeup = makeupLin_;
        for (int i = 0; i < n; ++i) {
            const float x = buf[i];
            const float sq = x * x;
            const float coef = (sq > fast) ? attackCoef : releaseCoef;
            slow = fmaRn(sq - slow, coef, slow);
            fast = fmaRn(slow - fast, coef, fast);
            float gain = makeup;
            if (fast > thresholdSq) gain = std::pow(fast * invThresholdSq, ratioExponent) * makeup;
            buf[i] = x * gain;
        }
        envelopeFast_[0] = fast;
        envelopeSlow_[0] = slow;
    }

private:
    int sampleRate_;
    float targetThreshold_ = 0.0f, targetRatio_ = 2.5f, targetAttack_ = 20.0f, targetRelease_ = 200.0f, targetMakeup_ = 0.0f;
    int sidechain_ = 0, targetLinked_ = 0;
    float appliedThreshold_ = 0.0f, thresholdSq_ = 1.0f, invThresholdSq_ = 1.0f;
    float appliedRatio_ = 0.0f, ratioExponent_ = 0.0f;
    float appliedAttack_ = 0.0f, attackCoef_ = 0.0f;
    float appliedRelease_ = 0.0f, releaseCoef_ = 0.0f;
    float appliedMakeup_ = 0.0f, makeupLin_ = 1.0f;
    bool dirty_ = true;
    int appliedLinked_ = 0;
    float envelopeFast_[32];
    float envelopeSlow_[32];
};

std::unique_ptr<Dsp> makeCompressor(int sampleRate) {
    return std::unique_ptr<Dsp>(new CompressorDsp(sampleRate));
}

}
