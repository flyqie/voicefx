#include "dsp.h"
#include "dsp_common.h"
#include "fma.h"
#include "pitch_fft.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "tables/hann_window.inc"

namespace voicefx {

namespace {

struct FftBuffers {
    float data[8192];
    float twiddle[2048];
    int scratch[4096];
    float analysisFreq[4096];
    float analysisMagn[4096];
    float synthesisFreq[4096];
    float synthesisMagn[4096];
};

FftBuffers &fftBuffers() {
    static FftBuffers buffers = {};
    return buffers;
}

float atan2OrAxis(float y, float x) {
    if (y == 0.0f) return 0.0f;
    if (x == 0.0f) return (y > 0.0f) ? 1.5707963705062866f : -1.5707963705062866f;
    return std::atan2(y, x);
}

class PitchShiftDsp : public Dsp {
public:
    explicit PitchShiftDsp(int sampleRate) : sampleRate_(sampleRate) {
        fillCosTable(cosTable_);
        buildTwiddle();
        buildWindow();
        initChannel();
    }

    void setFloat(int index, float value) override {
        const float oldPitch = pitch_;
        bool fftChanged = false;
        bool overlapChanged = false;
        switch (index) {
            case 0:
                pitch_ = value;
                if (value == 0.0f) pitch_ = 1.0f;
                break;
            case 1: {
                int size = 4096;
                for (int candidate = 256; candidate <= 4096; candidate *= 2) {
                    if ((float)candidate >= value) { size = candidate; break; }
                }
                if (size != fftSize_) { fftSize_ = size; fftChanged = true; }
                break;
            }
            case 2:
                if (overlap_ != 4) { overlap_ = 4; overlapChanged = true; }
                break;
            case 3:
                maxChannels_ = (int)value;
                break;
            default:
                break;
        }
        if (fftChanged) buildTwiddle();
        if (fftChanged || overlapChanged) buildWindow();
        if (oldPitch != pitch_) channel_.resetFlag = 1;
        int levels = 0;
        for (int t = fftSize_; t >= 2; t >>= 1) ++levels;
        log2n_ = levels;
    }

    void reset() override {
        std::fill(channel_.inputFifo.begin(), channel_.inputFifo.end(), 0.0f);
        std::fill(channel_.outputFifo.begin(), channel_.outputFifo.end(), 0.0f);
        std::fill(channel_.lastPhase.begin(), channel_.lastPhase.end(), 0.0f);
        std::fill(channel_.sumPhase.begin(), channel_.sumPhase.end(), 0.0f);
        std::fill(channel_.overlapAcc.begin(), channel_.overlapAcc.end(), 0.0f);
        FftBuffers &fft = fftBuffers();
        std::memset(fft.data, 0, sizeof(fft.data));
        std::memset(fft.analysisFreq, 0, sizeof(fft.analysisFreq));
        std::memset(fft.analysisMagn, 0, sizeof(fft.analysisMagn));
        std::memset(fft.synthesisFreq, 0, sizeof(fft.synthesisFreq));
        std::memset(fft.synthesisMagn, 0, sizeof(fft.synthesisMagn));
        channel_.writePos = 0;
        channel_.resetFlag = 0;
    }

    void process(float *buf, int n) override {
        const float pitch = pitch_;
        const int N = fftSize_;
        const int overlap = overlap_;
        const int step = N / overlap;
        const int latency = N - step;
        channel_.fftSize = N;
        channel_.log2n = log2n_;

        float sum = 0.0f;
        for (int k = 0; k < n; ++k) sum = std::fabs(buf[k]) + sum;
        if (!(sum >= 0.001f)) {
            for (int k = 0; k < n; ++k) buf[k] = 0.0f;
            return;
        }
        if (channel_.writePos == 0) channel_.writePos = latency;
        if (channel_.resetFlag) {
            channel_.resetFlag = 0;
            std::memset(channel_.lastPhase.data(), 0, 2052 * sizeof(float));
            std::memset(channel_.sumPhase.data(), 0, 2052 * sizeof(float));
        }

        const float freqPerBin = (float)sampleRate_ / (float)N;
        const float expected = ((float)step * kTwoPi) / (float)N;
        const float freqScale = ((float)overlap * kInv2Pi) * freqPerBin;
        for (int k = 0; k < n; ++k) {
            int writePos = channel_.writePos;
            channel_.inputFifo[writePos] = buf[k];
            buf[k] = channel_.outputFifo[writePos - latency];
            ++writePos;
            channel_.writePos = writePos;
            if (writePos >= N) {
                channel_.writePos = latency;
                processFrame(pitch, N, step, freqPerBin, expected, freqScale);
            }
        }
    }

private:
    struct Channel {
        std::vector<float> inputFifo;
        std::vector<float> outputFifo;
        std::vector<float> lastPhase;
        std::vector<float> sumPhase;
        std::vector<float> overlapAcc;
        int writePos = 0;
        int fftSize = 0;
        int log2n = 0;
        unsigned char resetFlag = 0;
    };

    void initChannel() {
        channel_.inputFifo.assign(4096, 0.0f);
        channel_.outputFifo.assign(4096, 0.0f);
        channel_.lastPhase.assign(2052, 0.0f);
        channel_.sumPhase.assign(2052, 0.0f);
        channel_.overlapAcc.assign(4096, 0.0f);
        channel_.writePos = 0;
        channel_.resetFlag = 0;
    }

    void buildTwiddle() {
        FftBuffers &fft = fftBuffers();
        const int N = fftSize_;
        const int quarter = N >> 2;
        fft.twiddle[0] = 1.0f;
        fft.twiddle[1] = 0.0f;
        const float cos45 = cosTable_[4096];
        fft.twiddle[quarter] = cos45;
        fft.twiddle[quarter + 1] = cos45;
        for (int j = 2; j < quarter; j += 2) {
            const float x = ((float)j * 0.125f) / (float)quarter;
            const float c = cosLookup(cosTable_, x);
            const float s = sinLookup(cosTable_, x);
            fft.twiddle[j] = c;
            fft.twiddle[j + 1] = s;
            const int mirror = (N / 2) - j;
            fft.twiddle[mirror] = s;
            fft.twiddle[mirror + 1] = c;
        }
        pitch_fft::digitReversePlain(fft.twiddle, N / 2, fft.scratch);
    }

    void buildWindow() {
        const int N = fftSize_;
        window_.assign((size_t)N, 0.0f);
        const float norm = std::sqrt(((float)N * 0.25f) * (float)overlap_);
        for (int i = 0; i < N; ++i) {
            float value;
            if (N == 1024) {
                value = (i >= 513) ? kHannWindow513[1024 - i] : kHannWindow513[i];
            } else {
                const float scaled = ((float)i * 1024.0f) / (float)N;
                const float folded = (scaled > 512.0f) ? (1024.0f - scaled) : scaled;
                const float floored = std::trunc(folded);
                const int base = (int)folded;
                value = kHannWindow513[base];
                if (folded != floored) {
                    const int neighbor = (scaled > 512.0f) ? (base - 1) : (base + 1);
                    if (neighbor >= 0)
                        value = fmaRn(kHannWindow513[neighbor] - value, folded - floored, value);
                }
            }
            window_[i] = value / norm;
        }
    }

    void processFrame(float pitch, int N, int step, float freqPerBin, float expected, float freqScale) {
        FftBuffers &fft = fftBuffers();
        float *data = fft.data;
        const int half = N / 2;

        for (int i = 0; i < N; ++i) {
            data[2 * i] = channel_.inputFifo[i] * window_[i];
            data[2 * i + 1] = 0.0f;
        }
        pitch_fft::forward(data, fft.twiddle, fft.scratch, N);

        for (int b0 = 0; b0 <= half; b0 += 4) {
            for (int j = 0; j < 4; ++j) {
                const int b = b0 + j;
                const float re = data[2 * b];
                const float im = data[2 * b + 1];
                const float ph = atan2OrAxis(im, re);
                const float old = channel_.lastPhase[b];
                channel_.lastPhase[b] = ph;
                float tmp = ph - fmaRn((float)b, expected, old);
                int q = (int)(tmp * kInvPiVec);
                if (q < 0) q = q & ~1;
                else q = q + (q & 1);
                tmp = fmaRn(-kPi, (float)q, tmp);
                fft.analysisFreq[b] = fmaRn(freqScale, tmp, (float)b * freqPerBin);
                const float s = fmaRn(im, im, re * re);
                const float mag = std::sqrt(s);
                fft.analysisMagn[b] = mag + mag;
            }
        }

        if (N > 0) {
            std::memset(fft.synthesisMagn, 0, sizeof(float) * (size_t)N);
            std::memset(fft.synthesisFreq, 0, sizeof(float) * (size_t)N);
        }

        for (int i = 0; i <= half; ++i) {
            const int m = (int)fmaRn(pitch, (float)i, 0.5f);
            if (half >= m) {
                fft.synthesisFreq[m] = fft.analysisFreq[i] * pitch;
                fft.synthesisMagn[m] = fft.synthesisMagn[m] + fft.analysisMagn[i];
            }
        }

        for (int b0 = 0; b0 <= half; b0 += 4) {
            for (int j = 0; j < 4; ++j) {
                const int b = b0 + j;
                float t = fmaRn((float)b, expected, channel_.sumPhase[b]);
                const float offset = fft.synthesisFreq[b] / freqPerBin - (float)b;
                t = fmaRn(kTwoPi / (float)overlap_, offset, t);
                float x = t;
                if (x > kPi || x < -kPi)
                    x = fmaRn(std::trunc(x * kInv2Pi), -kTwoPi, x);
                channel_.sumPhase[b] = x;
                const float angle = x * kInv2Pi;
                const float c = cosLookup(cosTable_, angle);
                const float s = sinLookup(cosTable_, angle);
                const float mag = fft.synthesisMagn[b];
                data[2 * b] = c * mag;
                data[2 * b + 1] = s * mag;
            }
        }

        if (N > 2) std::memset(&data[N + 2], 0, sizeof(float) * (size_t)(N - 2));
        pitch_fft::inverse(data, fft.twiddle, fft.scratch, N);

        for (int i = 0; i < N; ++i)
            channel_.overlapAcc[i] = fmaRn(data[2 * i], window_[i], channel_.overlapAcc[i]);

        for (int i = 0; i < step; ++i) channel_.outputFifo[i] = channel_.overlapAcc[i];
        std::memmove(channel_.overlapAcc.data(), channel_.overlapAcc.data() + step,
                     (size_t)(N - step) * sizeof(float));
        for (int i = N - step; i < N; ++i) channel_.overlapAcc[i] = 0.0f;
        for (int i = 0; i < N - step; ++i) channel_.inputFifo[i] = channel_.inputFifo[i + step];
    }

    int sampleRate_;
    float pitch_ = 1.0f;
    int fftSize_ = 1024;
    int overlap_ = 4;
    int maxChannels_ = 0;
    int log2n_ = 10;
    Channel channel_;
    std::vector<float> window_;
    float cosTable_[8192];
};

}

std::unique_ptr<Dsp> makePitchShift(int sampleRate) {
    return std::unique_ptr<Dsp>(new PitchShiftDsp(sampleRate));
}

}
