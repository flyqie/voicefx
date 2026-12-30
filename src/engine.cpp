#include <algorithm>
#include <cmath>
#include <vector>

#include "voicefx_internal.h"

namespace voicefx {

namespace {

inline float lerpf(float x, float inMin, float inMax, float outMin, float outMax) {
    return ((x - inMin) / (inMax - inMin)) * (outMax - outMin) + outMin;
}

const float kVocoderTable[6] = {0.37457648f, 0.39684996f, 0.42044792f,
                                0.5612308f, 0.5946033f, 0.6299603f};
const int kVocoderSeq[12] = {1, 5, 0, 2, 4, 3, 1, 3, 4, 2, 5, 0};

}

Engine::Engine(int outSampleRate, int blockSize) : outSR_(outSampleRate), blockSize_(blockSize) {}
Engine::~Engine() = default;

Dsp *Engine::addDsp(int ch, std::unique_ptr<Dsp> d) {
    if (ch == -1) return master_.add(std::move(d));
    if (ch >= 0 && ch < 3) return channelChains_[ch].add(std::move(d));
    return nullptr;
}

void Engine::setChannelVolume(int ch, float v) {
    if (ch >= 0 && ch < 3) channelVol_[ch] = v;
}

void Engine::setPlaybackFrequency(float f) {
    const float v = (float)(int)f;
    for (int i = 0; i < numChannels_ && i < 3; ++i) channelFreq_[i] = v;
}

void Engine::setPitchShift(float v) {
    if (pitchDsp_) pitchDsp_->setFloat(0, v);
}

void Engine::setVocoder(float f0, float f1, float f2, float f3) {
    if (!vocoderDsp_) return;
    if (f0 > 0.0f) vocoderDsp_->setFloat(0, f0);
    if (f1 > 0.0f) vocoderDsp_->setFloat(1, f1);
    if (f2 > 0.0f) vocoderDsp_->setFloat(2, f2);
    if (f3 > 0.0f) vocoderDsp_->setFloat(3, f3);
}

void Engine::setModulatedFrequency(float f) {
    sourceFreqInt_ = (int)f;
    setPlaybackFrequency(f);
}

void Engine::setVolumeAll(float v) {
    for (int i = 0; i < numChannels_ && i < 3; ++i) channelVol_[i] = v;
}

void Engine::setBgm(const float *pcm, int frames, int sampleRate) {
    if (pcm && frames > 0 && sampleRate > 0) {
        bgmPcm_.assign(pcm, pcm + frames);
        bgmSR_ = sampleRate;
        builtinBgmEffect_ = 0;
        bgmSuppressed_ = false;
    } else {
        clearBgm();
    }
}

void Engine::clearBgm() {
    bgmPcm_.clear();
    bgmSR_ = 0;
    builtinBgmEffect_ = 0;
    bgmSuppressed_ = true;
}

void Engine::loadBuiltinBgm(int effectId) {
    int frames = 0;
    int rate = 0;
    const int16_t *pcm = builtinBgmPcm(effectId, &frames, &rate);
    if (!pcm || frames <= 0 || rate <= 0) return;
    bgmPcm_.resize((size_t)frames);
    for (int i = 0; i < frames; ++i) bgmPcm_[(size_t)i] = (float)pcm[i] * (1.0f / 32768.0f);
    bgmSR_ = rate;
    builtinBgmEffect_ = effectId;
}

void Engine::clearChains() {
    for (int i = 0; i < 3; ++i) channelChains_[i].clear();
    master_.clear();
    pitchDsp_ = nullptr;
    vocoderDsp_ = nullptr;
}

bool Engine::setEffect(int effectId, int sourceSampleRate) {
    const EffectInfo *info = findEffect(effectId);
    if (!info) return false;

    clearChains();
    effectId_ = effectId;
    nativeFreq_ = sourceSampleRate;
    numChannels_ = info->channels;
    reverse_ = info->reverse;

    for (int i = 0; i < 3; ++i) {
        channelVol_[i] = 1.0f;
        channelFreq_[i] = (float)nativeFreq_;
    }
    sourceFreqInt_ = nativeFreq_;

    if (info->music && !bgmSuppressed_ && builtinBgmEffect_ != effectId) {
        if (bgmPcm_.empty() || builtinBgmEffect_ != 0) loadBuiltinBgm(effectId);
    }
    const MusicScore *sc = info->music ? findMusicScore(effectId) : nullptr;
    bgmExpected_ = (sc != nullptr) && !bgmPcm_.empty() && bgmSR_ > 0;
    bgmVol_ = 0.7f;

    buildEffect(*this, effectId, nativeFreq_);

    if (nativeFreq_ == 0) {
        msPerBlock_ = 0.0f;
    } else {
        const int32_t den = (int32_t)((uint32_t)outSR_ * (uint32_t)nativeFreq_);
        msPerBlock_ = (float)(blockSize_ * 1000.0f) / (float)den;
    }
    positionMs_ = 0.0f;
    soundLengthMs_ = 0;
    return true;
}

float Engine::nextSourceSample() {
    if (!playing_) return 0.0f;
    const double pos = playPos_;
    const int i0 = (int)std::floor(pos);
    const double frac = pos - (double)i0;
    const float s0 = (i0 >= 0 && i0 < srcFrames_) ? src_[i0] : 0.0f;
    const float s1 = (i0 + 1 >= 0 && i0 + 1 < srcFrames_) ? src_[i0 + 1] : 0.0f;
    const float v = (float)(s0 + ((double)s1 - (double)s0) * frac);
    const double step = (double)std::fabs(channelFreq_[0]) / (double)outSR_;
    if (reverse_) {
        playPos_ = pos - step;
        if (playPos_ < 0.0) playing_ = false;
    } else {
        playPos_ = pos + step;
        if (playPos_ >= (double)srcFrames_) playing_ = false;
    }
    return v;
}

void Engine::renderBlock(float *out) {
    const int B = blockSize_;
    std::vector<float> srcVal((size_t)B, 0.0f);
    if (playing_) {
        for (int s = 0; s < B; ++s) srcVal[(size_t)s] = nextSourceSample();
    }
    std::fill(out, out + B, 0.0f);
    std::vector<float> tmp((size_t)B, 0.0f);
    for (int g = 0; g < 3; ++g) {
        if (g < numChannels_) {
            const float vol = channelVol_[g];
            for (int s = 0; s < B; ++s) tmp[(size_t)s] = srcVal[(size_t)s] * vol;
        } else {
            std::fill(tmp.begin(), tmp.end(), 0.0f);
        }
        channelChains_[g].process(tmp.data(), B);
        for (int s = 0; s < B; ++s) out[s] += tmp[(size_t)s];
    }
    if (bgmPlaying_ && bgmSR_ > 0 && !bgmPcm_.empty()) {
        const int n = (int)bgmPcm_.size();
        const double step = (double)bgmSR_ / (double)outSR_;
        for (int s = 0; s < B; ++s) {
            int i0 = (int)std::floor(bgmPos_);
            if (i0 < 0) i0 = 0;
            if (i0 >= n) i0 %= n;
            const double frac = bgmPos_ - std::floor(bgmPos_);
            const int i1 = (i0 + 1) % n;
            const float v = (float)(bgmPcm_[(size_t)i0] + ((double)bgmPcm_[(size_t)i1] - (double)bgmPcm_[(size_t)i0]) * frac);
            out[s] += v * bgmVol_;
            bgmPos_ += step;
            if (bgmPos_ >= (double)n) bgmPos_ -= (double)n * std::floor(bgmPos_ / (double)n);
        }
    }
    master_.process(out, B);
}

void Engine::render(const float *in, int inFrames, std::vector<float> &out) {
    out.clear();
    if (inFrames < 0) inFrames = 0;
    src_ = in;
    srcFrames_ = inFrames;
    soundLengthMs_ = soundLengthMs(inFrames, nativeFreq_);
    playPos_ = reverse_ ? (double)inFrames - 1.0 : 0.0;
    playing_ = (inFrames > 0);
    bgmPlaying_ = bgmExpected_;
    bgmPos_ = 0.0;

    const int B = blockSize_;
    std::vector<float> buf((size_t)B, 0.0f);
    auto append = [&out, &buf]() { out.insert(out.end(), buf.begin(), buf.end()); };

        renderBlock(buf.data());
    append();

        while (playing_) {
        applyModulation((long long)positionMs_);
        positionMs_ = ((float)sourceFreqInt_ * msPerBlock_) + positionMs_;
        renderBlock(buf.data());
        append();
    }

        bgmPlaying_ = false;
    renderBlock(buf.data());
    append();
}

void Engine::applyModulation(long long j) {
    const float nf = (float)nativeFreq_;
    switch (effectId_) {
        case kFxLowWobble:
        case kFxDarkHall: {
            const double s = std::sin((double)((float)j * 0.1f));
            setPitchShift(s >= 0.0 ? 0.95f : 0.85f);
            break;
        }
        case kFxHighVibrato: {
            const float f2 = (float)j * 0.025f;
            const float f3 = f2 - (float)(((int)f2 / 3) * 3);
            const float f4 = ((f3 - 2.0f) * f3) + 1.0f;
            setModulatedFrequency(lerpf(f4, 0.0f, 1.0f, 0.8f, 0.85f) * nf);
            setVolumeAll(f4 != 0.0f ? std::min(1.0f, 1.3f / f4) : 1.0f);
            break;
        }
        case kFxPitchWobble: {
            const double s = std::sin((double)((float)j * 0.1f));
            setPitchShift(s > 0.0 ? 1.15f : 1.45f);
            break;
        }
        case kFxPitchWobbleHigh: {
            const double s = std::sin((double)((float)j * 0.1f));
            setPitchShift(s > 0.0 ? 1.7f : 2.0f);
            break;
        }
        case kFxSpinMod: {
            const float x = (float)std::sin((double)((float)j * 0.01f));
            setModulatedFrequency(lerpf(x, -1.0f, 1.0f, 0.85f, 1.5f) * nf);
            break;
        }
        case kFxRobotMod: {
            const float s = (float)std::sin((double)((float)j * 0.1f));
            setModulatedFrequency(nf * (s > 0.0f ? 0.6f : 1.4f));
            break;
        }
        case kFxPitchDrop: {
            const float d = (float)soundLengthMs_;
            const float jf = (float)j;
            float f;
            if (d <= 1500.0f) {
                const float x = lerpf(jf, 0.0f, d, 0.0f, 0.94868326f);
                f = (float)(-std::pow((double)x, 2.0)) + 1.0f;
            } else {
                const float f7 = d - 1500.0f;
                if (jf < f7) {
                    const float x = lerpf(jf, 0.0f, f7, 0.0f, 0.70710677f);
                    f = (float)(-std::pow((double)x, 2.0)) + 1.0f;
                } else {
                    const float x = lerpf(jf, f7, d, 0.0f, 0.6324555f);
                    f = (float)(-std::pow((double)x, 2.0)) + 0.5f;
                }
            }
            setModulatedFrequency(nf * f);
            break;
        }
        case kFxPitchRise: {
            const float r = ((float)j / (float)soundLengthMs_) * 1.5f;
            const float f = (float)std::pow((double)r, 3.0) + 1.0f;
            setModulatedFrequency(nf * f);
            break;
        }
        case kFxVocoderSeq: {
            const int idx = (int)((j / 700) % 12);
            setVocoder(kVocoderTable[kVocoderSeq[idx]] * 261.63f, 0.0f, 0.0f, 0.0f);
            break;
        }
        case kFxMusic01: case kFxMusic02: case kFxMusic03: case kFxMusic04: case kFxMusic05:
        case kFxMusic06: case kFxMusic07: case kFxMusic08: case kFxMusic09: {
            const MusicScore *sc = findMusicScore(effectId_);
            if (!sc || sc->steps.empty()) break;
            const float period = 60000.0f / ((float)sc->bpm * 4.0f);
            const int i2 = (int)((float)j / period);
            const int len = (int)sc->steps.size();
            int idx = i2 % len;
            if (idx < 0) idx += len;
            const std::vector<float> &note = sc->steps[(size_t)idx];
            float f[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            for (int k = 0; k < 4 && k < (int)note.size(); ++k) f[k] = note[(size_t)k];
            setVocoder(f[0], f[1], f[2], f[3]);
            break;
        }
        default:
            break;
    }
}

}
