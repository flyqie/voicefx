#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"

#include <cmath>

namespace voicefx {

namespace {

enum FilterType {
    kLowPass = 1,
    kHighPass = 4,
    kPeaking = 7,
    kHighShelf = 8,
    kLowShelf = 9,
    kBandPass = 10,
    kNotch = 11,
    kAllPass = 12,
    kLowPassOnePole = 13,
    kHighPassOnePole = 14
};

class MultibandEqDsp : public Dsp {
public:
    explicit MultibandEqDsp(int sampleRate) : sampleRate_(sampleRate) {
        for (int b = 0; b < kBandCount; ++b) {
            type_[b] = kLowPass;
            freq_[b] = 8000.0f;
            q_[b] = 0.7070000171661377f;
            gain_[b] = 0.0f;
            version_[b] = 1;
            appliedVersion_[b] = 0;
            appliedType_[b] = kLowPass;
            for (int k = 0; k < 5; ++k) currentCoef_[b][k] = targetCoef_[b][k] = stepCoef_[b][k] = 0.0f;
            for (int s = 0; s < 8; ++s) state_[b][s] = 0.0f;
        }
    }

    void setInt(int index, int value) override {
        if (index < 0 || index >= 20 || (index & 3) != 0) return;
        const int band = index >> 2;
        type_[band] = value;
        ++version_[band];
    }

    void setFloat(int index, float value) override {
        if (index < 0 || index >= 20) return;
        const int band = index >> 2;
        const int sub = index & 3;
        if (sub == 1) freq_[band] = value;
        else if (sub == 2) q_[band] = value;
        else if (sub == 3) gain_[band] = value;
        else return;
        ++version_[band];
    }

    void reset() override {
        for (int b = 0; b < kBandCount; ++b) {
            for (int s = 0; s < 8; ++s) state_[b][s] = 0.0f;
            appliedVersion_[b] = 0;
        }
    }

    void process(float *buf, int n) override {
        if (n <= 0) return;
        for (int b = 0; b < kBandCount; ++b) {
            if (appliedVersion_[b] == version_[b]) continue;
            const int newType = type_[b];
            const int oldType = appliedType_[b];
            const bool wasApplied = (appliedVersion_[b] != 0);
            appliedVersion_[b] = version_[b];
            appliedType_[b] = newType;
            designBand(b, newType);
            if (wasApplied && oldType != newType) {
                for (int k = 0; k < 5; ++k) {
                    currentCoef_[b][k] = targetCoef_[b][k];
                    stepCoef_[b][k] = 0.0f;
                }
            } else {
                for (int k = 0; k < 5; ++k)
                    stepCoef_[b][k] = (targetCoef_[b][k] - currentCoef_[b][k]) / (float)n;
            }
        }

        for (int b = 0; b < kBandCount; ++b) {
            if (appliedType_[b] == 0) continue;
            const int type = appliedType_[b];
            const float *current = currentCoef_[b];
            const float *step = stepCoef_[b];
            float *state = state_[b];
            float ramp[5] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
            if (type == kLowPassOnePole || type == kHighPassOnePole) {
                for (int i = 0; i < n; ++i) {
                    const float b0 = ramp[0] + current[0];
                    const float a1 = ramp[3] + current[3];
                    const float b1 = ramp[1] + current[1];
                    ramp[0] += step[0];
                    ramp[1] += step[1];
                    ramp[3] += step[3];
                    const float x = buf[i];
                    const float y = fmaRn(b0, x, state[0]);
                    state[0] = fmaRn(x, b1, -(y * a1));
                    buf[i] = y;
                }
            } else {
                const int sections = (type == 2 || type == 5) ? 2 : (type == 3 || type == 6) ? 4 : 1;
                for (int i = 0; i < n; ++i) {
                    const float b0 = ramp[0] + current[0];
                    const float b1 = ramp[1] + current[1];
                    const float b2 = ramp[2] + current[2];
                    const float a1 = ramp[3] + current[3];
                    const float a2 = ramp[4] + current[4];
                    ramp[0] += step[0];
                    ramp[1] += step[1];
                    ramp[2] += step[2];
                    ramp[3] += step[3];
                    ramp[4] += step[4];
                    float x = buf[i];
                    for (int s = 0; s < sections; ++s) {
                        float *q = state + 2 * s;
                        const float y = fmaRn(b0, x, q[0]);
                        const float nextLow = fmaRn(-a1, y, fmaRn(b1, x, q[1]));
                        const float nextHigh = fmaRn(-a2, y, x * b2);
                        q[0] = nextLow;
                        q[1] = nextHigh;
                        x = y;
                    }
                    buf[i] = x;
                }
            }
            for (int k = 0; k < 5; ++k) {
                currentCoef_[b][k] = targetCoef_[b][k];
                stepCoef_[b][k] = 0.0f;
            }
        }
    }

private:
    static constexpr int kBandCount = 5;
    static constexpr float kHalfDbToExp = 0.08304820209741592f;

    void designBand(int band, int type) {
        const float w =
            std::fmax(std::fmin(freq_[band] / ((float)sampleRate_ * 0.5f), 0.949999988079071f),
                       0.0010000000474974513f) * kPi;
        const float sinx = std::sin(w);
        const float cosx = std::cos(w);
        float q = q_[band];
        if (type == 2 || type == 5) q = std::sqrt(q);
        else if (type == 3 || type == 6) q = std::sqrt(std::sqrt(q));
        const float twoQ = q + q;
        const float twoCos = cosx * -2.0f;
        const float gain = std::exp2(gain_[band] * kHalfDbToExp);
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a0 = 1.0f, a1 = 0.0f, a2 = 0.0f;
        switch (type) {
            case 1: case 2: case 3: {
                const float alpha = sinx / twoQ;
                b1 = 1.0f - cosx;
                b0 = b1 * 0.5f;
                b2 = b0;
                a0 = alpha + 1.0f;
                a1 = twoCos;
                a2 = 1.0f - alpha;
                break;
            }
            case 4: case 5: case 6: {
                const float alpha = sinx / twoQ;
                const float s = cosx + 1.0f;
                b0 = s * 0.5f;
                b1 = -s;
                b2 = b0;
                a0 = alpha + 1.0f;
                a1 = twoCos;
                a2 = 1.0f - alpha;
                break;
            }
            case 7: {
                const float ap1 = gain + 1.0f;
                const float am1 = gain + -1.0f;
                const float twoA = gain + gain;
                const float root = std::sqrt(twoA);
                const float cosAplus = cosx * ap1;
                const float cosAminus = cosx * am1;
                const float numBase = ap1 - cosAminus;
                const float denBase = cosAminus + ap1;
                const float alpha = sinx * root;
                const float midCoef = am1 - cosAplus;
                const float midSum = cosAplus + am1;
                b0 = (numBase + alpha) * gain;
                b1 = midCoef * twoA;
                b2 = (numBase - alpha) * gain;
                a0 = denBase + alpha;
                a1 = midSum * -2.0f;
                a2 = denBase - alpha;
                break;
            }
            case 8: {
                const float ap1 = gain + 1.0f;
                const float am1 = gain + -1.0f;
                const float twoA = gain + gain;
                const float root = std::sqrt(twoA);
                const float cosAplus = cosx * ap1;
                const float cosAminus = cosx * am1;
                const float denBase = cosAminus + ap1;
                const float numBase = ap1 - cosAminus;
                const float alpha = sinx * root;
                const float midCoef = am1 - cosAplus;
                const float negTwoA = gain * -2.0f;
                b0 = (denBase + alpha) * gain;
                b1 = negTwoA * (cosAplus + am1);
                b2 = (denBase - alpha) * gain;
                a0 = numBase + alpha;
                a1 = midCoef + midCoef;
                a2 = numBase - alpha;
                break;
            }
            case 9: {
                const float alpha = sinx / twoQ;
                const float scaledDown = alpha / gain;
                const float scaledUp = alpha * gain;
                b0 = scaledUp + 1.0f;
                b1 = twoCos;
                b2 = 1.0f - scaledUp;
                a0 = scaledDown + 1.0f;
                a1 = twoCos;
                a2 = 1.0f - scaledDown;
                break;
            }
            case 10: {
                const float alpha = sinx / twoQ;
                b0 = alpha;
                b1 = 0.0f;
                b2 = -alpha;
                a0 = alpha + 1.0f;
                a1 = twoCos;
                a2 = 1.0f - alpha;
                break;
            }
            case 11: {
                const float alpha = sinx / twoQ;
                b0 = 1.0f;
                b1 = twoCos;
                b2 = 1.0f;
                a0 = alpha + 1.0f;
                a1 = twoCos;
                a2 = 1.0f - alpha;
                break;
            }
            case 12: {
                const float alpha = sinx / twoQ;
                b0 = 1.0f - alpha;
                b1 = twoCos;
                b2 = alpha + 1.0f;
                a0 = alpha + 1.0f;
                a1 = twoCos;
                a2 = 1.0f - alpha;
                break;
            }
            case 13: {
                const float e = std::exp(-w);
                b0 = 1.0f - e;
                b1 = 0.0f;
                b2 = 0.0f;
                a0 = 1.0f;
                a1 = -e;
                a2 = 0.0f;
                break;
            }
            case 14: {
                const float d = 1.0f / (w + 1.0f);
                b0 = d;
                b1 = -d;
                b2 = 0.0f;
                a0 = 1.0f;
                a1 = fmaRn(w, d, -d);
                a2 = 0.0f;
                break;
            }
            default:
                break;
        }
        const float inv = 1.0f / a0;
        targetCoef_[band][0] = b0 * inv;
        targetCoef_[band][1] = b1 * inv;
        targetCoef_[band][2] = b2 * inv;
        targetCoef_[band][3] = a1 * inv;
        targetCoef_[band][4] = a2 * inv;
    }

    int sampleRate_;
    int type_[kBandCount];
    float freq_[kBandCount], q_[kBandCount], gain_[kBandCount];
    int version_[kBandCount], appliedVersion_[kBandCount], appliedType_[kBandCount];
    float currentCoef_[kBandCount][5], targetCoef_[kBandCount][5], stepCoef_[kBandCount][5];
    float state_[kBandCount][8];
};

}

std::unique_ptr<Dsp> makeMultibandEq(int sampleRate) {
    return std::unique_ptr<Dsp>(new MultibandEqDsp(sampleRate));
}

}
