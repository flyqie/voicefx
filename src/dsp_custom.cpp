#include "dsp.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace voicefx {

VocoderDsp::VocoderDsp(int sampleRate) : sampleRate_(sampleRate) {
    fftSize_ = (sampleRate >= 40001) ? 1024 : 512;
    const int n = fftSize_;
    inputRing_.assign(n, 0.0f);
    outputRing_.assign(n, 0.0f);
    window_.assign(n, 0.0f);
    scratchA_.assign(2 * n, 0.0f);
    scratchB_.assign(2 * n, 0.0f);
    scratchC_.assign(2 * n, 0.0f);
    for (int k = 0; k < n; ++k) {
        const double x = (double)k * (2.0 / (double)n);
        const float q = (float)((2.0 - x) * x);
        window_[k] = q * (q * (q * 0.86306f - 0.33695f) + 0.42774f);
    }
    for (int j = 0; j < 10; ++j) {
        countdown_[j] = 0;
        carrierFreqs_[j] = 0;
    }
    inputPos_ = 0;
    outputPos_ = 0;
    fft_.init(n);
}

void VocoderDsp::reset() {
    std::fill(inputRing_.begin(), inputRing_.end(), 0.0f);
    std::fill(outputRing_.begin(), outputRing_.end(), 0.0f);
}

void VocoderDsp::setFloat(int index, float value) {
    if (index < 0 || index > 9) return;
    carrierFreqs_[index] = (int)value;
}

void VocoderDsp::setInt(int index, int value) {
    (void)index;
    (void)value;
}

void VocoderDsp::process(float *buf, int n) {
    const int N = fftSize_;
    const int mask = N - 1;

    int active = 0;
    for (int j = 0; j < 10; ++j)
        if (carrierFreqs_[j] != 0) ++active;

    if (active == 0) {
        for (int s = 0; s < n; ++s) buf[s] = 0.0f;
        return;
    }

    float periods[10];
    for (int j = 0; j < 10; ++j) {
        periods[j] = (carrierFreqs_[j] != 0) ? (float)(sampleRate_ / carrierFreqs_[j]) : 0.0f;
    }
    const float invSqrt = 1.0f / std::sqrt((float)active);

    for (int s = 0; s < n; ++s) {
        inputRing_[(inputPos_ + s) & mask] = buf[s];

        for (int j = 0; j < 10; ++j) {
            if (periods[j] == 0.0f) continue;
            if (countdown_[j] > 0) {
                --countdown_[j];
                continue;
            }
            for (int k = 0; k < N; ++k) {
                scratchA_[2 * k] = window_[k] * inputRing_[(inputPos_ + s - k) & mask];
                scratchA_[2 * k + 1] = 0.0f;
            }
            fft_.forward(scratchA_.data(), scratchB_.data());
            for (int k = 0; k < N; ++k) {
                const float re = scratchB_[2 * k];
                const float im = scratchB_[2 * k + 1];
                scratchB_[2 * k] = std::sqrt(re * re + im * im);
                scratchB_[2 * k + 1] = 0.0f;
            }
            fft_.inverse(scratchB_.data(), scratchC_.data());
            int idx = N / 2;
            for (int k = 0; k < N; ++k) {
                outputRing_[(outputPos_ + s + k) & mask] +=
                    (float)(window_[k] * (scratchC_[2 * (idx & mask)] / (float)N) * invSqrt);
                ++idx;
            }
            countdown_[j] = (int)periods[j];
        }

        const int o = (outputPos_ + s) & mask;
        buf[s] = outputRing_[o];
        outputRing_[o] = 0.0f;
    }

    inputPos_ = (inputPos_ + n) & mask;
    outputPos_ = (outputPos_ + n) & mask;
}

BitcrusherDsp::BitcrusherDsp(int sampleRate, int bits, int targetRate)
    : bits_(bits), targetRate_(targetRate), sampleRate_(sampleRate) {}

void BitcrusherDsp::reset() {
    accumulator_ = 0.0f;
    held_ = 0.0f;
}

void BitcrusherDsp::setInt(int index, int value) {
    if (index == 0) bits_ = value;
    else if (index == 1) targetRate_ = value;
}

void BitcrusherDsp::process(float *buf, int n) {
    const float step = 1.0f / ((float)sampleRate_ / (float)targetRate_);
    const float levels = (float)(1 << (bits_ - 1));
    for (int s = 0; s < n; ++s) {
        if (accumulator_ >= 1.0f) {
            accumulator_ -= 1.0f;
            held_ = buf[s];
        }
        buf[s] = std::round(held_ * levels) / levels;
        accumulator_ += step;
    }
}

RingModulationDsp::RingModulationDsp(int sampleRate) : sampleRate_(sampleRate) {}

void RingModulationDsp::reset() { phase_ = 0.0f; }

void RingModulationDsp::setFloat(int index, float value) {
    if (index == 0) frequency_ = value;
}

void RingModulationDsp::process(float *buf, int n) {
    const float twoPi = 6.28318531f;
    const float increment = frequency_ * twoPi / (float)sampleRate_;
    for (int s = 0; s < n; ++s) {
        buf[s] = buf[s] * (float)std::sin((double)phase_);
        phase_ += increment;
        if (phase_ > twoPi) phase_ -= twoPi;
    }
}

void InvertDsp::process(float *buf, int n) {
    for (int s = 0; s < n; ++s) buf[s] = -buf[s];
}

}
