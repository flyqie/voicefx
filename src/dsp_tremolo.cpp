#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>

namespace voicefx {

namespace {

class TremoloDsp : public Dsp {
public:
    explicit TremoloDsp(int sampleRate) : sampleRateInput_(sampleRate) {
        appliedFreq_ = targetFreq_;
        appliedDepth_ = targetDepth_;
        appliedShape_ = targetShape_;
        appliedSkew_ = targetSkew_;
        appliedDuty_ = targetDuty_;
        appliedSquare_ = targetSquare_;
        appliedPhase_ = targetPhase_;
        appliedSpread_ = targetSpread_;
        smoothingStep_ = 0.0078125f;
        depthRest_ = 1.0f - appliedDepth_;
        segmentStep_ = 0.0625f;
        sampleRate_ = sampleRateInput_;
        channelCount_ = 1;
        clearState();
        rebuildShapeTable();
        updateBoundaries();
        updateDerived();
        applySpread();
    }

    void setFloat(int index, float value) override {
        switch (index) {
            case 0: targetFreq_ = value; break;
            case 1: targetDepth_ = value; break;
            case 2: targetShape_ = value; break;
            case 3: targetSkew_ = value; break;
            case 4: targetDuty_ = value; break;
            case 5: targetSquare_ = value; break;
            case 6: targetPhase_ = value; phasePending_ = (value > 0.0f) ? 1 : 0; break;
            case 7: targetSpread_ = value; break;
            default: return;
        }
    }

    void reset() override { clearState(); }

    void process(float *buf, int n) override {
        bool resetChannels = false;
        bool rateChanged = false;
        bool profileChanged = false;
        bool recompute = false;
        if (channelCount_ != 1) { resetChannels = true; channelCount_ = 1; }
        if (sampleRate_ != sampleRateInput_) { rateChanged = true; sampleRate_ = sampleRateInput_; }
        if (appliedFreq_ != targetFreq_) {
            rateChanged = true;
            appliedFreq_ = targetFreq_;
        }
        const float newDepth = targetDepth_;
        const bool depthChanged = (appliedDepth_ != newDepth);
        if (depthChanged) { appliedDepth_ = newDepth; recompute = true; }
        bool shapeChanged = false;
        if (appliedShape_ != targetShape_) {
            appliedShape_ = targetShape_;
            shapeChanged = true;
        }
        if (appliedSkew_ != targetSkew_) { profileChanged = true; appliedSkew_ = targetSkew_; }
        if (appliedDuty_ != targetDuty_) { profileChanged = true; appliedDuty_ = targetDuty_; }
        if (appliedSquare_ != targetSquare_) { profileChanged = true; appliedSquare_ = targetSquare_; }
        if (phasePending_ != 0) {
            resetChannels = true;
            phasePending_ = 0;
            appliedPhase_ = targetPhase_;
        }
        if (appliedSpread_ != targetSpread_) {
            resetChannels = true;
            appliedSpread_ = targetSpread_;
        }
        if (depthChanged) {
            riseSlope_ = newDepth / riseWidth_;
            fallSlope_ = newDepth / fallWidth_;
            depthRest_ = 1.0f - newDepth;
        }
        if (shapeChanged) {
            rebuildShapeTable();
            recompute = true;
        }
        if (profileChanged) {
            updateBoundaries();
            updateDerived();
            recompute = true;
            if (resetChannels) applySpread();
        } else if (!rateChanged) {
            if (resetChannels) {
                applySpread();
                recompute = true;
            }
        } else {
            updateDerived();
            recompute = true;
            if (resetChannels) applySpread();
        }
        if (n <= 0) return;

        {
            int count = position_[0];
            float value;
            if (!recompute) {
                evaluateState(count);
                value = value_[0];
                count = position_[0];
            } else {
                const int lookahead = (count + 128 < cycleSamples_) ? (count + 128) : 0;
                nextBoundary_[0] = lookahead;
                float targetValue;
                if (boundaryD_ <= lookahead) {
                    targetValue = depthRest_;
                } else if (lookahead >= boundaryC_) {
                    const int k = (lookahead - boundaryC_) * 16 / (boundaryD_ - boundaryC_);
                    float slope;
                    const float base = shapeValue(16 - k, 0, slope);
                    targetValue = base + ((float)lookahead - ((float)boundaryC_ + fallWidth_ * (float)k)) * slope;
                } else if (boundaryB_ <= lookahead) {
                    targetValue = 1.0f;
                } else if (lookahead >= boundaryA_) {
                    const int k = (lookahead - boundaryA_) * 16 / (boundaryB_ - boundaryA_);
                    float slope;
                    const float base = shapeValue(k, 1, slope);
                    targetValue = base + ((float)lookahead - ((float)boundaryA_ + riseWidth_ * (float)k)) * slope;
                } else {
                    targetValue = depthRest_;
                }
                value = value_[0];
                increment_[0] = (targetValue - value) * smoothingStep_;
            }
            const int next = count + 1;
            buf[0] = value * buf[0];
            position_[0] = next;
            value_[0] = value_[0] + increment_[0];
            if (next >= cycleSamples_) advanceCycle();
        }
        for (int i = 1; i < n; ++i) {
            int count = position_[0];
            if (count >= nextBoundary_[0]) {
                evaluateState(count);
                count = position_[0];
            }
            const float value = value_[0];
            position_[0] = count + 1;
            buf[i] = value * buf[i];
            value_[0] = value_[0] + increment_[0];
            if (count + 1 >= cycleSamples_) advanceCycle();
        }
    }

private:
    void clearState() {
        for (int c = 0; c < 16; ++c) {
            position_[c] = 0;
            value_[c] = 0.0f;
            increment_[c] = 0.0f;
            nextBoundary_[c] = 0;
        }
        phasePending_ = 1;
    }

    void rebuildShapeTable() {
        const float segmentStep = segmentStep_;
        const float sineStep = segmentStep_ * kPi;
        float phase = -1.5707963705062866f;
        float level = 0.0f;
        for (int i = 0; i < 17; ++i) {
            const float sn = std::sin(phase);
            const float blended = fmaRn(sn, 0.5f, 0.5f - level);
            shapeTable_[i] = fmaRn(appliedShape_, blended, level);
            phase = phase + sineStep;
            level = level + segmentStep;
        }
    }

    void updateBoundaries() {
        const float half = 0.5f;
        const float skew = appliedSkew_ * half;
        const float skewLow = half - skew;
        const float skewHigh = skew + half;
        const float dutyLow = skewLow * appliedDuty_;
        const float dutyHigh = skewHigh - appliedDuty_ * skewHigh;
        const float riseEnd = dutyLow + skewHigh;
        const float sharpness = 1.0f - appliedSquare_;
        const float softenLow = std::fmin(dutyHigh, skewHigh - dutyHigh) * sharpness;
        const float softenHigh = std::fmin(dutyLow, 1.0f - riseEnd) * sharpness;
        segmentA_ = dutyHigh - softenLow;
        segmentB_ = softenLow + dutyHigh;
        segmentC_ = riseEnd - softenHigh;
        segmentD_ = softenHigh + riseEnd;
    }

    float shapeValue(int index, int falling, float &slope) {
        float delta = 0.0f;
        if (!(falling & 1)) {
            if (index != 0) delta = (shapeTable_[index - 1] - shapeTable_[index]) * fallSlope_;
        } else {
            if (index != 16) delta = (shapeTable_[index + 1] - shapeTable_[index]) * riseSlope_;
        }
        slope = delta;
        return depthRest_ + shapeTable_[index] * appliedDepth_;
    }

    void updateDerived() {
        float savedPositions[16];
        float savedBoundaries[16];
        for (int c = 0; c < channelCount_; ++c) {
            savedPositions[c] = phaseIncrement_ * (float)position_[c];
            savedBoundaries[c] = phaseIncrement_ * (float)nextBoundary_[c];
        }
        phaseAccumulator_ = 0.0f;
        pendingChannels_ = 0;
        const float spc = (float)sampleRate_ / appliedFreq_;
        samplesPerCycle_ = spc;
        cycleSamples_ = (int)std::floor(spc);
        cycleFraction_ = spc - std::floor(spc);
        phaseIncrement_ = 1.0f / spc;
        const float span = segmentStep_ * spc;
        riseWidth_ = (segmentB_ - segmentA_) * span;
        fallWidth_ = (segmentD_ - segmentC_) * span;
        if (riseWidth_ > 0.0f) {
            riseSlope_ = appliedDepth_ / riseWidth_;
        } else {
            riseSlope_ = 0.0f;
            riseWidth_ = 0.0f;
        }
        if (fallWidth_ > 0.0f) {
            fallSlope_ = appliedDepth_ / fallWidth_;
        } else {
            fallSlope_ = 0.0f;
            fallWidth_ = 0.0f;
        }
        boundaryA_ = (int)(segmentA_ * spc);
        boundaryB_ = (int)(segmentB_ * spc);
        boundaryC_ = (int)(segmentC_ * spc);
        boundaryD_ = (int)(segmentD_ * spc);
        for (int c = 0; c < channelCount_; ++c) {
            const float scaledPos = savedPositions[c] * spc;
            int newPos = (int)scaledPos;
            if (!(spc > std::trunc(scaledPos))) newPos = 0;
            position_[c] = newPos;
            const float scaledBoundary = savedBoundaries[c] * spc;
            int newBoundary = (int)scaledBoundary;
            if (!(cycleSamples_ > newBoundary)) newBoundary = 0;
            nextBoundary_[c] = newBoundary;
        }
    }

    void applySpread() {
        const float *row = nullptr;
        for (int r = 0; r < 5; ++r)
            if (channelCount_ < 9 && kSpreadCount[r] == channelCount_) row = kSpreadTable[r];
        for (int c = 0; c < channelCount_; ++c) {
            float offset;
            if (row) offset = appliedSpread_ * row[c];
            else offset = (appliedSpread_ * 5.0f) / (float)channelCount_;
            const int shifted = (int)((appliedPhase_ - offset) * samplesPerCycle_);
            int wrapped = shifted;
            if (cycleSamples_ <= shifted) wrapped = shifted - cycleSamples_;
            else if (shifted < 0) wrapped = cycleSamples_ + shifted;
            position_[c] = wrapped;
        }
    }

    void evaluateState(int count) {
        if (boundaryD_ <= count) {
            value_[0] = depthRest_;
            nextBoundary_[0] = boundaryA_;
            increment_[0] = 0.0f;
        } else if (boundaryC_ <= count) {
            const int k = (count - boundaryC_) * 16 / (boundaryD_ - boundaryC_);
            int newBoundary;
            if (k + 1 == 16) {
                newBoundary = boundaryD_;
            } else {
                const float span = (float)(boundaryD_ - boundaryC_) * 0.0625f;
                const float base = (span + 0.0625f) / span;
                const float scaled = fmaRn(fallWidth_, (float)(k + 1), base);
                const int bound = boundaryC_ + (int)scaled;
                newBoundary = (count + 1 <= bound) ? bound : count + 1;
            }
            nextBoundary_[0] = newBoundary;
            const float kf = (float)k;
            const float pos = fmaRn(fallWidth_, kf, 0.5f);
            const int posI = boundaryC_ + (int)pos;
            if (posI != count) {
                float slope;
                const float base = shapeValue(16 - k, 0, slope);
                const float delta = (float)count - ((float)boundaryC_ + fallWidth_ * kf);
                value_[0] = base + delta * slope;
                increment_[0] = slope;
            } else if (k == 0) {
                increment_[0] = 0.0f;
                value_[0] = fmaRn(shapeTable_[16], appliedDepth_, depthRest_);
            } else {
                float slope;
                value_[0] = shapeValue(16 - k, 0, slope);
                increment_[0] = slope;
            }
        } else if (boundaryB_ <= count) {
            value_[0] = 1.0f;
            increment_[0] = 0.0f;
            nextBoundary_[0] = boundaryC_;
        } else if (boundaryA_ <= count) {
            const int k = (count - boundaryA_) * 16 / (boundaryB_ - boundaryA_);
            int newBoundary;
            if (k + 1 == 16) {
                newBoundary = boundaryB_;
            } else {
                const float span = (float)(boundaryB_ - boundaryA_) * 0.0625f;
                const float base = (span + 0.0625f) / span;
                const float scaled = fmaRn(riseWidth_, (float)(k + 1), base);
                const int bound = boundaryA_ + (int)scaled;
                newBoundary = (count + 1 <= bound) ? bound : count + 1;
            }
            nextBoundary_[0] = newBoundary;
            const float kf = (float)k;
            const float pos = fmaRn(riseWidth_, kf, 0.5f);
            const int posI = boundaryA_ + (int)pos;
            if (posI != count) {
                float slope;
                const float base = shapeValue(k, 1, slope);
                const float delta = (float)count - ((float)boundaryA_ + riseWidth_ * kf);
                value_[0] = base + delta * slope;
                increment_[0] = slope;
            } else {
                float slope;
                value_[0] = shapeValue(k, 1, slope);
                increment_[0] = slope;
            }
        } else {
            value_[0] = 1.0f - appliedDepth_;
            increment_[0] = 0.0f;
            nextBoundary_[0] = boundaryA_;
        }
        if (nextBoundary_[0] >= cycleSamples_) nextBoundary_[0] = 0;
    }

    void advanceCycle() {
        phaseAccumulator_ = phaseAccumulator_ + cycleFraction_;
        if (phaseAccumulator_ >= 1.0f) {
            phaseAccumulator_ = phaseAccumulator_ + -1.0f;
            pendingChannels_ = channelCount_;
        }
        const int remaining = pendingChannels_ - 1;
        if (remaining < 0) {
            position_[0] = 0;
        } else {
            pendingChannels_ = remaining;
            position_[0] = -1;
        }
    }

    int sampleRateInput_;
    float targetFreq_ = 5.0f, targetDepth_ = 1.0f, targetShape_ = 0.0f, targetSkew_ = 0.0f;
    float targetDuty_ = 0.5f, targetSquare_ = 0.0f, targetPhase_ = 0.0f, targetSpread_ = 0.0f;
    float appliedFreq_ = 5.0f, appliedDepth_ = 1.0f, appliedShape_ = 0.0f, appliedSkew_ = 0.0f;
    float appliedDuty_ = 0.5f, appliedSquare_ = 0.0f, appliedPhase_ = 0.0f, appliedSpread_ = 0.0f;
    int phasePending_ = 0;
    float segmentA_ = 0.0f, segmentB_ = 0.0f, segmentC_ = 0.0f, segmentD_ = 0.0f;
    int boundaryA_ = 0, boundaryB_ = 0, boundaryC_ = 0, boundaryD_ = 0;
    float samplesPerCycle_ = 1.0f;
    int cycleSamples_ = 1;
    float cycleFraction_ = 0.0f;
    float phaseAccumulator_ = 0.0f;
    int pendingChannels_ = 0;
    float riseWidth_ = 0.0f, fallWidth_ = 0.0f;
    float riseSlope_ = 0.0f, fallSlope_ = 0.0f;
    float smoothingStep_ = 0.0078125f;
    float depthRest_ = 0.0f;
    float phaseIncrement_ = 0.0f;
    float segmentStep_ = 0.0625f;
    int sampleRate_ = 0;
    int channelCount_ = 1;
    int position_[16];
    float value_[16];
    float increment_[16];
    int nextBoundary_[16];
    float shapeTable_[17];
    static const int kSpreadCount[5];
    static const float kSpreadTable[5][8];
};

const int TremoloDsp::kSpreadCount[5] = {2, 4, 5, 6, 8};
const float TremoloDsp::kSpreadTable[5][8] = {
    {-0.25f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {-0.125f, 0.125f, -0.375f, 0.375f, 0.0f, 0.0f, 0.0f, 0.0f},
    {-0.20000000298023224f, 0.20000000298023224f, 0.0f, -0.4000000059604645f, 0.4000000059604645f, 0.0f, 0.0f, 0.0f},
    {-0.20000000298023224f, 0.20000000298023224f, 0.0f, 0.0f, -0.4000000059604645f, 0.4000000059604645f, 0.0f, 0.0f},
    {-0.14300000667572021f, 0.14300000667572021f, 0.0f, 0.0f, -0.28600001335144043f, 0.28600001335144043f, -0.42899999022483826f, 0.42899999022483826f},
};

}

std::unique_ptr<Dsp> makeTremolo(int sampleRate) {
    return std::unique_ptr<Dsp>(new TremoloDsp(sampleRate));
}

}
