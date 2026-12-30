#pragma once

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "dsp.h"

namespace voicefx {

enum EffectId {
    kFxPassthrough = 1001,
    kFxPitchX2 = 1002,
    kFxRobotEcho = 1003,
    kFxRobotDeep = 1004,
    kFxSpeedX2 = 1005,
    kFxSlowDrift = 1006,
    kFxDarkEcho = 1007,
    kFxReverse = 1008,
    kFxLowGrowl = 1009,
    kFxFastLow = 1010,
    kFxSlowDeep = 1011,
    kFxPhoneBand = 1012,
    kFxSmallRoom = 1013,
    kFxHallReverb = 1014,
    kFxLongEcho = 1015,
    kFxTremoloSlow = 1016,
    kFxLowWobble = 1017,
    kFxPitchBright = 1018,
    kFxHighVibrato = 1019,
    kFxPitchWobble = 1020,
    kFxPitchWobbleHigh = 1021,
    kFxDarkHall = 1022,
    kFxHornDrive = 1023,
    kFxHauntedHall = 1024,
    kFxSpinMod = 1025,
    kFxPitchDeep = 1026,
    kFxRobotLead = 1027,
    kFxHeavyChain = 1028,
    kFxRobotMod = 1029,
    kFxSpeedHigh = 1030,
    kFxMachineMod = 1031,
    kFxPitchDrop = 1032,
    kFxPitchRise = 1033,
    kFxSlowPitchX2 = 1034,
    kFxDualPitchX2 = 1035,
    kFxDualPitchDeep = 1036,
    kFxSlowCrawl = 1037,
    kFxSubmerged = 1038,
    kFxConvWidthUp = 1039,
    kFxConvEchoUp = 1040,
    kFxSplitDetuneLow = 1041,
    kFxTripleDetune = 1042,
    kFxHighTremolo = 1043,
    kFxTripleHigh = 1044,
    kFxTripleConv = 1045,
    kFxMaskDrive = 1046,
    kFxVocoderTriad = 1047,
    kFxVocoderSeq = 1048,
    kFxPitchSoftHigh = 1049,
    kFxPitchLayers = 1050,
    kFxBitcrush = 1051,
    kFxRingRobot = 1052,
    kFxVocoderLow = 1053,
    kFxRadioBand = 1054,
    kFxMusic01 = 2001,
    kFxMusic02 = 2002,
    kFxMusic03 = 2003,
    kFxMusic04 = 2004,
    kFxMusic05 = 2005,
    kFxMusic06 = 2006,
    kFxMusic07 = 2007,
    kFxMusic08 = 2008,
    kFxMusic09 = 2009,
};

struct EffectInfo {
    int id;
    const char *name;
    int channels;
    int padSeconds;
    bool reverse;
    bool music;
};

const EffectInfo *findEffect(int id);
const std::vector<EffectInfo> &allEffects();
const char *effectName(int id);

struct MusicScore {
    const char *track;
    int bpm;
    std::vector<std::vector<float>> steps;
};
const MusicScore *findMusicScore(int effectId);

struct Chain {
    std::vector<std::unique_ptr<Dsp>> units;
    Dsp *add(std::unique_ptr<Dsp> d) {
        Dsp *p = d.get();
        units.push_back(std::move(d));
        return p;
    }
    void process(float *buf, int n) {
        for (auto &d : units) d->process(buf, n);
    }
    void clear() { units.clear(); }
};

class Engine {
public:
    Engine(int outSampleRate, int blockSize);
    ~Engine();

    bool setEffect(int effectId, int sourceSampleRate);

    void setBgm(const float *pcm, int frames, int sampleRate);
    void clearBgm();

    int renderToBuffer(const float *in, int inFrames, int totalFrames, float **out, int *outFrames);

    int outSampleRate() const { return outSR_; }
    int blockSize() const { return blockSize_; }
    int effectId() const { return effectId_; }

    int nativeFreq_ = 0;
    int sourceFreqInt_ = 0;
    int effectId_ = 0;
    int numChannels_ = 0;
    bool reverse_ = false;
    float channelFreq_[3] = {0, 0, 0};
    float channelVol_[3] = {1, 1, 1};
    Chain channelChains_[3];
    Chain master_;
    Dsp *pitchDsp_ = nullptr;
    Dsp *vocoderDsp_ = nullptr;
    bool bgmPresent_ = false;
    bool bgmExpected_ = false;
    float bgmVol_ = 0.7f;
    int builtinBgmEffect_ = 0;
    bool bgmSuppressed_ = false;

    Dsp *addDsp(int ch, std::unique_ptr<Dsp> dsp);
    void setChannelVolume(int ch, float v);
    void setPlaybackFrequency(float f);
    void setPitchShift(float v);
    void setVocoder(float f0, float f1, float f2, float f3);
    void setModulatedFrequency(float f);
    void setVolumeAll(float v);
    void applyModulation(long long j);

private:
    void renderBlock(float *out);
    float nextSourceSample();
    void clearChains();
    void loadBuiltinBgm(int effectId);

    int outSR_;
    int blockSize_;

    const float *src_ = nullptr;
    int srcFrames_ = 0;
    int playFrames_ = 0;
    double playPos_ = 0.0;
    bool playing_ = false;
    std::vector<float> srcScratch_;
    std::vector<float> tmpScratch_;

    std::vector<float> bgmPcm_;
    int bgmSR_ = 0;
    double bgmPos_ = 0.0;
    bool bgmPlaying_ = false;

    float msPerBlock_ = 0.0f;
    float positionMs_ = 0.0f;
    int soundLengthMs_ = 0;
};

void buildEffect(Engine &eng, int effectId, int nativeFreq);
int soundLengthMs(int frames, int sampleRate);
const int16_t *builtinBgmPcm(int effectId, int *frames, int *sampleRate);

}
