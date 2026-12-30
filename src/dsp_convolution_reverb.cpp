#include "dsp.h"
#include "dsp_common.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace voicefx {

namespace {

std::vector<float> customIr;
int customIrRate = 0;
int irVersion = 0;
bool irOverridden = false;
constexpr int kDefaultIrRate = 44100;

#include "tables/default_ir.inc"

class ConvolutionReverbDsp : public Dsp {
public:
    explicit ConvolutionReverbDsp(int sampleRate) : sampleRate_(sampleRate) {}

    void setFloat(int index, float value) override {
        if (index == 1) wetTarget_ = dbToLinear(value);
        else if (index == 2) dryTarget_ = dbToLinear(value);
    }

    void setBool(int index, bool value) override {
        if (index == 3) linked_ = value;
    }

    void reset() override {
        for (auto &history : inputSpectra_) std::fill(history.begin(), history.end(), 0.0f);
        std::fill(carry_.begin(), carry_.end(), 0.0f);
        historyPos_ = 0;
    }

    void process(float *buf, int n) override {
        if (n <= 0) return;
        const int blockSize = n;
        if (!prepared_ || blockSize != blockSize_ || version_ != irVersion) prepare(blockSize);

        if (!impulse_.empty()) {
            const int fftSize = fftSize_;
            const int partitions = (int)irSpectra_.size();
            std::fill(inputTime_.begin(), inputTime_.end(), 0.0f);
            for (int i = 0; i < n; ++i) inputTime_[2 * i] = buf[i];
            fft_.forward(inputTime_.data(), inputSpec_.data());
            historyPos_ = (historyPos_ + 1) % partitions;
            std::copy(inputSpec_.begin(), inputSpec_.end(), inputSpectra_[historyPos_].begin());
            std::fill(accumulator_.begin(), accumulator_.end(), 0.0f);
            for (int r = 0; r < partitions; ++r) {
                const int index = (historyPos_ - r + partitions) % partitions;
                const float *x = inputSpectra_[index].data();
                const float *h = irSpectra_[r].data();
                for (int k = 0; k < fftSize; ++k) {
                    const float xr = x[2 * k], xi = x[2 * k + 1];
                    const float hr = h[2 * k], hi = h[2 * k + 1];
                    accumulator_[2 * k] += xr * hr - xi * hi;
                    accumulator_[2 * k + 1] += xr * hi + xi * hr;
                }
            }
            fft_.inverse(accumulator_.data(), inverseOut_.data());
            const float invN = 1.0f / (float)fftSize;
            for (int i = 0; i < n; ++i) conv_[i] = inverseOut_[2 * i] * invN + carry_[i];
            for (int i = 0; i < blockSize - 1; ++i) carry_[i] = inverseOut_[2 * (blockSize + i)] * invN;
        }

        const float wetCur = wetCur_;
        const float wetTarget = wetTarget_;
        const float dryCur = dryCur_;
        const float dryTarget = dryTarget_;
        const bool wetChanged = (wetCur != wetTarget);
        const bool dryChanged = (dryCur != dryTarget);
        const float wetStep = wetChanged ? (wetTarget - wetCur) * 0.0078125f : 0.0f;
        const float dryStep = dryChanged ? (dryTarget - dryCur) * 0.0078125f : 0.0f;
        if (!dryChanged && dryCur <= 0.0f) {
            std::memset(buf, 0, (size_t)n * sizeof(float));
        } else {
            float gain = dryCur;
            int k = 0;
            for (; dryChanged && k <= 0x7F && k < n; ++k) {
                buf[k] = buf[k] * gain;
                gain = gain + dryStep;
            }
            for (; k < n; ++k) buf[k] = buf[k] * gain;
        }
        if (!impulse_.empty()) {
            float weight = wetCur;
            int k = 0;
            const int fade = wetChanged ? 0x80 : 0;
            for (; k < fade && k < n; ++k) {
                buf[k] = buf[k] + conv_[k] * weight;
                weight = weight + wetStep;
            }
            for (; k < n; ++k) buf[k] = buf[k] + conv_[k] * weight;
        }
        wetCur_ = wetTarget_;
        dryCur_ = dryTarget_;
    }

private:
    void prepare(int blockSize) {
        blockSize_ = blockSize;
        version_ = irVersion;
        prepared_ = true;
        int size = 1;
        while (size < 2 * blockSize) size <<= 1;
        fftSize_ = size;
        fft_.init(size);
        carry_.assign((size_t)blockSize, 0.0f);
        conv_.assign((size_t)blockSize, 0.0f);
        inputSpec_.assign((size_t)(2 * size), 0.0f);
        accumulator_.assign((size_t)(2 * size), 0.0f);
        inverseOut_.assign((size_t)(2 * size), 0.0f);
        inputTime_.assign((size_t)(2 * size), 0.0f);
        impulse_.clear();
        irSpectra_.clear();
        inputSpectra_.clear();
        historyPos_ = 0;

        const float *source = nullptr;
        int sourceLength = 0;
        int sourceRate = 0;
        if (irOverridden) {
            source = customIr.data();
            sourceLength = (int)customIr.size();
            sourceRate = customIrRate;
        } else {
            defaultIr_.resize(sizeof(kDefaultIrPcm) / sizeof(kDefaultIrPcm[0]));
            for (size_t i = 0; i < defaultIr_.size(); ++i)
                defaultIr_[i] = (float)kDefaultIrPcm[i] * 0.000030517578125f;
            source = defaultIr_.data();
            sourceLength = (int)defaultIr_.size();
            sourceRate = kDefaultIrRate;
        }
        if (!source || sourceLength <= 0 || sourceRate <= 0) return;
        if (sourceRate == sampleRate_) {
            impulse_.assign(source, source + sourceLength);
        } else {
            const double ratio = (double)sourceRate / (double)sampleRate_;
            const int outLength = std::max(1, (int)((double)sourceLength * ratio));
            impulse_.resize((size_t)outLength);
            for (int i = 0; i < outLength; ++i) {
                const double pos = (double)i * ratio;
                const int i0 = (int)pos;
                const double fraction = pos - i0;
                const float a = (i0 < sourceLength) ? source[i0] : 0.0f;
                const float b = (i0 + 1 < sourceLength) ? source[i0 + 1] : 0.0f;
                impulse_[i] = (float)(a + (b - a) * fraction);
            }
        }
        const int outLength = (int)impulse_.size();
        const int partitions = (outLength + blockSize - 1) / blockSize;
        irSpectra_.assign((size_t)partitions, std::vector<float>((size_t)(2 * size), 0.0f));
        inputSpectra_.assign((size_t)partitions, std::vector<float>((size_t)(2 * size), 0.0f));
        std::vector<float> tmp((size_t)(2 * size), 0.0f);
        for (int r = 0; r < partitions; ++r) {
            std::fill(tmp.begin(), tmp.end(), 0.0f);
            for (int i = 0; i < blockSize && r * blockSize + i < outLength; ++i)
                tmp[2 * i] = impulse_[r * blockSize + i];
            fft_.forward(tmp.data(), irSpectra_[r].data());
        }
    }

    int sampleRate_;
    float wetCur_ = 1.0f;
    float dryCur_ = 0.0f;
    float wetTarget_ = 1.0f;
    float dryTarget_ = 0.0f;
    bool linked_ = true;
    bool prepared_ = false;
    int blockSize_ = 0, fftSize_ = 0, version_ = -1;
    Fft fft_;
    std::vector<float> defaultIr_, impulse_, carry_, conv_, inputSpec_, accumulator_, inverseOut_, inputTime_;
    std::vector<std::vector<float>> irSpectra_, inputSpectra_;
    int historyPos_ = 0;
};

}

void setConvolutionIr(const float *pcm, int frames, int sampleRate) {
    if (pcm && frames > 0 && sampleRate > 0) {
        customIr.assign(pcm, pcm + frames);
        customIrRate = sampleRate;
    } else {
        customIr.clear();
        customIrRate = 0;
    }
    irOverridden = true;
    ++irVersion;
}

void resetConvolutionIr() {
    customIr.clear();
    customIrRate = 0;
    irOverridden = false;
    ++irVersion;
}

std::unique_ptr<Dsp> makeConvolutionReverb(int sampleRate) {
    return std::unique_ptr<Dsp>(new ConvolutionReverbDsp(sampleRate));
}

}
