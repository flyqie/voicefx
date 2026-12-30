#pragma once

#include <cmath>
#include <memory>
#include <vector>

#include "fft.h"

namespace voicefx {

class Dsp {
public:
    virtual ~Dsp() = default;
    virtual void process(float *buf, int n) = 0;
    virtual void reset() {}
    virtual void setFloat(int index, float value) { (void)index; (void)value; }
    virtual void setInt(int index, int value) { (void)index; (void)value; }
    virtual void setBool(int index, bool value) { setInt(index, value ? 1 : 0); }
};

class VocoderDsp : public Dsp {
public:
    explicit VocoderDsp(int sampleRate);
    void process(float *buf, int n) override;
    void reset() override;
    void setFloat(int index, float value) override;
    void setInt(int index, int value) override;

private:
    int sampleRate_;
    int fftSize_;
    std::vector<float> inputRing_;
    std::vector<float> outputRing_;
    std::vector<float> window_;
    std::vector<float> scratchA_;
    std::vector<float> scratchB_;
    std::vector<float> scratchC_;
    int inputPos_ = 0;
    int outputPos_ = 0;
    int countdown_[10];
    int carrierFreqs_[10];
    Fft fft_;
};

class BitcrusherDsp : public Dsp {
public:
    BitcrusherDsp(int sampleRate, int bits, int targetRate);
    void process(float *buf, int n) override;
    void reset() override;
    void setInt(int index, int value) override;

private:
    int bits_;
    int targetRate_;
    int sampleRate_;
    float accumulator_ = 0.0f;
    float held_ = 0.0f;
};

class RingModulationDsp : public Dsp {
public:
    explicit RingModulationDsp(int sampleRate);
    void process(float *buf, int n) override;
    void reset() override;
    void setFloat(int index, float value) override;

private:
    int sampleRate_;
    float frequency_ = 0.0f;
    float phase_ = 0.0f;
};

class InvertDsp : public Dsp {
public:
    void process(float *buf, int n) override;
};

std::unique_ptr<Dsp> makeEcho(int sampleRate);
std::unique_ptr<Dsp> makeFlange(int sampleRate);
std::unique_ptr<Dsp> makeChorus(int sampleRate);
std::unique_ptr<Dsp> makeDistortion(int sampleRate);
std::unique_ptr<Dsp> makeNormalize(int sampleRate);
std::unique_ptr<Dsp> makeLimiter(int sampleRate);
std::unique_ptr<Dsp> makeParamEq(int sampleRate);
std::unique_ptr<Dsp> makePitchShift(int sampleRate);
std::unique_ptr<Dsp> makeCompressor(int sampleRate);
std::unique_ptr<Dsp> makeReverb(int sampleRate);
std::unique_ptr<Dsp> makeLowPass(int sampleRate);
std::unique_ptr<Dsp> makeHighPass(int sampleRate);
std::unique_ptr<Dsp> makeTremolo(int sampleRate);
std::unique_ptr<Dsp> makeMultibandEq(int sampleRate);
std::unique_ptr<Dsp> makeConvolutionReverb(int sampleRate);

void setConvolutionIr(const float *pcm, int frames, int sampleRate);
void resetConvolutionIr();

}
