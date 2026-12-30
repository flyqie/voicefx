#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace voicefx {

namespace {

class EchoDsp : public Dsp {
public:
    explicit EchoDsp(int sampleRate) : sampleRate_(sampleRate) {
        delayMs_ = targetDelayMs_;
        appliedDecay_ = targetDecay_;
        decayFraction_ = targetDecay_ * 0.01f;
        appliedDryDb_ = targetDryDb_;
        dryGain_ = dbToLinear(targetDryDb_);
        appliedWetDb_ = targetWetDb_;
        wetGain_ = dbToLinear(targetWetDb_);
    }

    void setFloat(int index, float value) override {
        switch (index) {
            case 0: targetDelayMs_ = value; break;
            case 1: targetDecay_ = value; break;
            case 2: targetDryDb_ = value; break;
            case 3: targetWetDb_ = value; break;
            default: return;
        }
        applyPendingParams();
    }

    void reset() override {
        delayMs_ = targetDelayMs_;
        computeDelaySamples();
        readIndex_ = 0;
        writeIndex_ = delaySamples_;
        if (!ring_.empty())
            std::memset(ring_.data(), 0, ring_.size() * sizeof(int16_t));
    }

    void process(float *buf, int n) override {
        if (!started_) {
            startPlayback();
            started_ = true;
        }
        const int length = ringLength_;
        if (length <= 0 || ring_.empty()) return;
        const float decay = decayFraction_;
        const float dry = dryGain_;
        const float wet = wetGain_;
        int16_t *mem = ring_.data();
        for (int i = 0; i < n; ++i) {
            const float in = buf[i];
            const float delayed = (float)mem[readIndex_] * kInv32767;
            const float feedback = fmaRn(delayed, decay, in);
            const float dryTerm = in * dry;
            const float out = fmaRn(delayed, wet, dryTerm);
            int32_t q = toInt32(feedback * 32767.0f);
            if (feedback < -1.0f) q = -32768;
            if (feedback > 1.0f) q = 32767;
            mem[writeIndex_] = (int16_t)(uint16_t)(uint32_t)q;
            buf[i] = out;
            if (++readIndex_ >= length) readIndex_ = 0;
            if (++writeIndex_ >= length) writeIndex_ = 0;
        }
    }

private:
    void applyPendingParams() {
        if (appliedDecay_ != targetDecay_) {
            appliedDecay_ = targetDecay_;
            decayFraction_ = targetDecay_ * 0.01f;
        }
        if (appliedDryDb_ != targetDryDb_) {
            appliedDryDb_ = targetDryDb_;
            dryGain_ = dbToLinear(targetDryDb_);
        }
        if (appliedWetDb_ != targetWetDb_) {
            appliedWetDb_ = targetWetDb_;
            wetGain_ = dbToLinear(targetWetDb_);
        }
    }

    void computeDelaySamples() {
        const float x = 0.5f + (delayMs_ * 0.001f) * (float)sampleRate_;
        const uint32_t d = (uint32_t)toInt32(x);
        delaySamples_ = (int)((d + 7u) & ~7u);
    }

    void allocateRing(int delayArg) {
        int n = delayArg;
        if (n != 0) {
            delaySamples_ = n;
        } else {
            computeDelaySamples();
            n = delaySamples_;
        }
        const int half = sampleRate_ / 2;
        ringLength_ = (((half + n + 127) / half) * half + 7) & ~7;
        ring_.assign((size_t)ringLength_, 0);
    }

    void startPlayback() {
        if (delayMs_ == targetDelayMs_) {
            computeDelaySamples();
            const int delay = delaySamples_;
            const int oldLength = ringLength_;
            if (oldLength >= delay + 128) {
                readIndex_ = wrapIndex(writeIndex_ - delay, oldLength);
            } else {
                allocateRing(delay);
                readIndex_ = 0;
                writeIndex_ = delay;
            }
        }
        if (ring_.empty()) {
            allocateRing(0);
            reset();
        }
    }

    static int wrapIndex(int value, int modulus) {
        int r = value % modulus;
        if (r < 0) r += modulus;
        return r;
    }

    int sampleRate_;
    float targetDelayMs_ = 500.0f;
    float targetDecay_ = 50.0f;
    float targetDryDb_ = 0.0f;
    float targetWetDb_ = 0.0f;
    float delayMs_ = 500.0f;
    float appliedDecay_ = 50.0f;
    float decayFraction_ = 0.5f;
    float appliedDryDb_ = 0.0f;
    float dryGain_ = 1.0f;
    float appliedWetDb_ = 0.0f;
    float wetGain_ = 1.0f;
    std::vector<int16_t> ring_;
    int delaySamples_ = 0;
    int ringLength_ = 0;
    int writeIndex_ = 0;
    int readIndex_ = 0;
    bool started_ = false;
};

}

std::unique_ptr<Dsp> makeEcho(int sampleRate) {
    return std::unique_ptr<Dsp>(new EchoDsp(sampleRate));
}

}
