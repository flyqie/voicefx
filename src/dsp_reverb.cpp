#include "dsp.h"
#include "dsp_common.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace voicefx {

namespace {

enum ReverbParam {
    kDecayMs = 0,
    kEarlyDelayMs = 1,
    kLateDelayMs = 2,
    kHfRefHz = 3,
    kHfRatio = 4,
    kDiffusion = 5,
    kDensity = 6,
    kShelfFreqHz = 7,
    kShelfGainDb = 8,
    kHighCutHz = 9,
    kMix = 10,
    kWetDb = 11,
    kParamCount = 12,
    kDryDb = 12
};

struct Ramp {
    float next = 0.0f;
    float current = 0.0f;
    float previous = 0.0f;
    float applied = 0.0f;
    unsigned char changed = 0;
};

struct TapTiming {
    float baseSec;
    float maxSec;
};

TapTiming computeTapTiming(float base) {
    float offset = 0.0187f;
    float value = 0.0f;
    for (int k = 0; k < 7; ++k) {
        value = offset + base;
        offset = offset * 1.29f;
    }
    TapTiming timing;
    timing.baseSec = base;
    timing.maxSec = value;
    return timing;
}

int nextPow2(int value) {
    unsigned v = (unsigned)(value - 1);
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return (int)(v + 1);
}

void computeLowpassCoef(float level, float freq, float rate, float &out) {
    const float clamped = std::fmin(level, 1.0f);
    if (clamped == 1.0f) {
        out = 0.0f;
        return;
    }
    const float sq = clamped * clamped;
    const float sqMinusOne = sq + -1.0f;
    const float c = std::cos((freq * kTwoPi) / rate);
    const float base = 2.0f - (sq + sq) * c;
    float disc = (sqMinusOne * sqMinusOne) * -4.0f;
    disc = disc + base * base;
    disc = std::fmax(disc, 0.0f);
    disc = std::sqrt(disc);
    float coef = (disc - base) / (sqMinusOne + sqMinusOne);
    if (coef < 0.0f) coef = 0.0f;
    else if (coef > 0.99f) coef = 0.99f;
    out = coef;
}

class ReverbDsp : public Dsp {
public:
    explicit ReverbDsp(int sampleRate) : sampleRate_(sampleRate) { setup(); }

    void setFloat(int index, float value) override {
        if (index == kDryDb) {
            dryDb_ = value;
            dryLin_ = 0.0f;
            if (value > -80.0f) dryLin_ = std::exp2(value * kDbToExp);
            return;
        }
        if (index >= 0 && index < kParamCount) {
            target_[index] = value;
            dirty_ = true;
        }
    }

    void reset() override {
        std::fill(combBuf_.begin(), combBuf_.end(), 0.0f);
        for (int k = 0; k < 8; ++k) std::fill(diffBuf_[k].begin(), diffBuf_[k].end(), 0.0f);
        for (int k = 0; k < 2; ++k) std::fill(allpassBuf_[k].begin(), allpassBuf_[k].end(), 0.0f);
        std::fill(outDelayBuf_.begin(), outDelayBuf_.end(), 0.0f);
        for (int i = 0; i < 8; ++i) stageState_[i] = 0.0f;
        highCutState1_ = 0.0f;
        highCutState2_ = 0.0f;
        shelfState1_ = 0.0f;
        shelfState2_ = 0.0f;
        std::fill(work_.begin(), work_.end(), 0.0f);
    }

    void process(float *buf, int n) override {
        if (n <= 0) return;
        const int N = n;
        const float invN = 1.0f / (float)N;
        if (dirty_) {
            updateAll();
            dirty_ = false;
        }
        const float dryLin = dryLin_;
        work_.resize((size_t)N);
        std::memcpy(work_.data(), buf, sizeof(float) * (size_t)N);

        for (int i = 0; i < 9; ++i) {
            const int lastWrite = combWritePos_ - 1;
            const int delay = combDelay_[i];
            const int prevDelay = combPrevDelay_[i];
            combReadPos_[i] = (lastWrite + delay) & combMask_;
            if (delay == prevDelay) {
                combChanged_[i] = 0;
            } else {
                combOldReadPos_[i] = (lastWrite + prevDelay) & combMask_;
                combPrevDelay_[i] = delay;
                combChanged_[i] = 1;
            }
        }

        for (int k = 0; k < 8; ++k) {
            const int writePos = diffWritePos_[k];
            const int delay = diffDelay_[k];
            const int early = diffEarlyOffset_[k];
            const int mask = diffMask_[k];
            const int base = writePos - 1;
            const int prevDelay = diffPrevDelay_[k];
            diffReadPos_[k] = (base + delay) & mask;
            diffEarlyReadPos_[k] = (base + early) & mask;
            unsigned char changed;
            if (delay == prevDelay) {
                changed = 0;
            } else {
                diffOldReadPos_[k] = (base + prevDelay) & mask;
                diffPrevDelay_[k] = delay;
                changed = 1;
            }
            diffChanged_[k] = changed;
            const float gain = feedbackGain_[k];
            const float prevGain = diffGainPrev_[k];
            diffGainCur_[k] = gain;
            if (gain == prevGain) {
                diffGainOld_[k] = gain;
            } else {
                if (delay == prevDelay) {
                    diffChanged_[k] = 1;
                    diffOldReadPos_[k] = (base + diffPrevDelay_[k]) & mask;
                }
                diffGainOld_[k] = prevGain;
                diffGainPrev_[k] = gain;
            }
            const float damp = dampingCoef_[k];
            const float prevDamp = dampCoefPrev_[k];
            dampCoefCur_[k] = damp;
            dampCoefRest_[k] = 1.0f - damp;
            if (damp == prevDamp) {
                dampChanged_[k] = 0;
            } else {
                dampChanged_[k] = 1;
                dampCoefOld_[k] = prevDamp;
                dampCoefPrev_[k] = damp;
            }
        }

        commitRamp(highCutRamp_);
        commitRamp(wetRamp_);
        commitRamp(lateRamp_);
        commitRamp(diffusionRamp_);
        commitRamp(densityRamp_);

        for (int idx = 0; idx < N; ++idx) {
            const float remain = (float)(N - idx);
            const float progress = (float)idx;

            float highCutCoef;
            if (highCutRamp_.changed)
                highCutCoef = (highCutRamp_.previous * remain + highCutRamp_.current * progress) * invN;
            else
                highCutCoef = highCutRamp_.current;
            float sample;
            {
                float rest = 1.0f - highCutCoef;
                const float state1 = highCutState1_;
                float filtered = work_[idx];
                filtered = highCutCoef * filtered;
                filtered = state1 * rest + filtered;
                highCutState1_ = filtered;
                rest = highCutState2_ * rest;
                sample = filtered * highCutCoef + rest;
                highCutState2_ = sample;
            }
            if (shelfGainDb_ != 0.0f) {
                const float t = shelfCoef_[0] * sample + shelfState1_;
                const float u = shelfCoef_[1] * sample + shelfState2_;
                const float v = shelfCoef_[2] * sample;
                const float next1 = shelfCoef_[3] * t + u;
                const float next2 = shelfCoef_[4] * t + v;
                sample = t;
                shelfState1_ = next1;
                shelfState2_ = next2;
            }

            float lateGain;
            if (lateRamp_.changed)
                lateGain = (lateRamp_.previous * remain + lateRamp_.current * progress) * invN;
            else
                lateGain = lateRamp_.current;

            {
                int writePos = (combWritePos_ - 1) & combMask_;
                int readPos = (combReadPos_[0] - 1) & combMask_;
                combBuf_[writePos] = sample;
                combWritePos_ = writePos;
                combReadPos_[0] = readPos;
                float feedback;
                if (wetRamp_.changed)
                    feedback = (wetRamp_.previous * remain + wetRamp_.current * progress) * invN;
                else
                    feedback = wetRamp_.current;
                float delayed = combBuf_[readPos] * feedback;
                if (combChanged_[0]) {
                    int oldPos = (combOldReadPos_[0] - 1) & combMask_;
                    combOldReadPos_[0] = oldPos;
                    const float oldSample = combBuf_[oldPos];
                    float a = feedback * remain;
                    const float b = delayed * progress;
                    a = a * oldSample + b;
                    delayed = a * invN;
                }
                sample = delayed + 9.99999968e-21f;
            }

            for (int k = 0; k < 2; ++k) {
                int posA = (allpassPosA_[k] - 1) & allpassMask_[k];
                int posB = (allpassPosB_[k] - 1) & allpassMask_[k];
                allpassPosA_[k] = posA;
                allpassPosB_[k] = posB;
                const float g = 0.63f;
                float buffered = allpassBuf_[k][posB];
                buffered = buffered - g * sample;
                const float writeValue = g * buffered + sample;
                sample = buffered;
                allpassBuf_[k][posA] = writeValue;
            }

            {
                int writePos = (outDelayWritePos_ - 1) & outDelayMask_;
                outDelayWritePos_ = writePos;
                outDelayBuf_[writePos] = sample;
                tapOutputs_[0] = sample;
                for (int k = 0; k < 7; ++k) {
                    int pos = (tapPos_[k] - 1) & outDelayMask_;
                    tapPos_[k] = pos;
                    tapOutputs_[k + 1] = outDelayBuf_[pos];
                }
            }

            float densityGain;
            if (densityRamp_.changed)
                densityGain = (densityRamp_.previous * remain + densityRamp_.current * progress) * invN;
            else
                densityGain = densityRamp_.current;

            for (int ch = 0; ch < 8; ++ch) {
                int readPos = (combReadPos_[ch + 1] - 1) & combMask_;
                combReadPos_[ch + 1] = readPos;
                float late = combBuf_[readPos];
                if (combChanged_[ch + 1]) {
                    int oldPos = (combOldReadPos_[ch + 1] - 1) & combMask_;
                    combOldReadPos_[ch + 1] = oldPos;
                    const float oldSample = combBuf_[oldPos];
                    late = late * progress;
                    late = oldSample * remain + late;
                    late = late * invN;
                }
                int newPos = (diffReadPos_[ch] - 1) & diffMask_[ch];
                diffReadPos_[ch] = newPos;
                float diffused;
                if (diffChanged_[ch]) {
                    int oldPos = (diffOldReadPos_[ch] - 1) & diffMask_[ch];
                    diffOldReadPos_[ch] = oldPos;
                    const float oldSample = diffBuf_[ch][oldPos];
                    const float newSample = diffBuf_[ch][newPos];
                    float a = diffGainOld_[ch] * remain;
                    a = a * oldSample;
                    const float b = diffGainCur_[ch] * progress;
                    diffused = b * newSample + a;
                    diffused = diffused * invN;
                } else {
                    const float gain = diffGainCur_[ch];
                    diffused = diffBuf_[ch][newPos] * gain;
                }
                late = lateGain * late;
                late = diffused + late;
                const float dither = ((ch & 1) == 0) ? 1e-15f : -1e-15f;
                late = late * densityGain + dither;
                if (dampChanged_[ch]) {
                    const float coef = (dampCoefOld_[ch] * remain + dampCoefCur_[ch] * progress) * invN;
                    const float state = stageState_[ch];
                    late = late - state;
                    late = coef * late + state;
                    stageState_[ch] = late;
                } else {
                    const float state = stageState_[ch];
                    late = dampCoefCur_[ch] * late;
                    late = dampCoefRest_[ch] * state + late;
                    stageState_[ch] = late;
                }
                diffWritePos_[ch] = (diffWritePos_[ch] - 1) & diffMask_[ch];
            }

            {
                float mixAmount;
                if (diffusionRamp_.changed)
                    mixAmount = (diffusionRamp_.previous * remain + diffusionRamp_.current * progress) * invN;
                else
                    mixAmount = diffusionRamp_.current;
                const float a0 = stageState_[0], a1 = stageState_[1];
                const float a2 = stageState_[2], a3 = stageState_[3];
                const float a4 = stageState_[4], a5 = stageState_[5];
                const float a6 = stageState_[6], a7 = stageState_[7];
                const float v0 = a0 + a1 * mixAmount;
                const float v1 = a1 - a0 * mixAmount;
                const float v2 = a2 + a3 * mixAmount;
                const float v3 = v2 - v0 * mixAmount;
                const float v4 = v0 + v2 * mixAmount;
                const float v5 = a3 - a2 * mixAmount;
                const float v6 = v1 + v5 * mixAmount;
                const float v7 = v5 - v1 * mixAmount;
                const float v8 = a4 + a5 * mixAmount;
                const float v9 = a5 - a4 * mixAmount;
                const float v10 = a6 + a7 * mixAmount;
                const float v11 = v8 + v10 * mixAmount;
                const float v12 = v10 - v8 * mixAmount;
                const float v13 = a7 - a6 * mixAmount;
                const float v14 = v4 + v11 * mixAmount;
                const float v15 = v9 + v13 * mixAmount;
                const float v16 = v13 - v9 * mixAmount;
                const float v17 = v11 - v4 * mixAmount;
                const float out17 = v6 + v15 * mixAmount;
                const float out18 = v3 + v12 * mixAmount;
                const float out19 = v7 + v16 * mixAmount;
                const float out20 = v17;
                const float out21 = v15 - v6 * mixAmount;
                const float out22 = v12 - v3 * mixAmount;
                const float out23 = v16 - v7 * mixAmount;
                diffBuf_[0][diffWritePos_[0]] = out17;
                diffBuf_[1][diffWritePos_[1]] = out18;
                diffBuf_[2][diffWritePos_[2]] = out19;
                diffBuf_[3][diffWritePos_[3]] = out20;
                diffBuf_[4][diffWritePos_[4]] = out21;
                diffBuf_[5][diffWritePos_[5]] = out22;
                diffBuf_[6][diffWritePos_[6]] = out23;
                diffBuf_[7][diffWritePos_[7]] = v14;
            }

            float earlyDirect = 0.0f;
            float earlyDiffused = 0.0f;
            for (int j = 0; j < 8; ++j) {
                int readPos = (diffEarlyReadPos_[j] - 1) & diffMask_[j];
                diffEarlyReadPos_[j] = readPos;
                const float tap = tapOutputs_[j];
                const float diffused = diffBuf_[j][readPos];
                earlyDirect = tap + earlyDirect;
                earlyDiffused = diffused + earlyDiffused;
            }
            float out = earlyDirect + earlyDiffused;
            if (dryLin != 0.0f) out = work_[idx] * dryLin + out;
            buf[idx] = out;
        }
    }

private:
    static void commitRamp(Ramp &ramp) {
        const float incoming = ramp.next;
        const float prev = ramp.applied;
        ramp.current = incoming;
        if (incoming != prev) {
            ramp.previous = prev;
            ramp.applied = incoming;
            ramp.changed = 1;
        } else {
            ramp.changed = 0;
        }
    }

    void applyTapTiming(TapTiming timing) {
        tapBaseSec_ = timing.baseSec;
        allpassMaxSec_ = timing.maxSec;
    }

    void setDiffusionTiming(float base, float rate) {
        float earlySec = rate * 0.0015f;
        float delaySec = base;
        for (int k = 0; k < 8; ++k) {
            const float scaled = delaySec * rate;
            const int early = (int)((double)earlySec + 0.5);
            earlySec = earlySec * 1.47f;
            const int delay = (int)((double)scaled + 0.5);
            const int pos = diffWritePos_[k];
            const int mask = diffMask_[k];
            stageDelaySec_[k] = delaySec;
            delaySec = delaySec * 1.32f;
            const int basePos = pos - 1;
            diffEarlyOffset_[k] = early;
            diffDelay_[k] = delay;
            diffEarlyReadPos_[k] = (basePos + early) & mask;
            diffReadPos_[k] = (basePos + delay) & mask;
        }
    }

    void updateDecay() {
        float decay = current_[kDecayMs];
        if (decay < 100.0f) { decay = 100.0f; current_[kDecayMs] = 100.0f; }
        else if (decay > 20000.0f) { decay = 20000.0f; current_[kDecayMs] = 20000.0f; }
        for (int k = 0; k < 8; ++k) {
            if (current_[kDecayMs] == 0.0f) continue;
            const float delaySec = stageDelaySec_[k];
            const float gainExp = (delaySec * -59999.9961f) / current_[kDecayMs];
            feedbackGain_[k] = std::exp2(gainExp * kDbToExp);
            const float dampExp =
                ((delaySec * -5999999.5f) / (current_[kDecayMs] * current_[kHfRatio]) - gainExp) * kDbToExp;
            const float dampLevel = std::exp2(dampExp);
            float coef;
            computeLowpassCoef(dampLevel, current_[kHfRefHz], (float)sampleRate_, coef);
            dampingCoef_[k] = 1.0f - coef;
        }
        updateMix();
    }

    void updateEarlyDelay() {
        float early = current_[kEarlyDelayMs];
        if (early < 0.0f) { early = 0.0f; current_[kEarlyDelayMs] = 0.0f; }
        else if (early > 300.0f) { early = 300.0f; current_[kEarlyDelayMs] = 300.0f; }
        current_[kEarlyDelayMs] = early;
        const float earlySec = early * 0.001f;
        int samples = (int)(earlySec * (float)sampleRate_);
        if (samples == 0) samples = 1;
        combDelay_[0] = samples;
        updateLateDelay();
    }

    void updateLateDelay() {
        float late = current_[kLateDelayMs];
        if (late < 0.0f) { late = 0.0f; current_[kLateDelayMs] = 0.0f; }
        else if (late > 100.0f) { late = 100.0f; current_[kLateDelayMs] = 100.0f; }
        current_[kLateDelayMs] = late;
        const float base = (current_[kEarlyDelayMs] + late) * 0.001f;
        applyTapTiming(computeTapTiming(base));
    }

    void updateHfReference() {
        float value = current_[kHfRefHz];
        if (value < 20.0f) { value = 20.0f; current_[kHfRefHz] = 20.0f; }
        else if (value > 20000.0f) { value = 20000.0f; current_[kHfRefHz] = 20000.0f; }
        current_[kHfRefHz] = value;
        updateDecay();
    }

    void updateHfRatio() {
        float value = current_[kHfRatio];
        if (value < 10.0f) { value = 10.0f; current_[kHfRatio] = 10.0f; }
        else if (value > 200.0f) { value = 200.0f; current_[kHfRatio] = 200.0f; }
        current_[kHfRatio] = value;
        updateDecay();
    }

    void updateDiffusion() {
        float value = current_[kDiffusion];
        if (value < 0.0f) { value = 0.0f; current_[kDiffusion] = 0.0f; }
        else if (value > 100.0f) { value = 100.0f; current_[kDiffusion] = 100.0f; }
        current_[kDiffusion] = value;
        const float angle = value * 0.00785398204f;
        diffusionRamp_.next = std::tan(angle);
        const float c = std::cos(angle);
        densityRamp_.next = c * (c * c);
    }

    void updateDensity() {
        float value = current_[kDensity];
        if (value < 0.0f) { value = 0.0f; current_[kDensity] = 0.0f; }
        else if (value > 100.0f) { value = 100.0f; current_[kDensity] = 100.0f; }
        current_[kDensity] = value;
        float linear = current_[kDensity] * 0.01f;
        const float scaled = current_[kDensity] * 0.009f;
        linear = linear * linear;
        linear = linear * scaled + 0.1f;
        float density;
        if (linear < 0.1f) density = 0.1f;
        else if (linear > 1.0f) density = 1.0f;
        else density = linear;
        setDiffusionTiming(density * 0.061f, (float)sampleRate_);
        updateDecay();
    }

    void updateShelfFreq() {
        float value = current_[kShelfFreqHz];
        if (value < 20.0f) { value = 20.0f; current_[kShelfFreqHz] = 20.0f; }
        else if (value > 1000.0f) { value = 1000.0f; current_[kShelfFreqHz] = 1000.0f; }
        current_[kShelfFreqHz] = value;
        updateShelfGain();
    }

    void updateShelfGain() {
        float gainDb = current_[kShelfGainDb];
        if (gainDb < -48.0f) { gainDb = -48.0f; current_[kShelfGainDb] = -48.0f; }
        else if (gainDb > 12.0f) { gainDb = 12.0f; current_[kShelfGainDb] = 12.0f; }
        current_[kShelfGainDb] = gainDb;
        shelfGainDb_ = gainDb;
        const float angle = (current_[kShelfFreqHz] * kPi) / (float)sampleRate_;
        const float t = std::tan(angle);
        const float e = std::exp(gainDb * -0.0575646274f);
        const float k = t * e;
        const float norm = 1.0f / ((k + 1.41421354f) * k + 1.0f);
        const float tt = t * t;
        shelfCoef_[0] = norm * (((t + 1.41421354f) * t) + 1.0f);
        shelfCoef_[1] = norm * ((tt * 2.0f) + -2.0f);
        shelfCoef_[2] = norm * (((t - 1.41421354f) * t) + 1.0f);
        shelfCoef_[3] = norm * (2.0f - tt * 2.0f);
        shelfCoef_[4] = -(norm + ((k - 1.41421354f) * k) * norm);
    }

    void updateHighCut() {
        float value = current_[kHighCutHz];
        if (value < 20.0f) { value = 20.0f; current_[kHighCutHz] = 20.0f; }
        else if (value > 20000.0f) { value = 20000.0f; current_[kHighCutHz] = 20000.0f; }
        current_[kHighCutHz] = value;
        float coef;
        computeLowpassCoef(0.84139514f, current_[kHighCutHz], (float)sampleRate_, coef);
        highCutRamp_.next = 1.0f - coef;
    }

    void updateMix() {
        float mix = current_[kMix];
        if (mix < 0.0f) { mix = 0.0f; current_[kMix] = 0.0f; }
        else if (mix > 100.0f) { mix = 100.0f; current_[kMix] = 100.0f; }
        current_[kMix] = mix;
        const float wetDb = current_[kWetDb];
        float wetLin = 0.0f;
        if (wetDb > -80.0f) wetLin = std::exp2(wetDb * kDbToExp);
        const float dryPart = current_[kMix] * 0.01f;
        const float wetPart = 1.0f - dryPart;
        const float sq = dryPart * dryPart;
        const float energy = (wetPart * wetPart) + sq;
        const float scale = std::sqrt(2.0f / energy);
        const float wetScale = scale * wetLin;
        wetRamp_.next = wetScale * (0.353553385f * wetPart);
        float sum = 0.0f;
        for (int k = 0; k < 8; ++k) sum = feedbackGain_[k] * feedbackGain_[k] + sum;
        const float mean = sum / 8.0f;
        float norm = 1.0f;
        if (mean != 1.0f) {
            float ratio = mean / (1.0f - mean);
            ratio = ratio + 1.0f;
            if (ratio > 0.0f) norm = std::sqrt(ratio);
        }
        lateRamp_.next = ((wetScale * dryPart) / norm) * 0.353553385f;
    }

    void updateWet() {
        float value = current_[kWetDb];
        if (value < -80.0f) { value = -80.0f; current_[kWetDb] = -80.0f; }
        else if (value > 20.0f) { value = 20.0f; current_[kWetDb] = 20.0f; }
        current_[kWetDb] = value;
        updateMix();
    }

    void updateAll() {
        for (int i = 0; i < kParamCount; ++i) {
            if (current_[i] != target_[i]) {
                current_[i] = target_[i];
                switch (i) {
                    case kDecayMs: updateDecay(); break;
                    case kEarlyDelayMs: updateEarlyDelay(); break;
                    case kLateDelayMs: updateLateDelay(); break;
                    case kHfRefHz: updateHfReference(); break;
                    case kHfRatio: updateHfRatio(); break;
                    case kDiffusion: updateDiffusion(); break;
                    case kDensity: updateDensity(); break;
                    case kShelfFreqHz: updateShelfFreq(); break;
                    case kShelfGainDb: updateShelfGain(); break;
                    case kHighCutHz: updateHighCut(); break;
                    case kMix: updateMix(); break;
                    case kWetDb: updateWet(); break;
                }
            }
        }
    }

    void setup() {
        const float rate = (float)sampleRate_;
        combDelay_[0] = (int)(rate * 0.04f);
        applyTapTiming(computeTapTiming(0.06f));
        for (int i = 0; i < 9; ++i) combPrevDelay_[i] = combDelay_[i];
        {
            float tapSec = 0.005f;
            for (int k = 0; k < 7; ++k) {
                const float scaled = tapSec * rate;
                tapDelaySec_[k] = tapSec;
                tapSec = tapSec * 1.59f;
                const int samples = (int)scaled;
                tapPos_[k] = samples - 1;
            }
        }
        const float allpassSec[2] = {0.0059f, 0.0077f};
        for (int k = 0; k < 2; ++k) {
            const int samples = (int)(allpassSec[k] * rate);
            allpassPosB_[k] = samples - 1;
        }
        setDiffusionTiming(0.061f, rate);
        for (int k = 0; k < 8; ++k) {
            diffPrevDelay_[k] = diffDelay_[k];
            diffChanged_[k] = 0;
            dampChanged_[k] = 0;
        }
        for (int k = 0; k < 8; ++k) {
            const int size = nextPow2((int)(stageDelaySec_[k] * rate) + 1);
            diffWritePos_[k] = 0;
            diffSize_[k] = size;
            diffMask_[k] = size - 1;
        }
        for (int k = 0; k < 2; ++k) {
            const int size = nextPow2((int)(allpassSec[k] * rate) + 1);
            allpassPosA_[k] = 0;
            allpassSize_[k] = size;
            allpassMask_[k] = size - 1;
        }
        {
            const float span = allpassMaxSec_ + 0.4f - tapBaseSec_;
            const int size = nextPow2((int)(span * rate) + 1);
            combMask_ = size - 1;
            combSize_ = size;
        }
        {
            const float span = tapDelaySec_[6] * rate;
            const int size = nextPow2((int)span + 1);
            outDelayMask_ = size - 1;
            outDelaySize_ = size;
        }
        combBuf_.assign((size_t)combSize_, 0.0f);
        for (int k = 0; k < 8; ++k) diffBuf_[k].assign((size_t)diffSize_[k], 0.0f);
        for (int k = 0; k < 2; ++k) allpassBuf_[k].assign((size_t)allpassSize_[k], 0.0f);
        outDelayBuf_.assign((size_t)outDelaySize_, 0.0f);
        for (int k = 0; k < 8; ++k) {
            dampingCoef_[k] = 0.4f;
            dampCoefCur_[k] = 0.4f;
            dampCoefRest_[k] = 0.6f;
            dampCoefOld_[k] = 0.4f;
            dampCoefPrev_[k] = 0.4f;
            feedbackGain_[k] = 0.32f;
            diffGainCur_[k] = 0.32f;
            diffGainPrev_[k] = 0.32f;
            diffGainOld_[k] = 0.32f;
        }
        highCutRamp_ = {0.98f, 0.98f, 0.98f, 0.98f, 0};
        wetRamp_ = {0.0f, 0.0f, 0.0f, 0.0f, 0};
        lateRamp_ = {0.0f, 0.0f, 0.0f, 0.0f, 0};
        diffusionRamp_ = {1.0f, 1.0f, 1.0f, 1.0f, 0};
        densityRamp_ = {0.25f, 1.0f, 1.0f, 1.0f, 0};
        reset();
        static const float kDefaults[kParamCount] = {
            1500.0f, 20.0f, 40.0f, 5000.0f, 50.0f, 100.0f,
            100.0f, 250.0f, 0.0f, 20000.0f, 50.0f, -6.0f
        };
        for (int i = 0; i < kParamCount; ++i) {
            target_[i] = kDefaults[i];
            current_[i] = kDefaults[i];
        }
        dryDb_ = 0.0f;
        dryLin_ = (0.0f > -80.0f) ? std::exp2(0.0f * kDbToExp) : 0.0f;
        updateDecay();
        updateEarlyDelay();
        updateLateDelay();
        updateHfReference();
        updateHfRatio();
        updateDiffusion();
        updateDensity();
        updateShelfFreq();
        updateShelfGain();
        updateHighCut();
        updateMix();
        updateWet();
    }

    int sampleRate_;
    float target_[kParamCount] = {0};
    float current_[kParamCount] = {0};
    float dryDb_ = 0.0f;
    float dryLin_ = 0.0f;
    bool dirty_ = false;

    float stageDelaySec_[8] = {0};
    float feedbackGain_[8] = {0};
    float dampingCoef_[8] = {0};
    int combDelay_[9] = {0};
    int combPrevDelay_[9] = {0};
    int combSize_ = 0;
    int combMask_ = 0;
    int combWritePos_ = 0;
    int combReadPos_[9] = {0};
    int combOldReadPos_[9] = {0};
    unsigned char combChanged_[9] = {0};
    float tapBaseSec_ = 0.0f;
    float allpassMaxSec_ = 0.0f;
    std::vector<float> combBuf_;

    int diffDelay_[8] = {0};
    int diffPrevDelay_[8] = {0};
    int diffEarlyOffset_[8] = {0};
    int diffMask_[8] = {0};
    int diffSize_[8] = {0};
    int diffWritePos_[8] = {0};
    int diffReadPos_[8] = {0};
    int diffOldReadPos_[8] = {0};
    int diffEarlyReadPos_[8] = {0};
    std::vector<float> diffBuf_[8];
    float diffGainCur_[8] = {0};
    float diffGainPrev_[8] = {0};
    float diffGainOld_[8] = {0};
    unsigned char diffChanged_[8] = {0};

    float dampCoefCur_[8] = {0};
    float dampCoefOld_[8] = {0};
    float dampCoefPrev_[8] = {0};
    float dampCoefRest_[8] = {0};
    unsigned char dampChanged_[8] = {0};
    float stageState_[8] = {0};

    Ramp highCutRamp_;
    Ramp wetRamp_;
    Ramp lateRamp_;
    Ramp diffusionRamp_;
    Ramp densityRamp_;

    int allpassSize_[2] = {0};
    int allpassMask_[2] = {0};
    int allpassPosA_[2] = {0};
    int allpassPosB_[2] = {0};
    std::vector<float> allpassBuf_[2];

    float tapDelaySec_[7] = {0};
    int tapPos_[7] = {0};
    int outDelaySize_ = 0;
    int outDelayMask_ = 0;
    int outDelayWritePos_ = 0;
    std::vector<float> outDelayBuf_;
    float tapOutputs_[8] = {0};

    float shelfCoef_[5] = {0};
    float shelfState1_ = 0.0f;
    float shelfState2_ = 0.0f;
    float shelfGainDb_ = 0.0f;
    float highCutState1_ = 0.0f;
    float highCutState2_ = 0.0f;
    std::vector<float> work_;
};

}

std::unique_ptr<Dsp> makeReverb(int sampleRate) {
    return std::unique_ptr<Dsp>(new ReverbDsp(sampleRate));
}

}
