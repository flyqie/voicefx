#include "voicefx_internal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace voicefx {

namespace {

EffectInfo makeInfo(int id, const char *name) {
    EffectInfo e{};
    e.id = id;
    e.name = name;
    e.channels = 1;
    if (id == kFxConvWidthUp || id == kFxConvEchoUp || id == kFxSplitDetuneLow || id == kFxHighTremolo) e.channels = 2;
    if (id == kFxTripleDetune || id == kFxTripleHigh || id == kFxTripleConv) e.channels = 3;
    e.padSeconds = 0;
    switch (id) {
        case kFxRobotEcho: case kFxRobotDeep: case kFxDarkEcho: case kFxRobotMod: case kFxMachineMod: case kFxSubmerged:
        case kFxConvWidthUp: case kFxTripleHigh: case kFxRingRobot: case kFxVocoderLow:
            e.padSeconds = 1; break;
        case kFxSmallRoom: case kFxHauntedHall: case kFxConvEchoUp: case kFxTripleConv:
            e.padSeconds = 2; break;
        case kFxHallReverb: case kFxLongEcho: case kFxDarkHall: case kFxMusic05:
            e.padSeconds = 3; break;
        default: break;
    }
    e.reverse = (id == kFxReverse);
    e.music = (id >= kFxMusic01 && id <= kFxMusic09);
    return e;
}

std::vector<EffectInfo> buildEffectTable() {
    std::vector<EffectInfo> t;
    auto add = [&t](int id, const char *name) { t.push_back(makeInfo(id, name)); };
    add(kFxPassthrough, "vf_passthrough");
    add(kFxPitchX2, "vf_pitch_x2");
    add(kFxRobotEcho, "vf_robot_echo");
    add(kFxRobotDeep, "vf_robot_deep");
    add(kFxSpeedX2, "vf_speed_x2");
    add(kFxSlowDrift, "vf_slow_drift");
    add(kFxDarkEcho, "vf_dark_echo");
    add(kFxReverse, "vf_reverse");
    add(kFxLowGrowl, "vf_low_growl");
    add(kFxFastLow, "vf_fast_low");
    add(kFxSlowDeep, "vf_slow_deep");
    add(kFxPhoneBand, "vf_phone_band");
    add(kFxSmallRoom, "vf_small_room");
    add(kFxHallReverb, "vf_hall_reverb");
    add(kFxLongEcho, "vf_long_echo");
    add(kFxTremoloSlow, "vf_tremolo_slow");
    add(kFxLowWobble, "vf_low_wobble");
    add(kFxPitchBright, "vf_pitch_bright");
    add(kFxHighVibrato, "vf_high_vibrato");
    add(kFxPitchWobble, "vf_pitch_wobble");
    add(kFxPitchWobbleHigh, "vf_pitch_wobble_high");
    add(kFxDarkHall, "vf_dark_hall");
    add(kFxHornDrive, "vf_horn_drive");
    add(kFxHauntedHall, "vf_haunted_hall");
    add(kFxSpinMod, "vf_spin_mod");
    add(kFxPitchDeep, "vf_pitch_deep");
    add(kFxRobotLead, "vf_robot_lead");
    add(kFxHeavyChain, "vf_heavy_chain");
    add(kFxRobotMod, "vf_robot_mod");
    add(kFxSpeedHigh, "vf_speed_high");
    add(kFxMachineMod, "vf_machine_mod");
    add(kFxPitchDrop, "vf_pitch_drop");
    add(kFxPitchRise, "vf_pitch_rise");
    add(kFxSlowPitchX2, "vf_slow_pitch_x2");
    add(kFxDualPitchX2, "vf_dual_pitch_x2");
    add(kFxDualPitchDeep, "vf_dual_pitch_deep");
    add(kFxSlowCrawl, "vf_slow_crawl");
    add(kFxSubmerged, "vf_submerged");
    add(kFxConvWidthUp, "vf_conv_width_up");
    add(kFxConvEchoUp, "vf_conv_echo_up");
    add(kFxSplitDetuneLow, "vf_split_detune_low");
    add(kFxTripleDetune, "vf_triple_detune");
    add(kFxHighTremolo, "vf_high_tremolo");
    add(kFxTripleHigh, "vf_triple_high");
    add(kFxTripleConv, "vf_triple_conv");
    add(kFxMaskDrive, "vf_mask_drive");
    add(kFxVocoderTriad, "vf_vocoder_triad");
    add(kFxVocoderSeq, "vf_vocoder_seq");
    add(kFxPitchSoftHigh, "vf_pitch_soft_high");
    add(kFxPitchLayers, "vf_pitch_layers");
    add(kFxBitcrush, "vf_bitcrush");
    add(kFxRingRobot, "vf_ring_robot");
    add(kFxVocoderLow, "vf_vocoder_low");
    add(kFxRadioBand, "vf_radio_band");
    add(kFxMusic01, "vf_music_01");
    add(kFxMusic02, "vf_music_02");
    add(kFxMusic03, "vf_music_03");
    add(kFxMusic04, "vf_music_04");
    add(kFxMusic05, "vf_music_05");
    add(kFxMusic06, "vf_music_06");
    add(kFxMusic07, "vf_music_07");
    add(kFxMusic08, "vf_music_08");
    add(kFxMusic09, "vf_music_09");
    return t;
}

}

const std::vector<EffectInfo> &allEffects() {
    static const std::vector<EffectInfo> table = buildEffectTable();
    return table;
}

const EffectInfo *findEffect(int id) {
    for (const auto &e : allEffects())
        if (e.id == id) return &e;
    return nullptr;
}

const char *effectName(int id) {
    const EffectInfo *e = findEffect(id);
    return e ? e->name : "unknown";
}

int soundLengthMs(int frames, int sampleRate) {
    if (sampleRate <= 0 || frames <= 0) return 0;
    return (int)(((long long)frames * 1000LL) / (long long)sampleRate);
}


namespace {

Dsp *addPitch(Engine &e, int ch, int fftSize, float pitch) {
    Dsp *d = e.addDsp(ch, makePitchShift(e.outSampleRate()));
    d->setFloat(0, pitch);
    d->setFloat(1, (float)fftSize);
    if (!e.pitchDsp_) e.pitchDsp_ = d;
    return d;
}

Dsp *addVocoder(Engine &e, int ch, float f0, float f1, float f2, float f3) {
    Dsp *d = e.addDsp(ch, std::unique_ptr<Dsp>(new VocoderDsp(e.outSampleRate())));
    if (f0 > 0.0f) d->setFloat(0, f0);
    if (f1 > 0.0f) d->setFloat(1, f1);
    if (f2 > 0.0f) d->setFloat(2, f2);
    if (f3 > 0.0f) d->setFloat(3, f3);
    if (!e.vocoderDsp_) e.vocoderDsp_ = d;
    return d;
}

Dsp *addEcho(Engine &e, int ch, float delayMs, float fb, float dryDb, float wetDb) {
    Dsp *d = e.addDsp(ch, makeEcho(e.outSampleRate()));
    d->setFloat(0, delayMs);
    d->setFloat(1, fb);
    d->setFloat(2, dryDb);
    d->setFloat(3, wetDb);
    return d;
}

Dsp *addFlange(Engine &e, int ch, float mix, float depth, float rate) {
    Dsp *d = e.addDsp(ch, makeFlange(e.outSampleRate()));
    d->setFloat(0, mix);
    d->setFloat(1, depth);
    d->setFloat(2, rate);
    return d;
}

Dsp *addDistortion(Engine &e, int ch, float v) {
    Dsp *d = e.addDsp(ch, makeDistortion(e.outSampleRate()));
    d->setFloat(0, v);
    return d;
}

Dsp *addNormalize(Engine &e, int ch, float p0, float p1, float p2) {
    Dsp *d = e.addDsp(ch, makeNormalize(e.outSampleRate()));
    d->setFloat(0, p0);
    d->setFloat(1, p1);
    d->setFloat(2, p2);
    return d;
}

Dsp *addLimiter(Engine &e, int ch, int boolArg, float p0, float p1, float p2) {
    Dsp *d = e.addDsp(ch, makeLimiter(e.outSampleRate()));
    d->setFloat(0, p0);
    d->setFloat(1, p1);
    d->setFloat(2, p2);
    d->setBool(3, boolArg != 0);
    return d;
}

Dsp *addParamEq(Engine &e, int ch, float freq, float bw, float gain) {
    Dsp *d = e.addDsp(ch, makeParamEq(e.outSampleRate()));
    d->setFloat(0, freq);
    d->setFloat(1, bw);
    d->setFloat(2, gain);
    return d;
}

Dsp *addCompressor(Engine &e, int ch, float thr, float ratio, float attack, float release, float makeup) {
    Dsp *d = e.addDsp(ch, makeCompressor(e.outSampleRate()));
    d->setFloat(0, thr);
    d->setFloat(1, ratio);
    d->setFloat(2, attack);
    d->setFloat(3, release);
    d->setFloat(4, makeup);
    return d;
}

Dsp *addReverb(Engine &e, int ch, float p0, float p1, float p2, float p3, float p4, float p5,
                  float p6, float p7, float p8, float p9, float p10, float p11, float p12) {
    Dsp *d = e.addDsp(ch, makeReverb(e.outSampleRate()));
    const float p[13] = {p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12};
    for (int i = 0; i < 13; ++i) d->setFloat(i, p[i]);
    return d;
}

Dsp *addTremolo(Engine &e, int ch, float p0, float p1, float p2, float p3, float p4, float p5, float p6, float p7) {
    Dsp *d = e.addDsp(ch, makeTremolo(e.outSampleRate()));
    const float p[8] = {p0, p1, p2, p3, p4, p5, p6, p7};
    for (int i = 0; i < 8; ++i) d->setFloat(i, p[i]);
    return d;
}

Dsp *addHighPass(Engine &e, int ch, float freq, float res) {
    Dsp *d = e.addDsp(ch, makeHighPass(e.outSampleRate()));
    d->setFloat(0, freq);
    d->setFloat(1, res);
    return d;
}

Dsp *addLowPass(Engine &e, int ch, float freq, float res) {
    Dsp *d = e.addDsp(ch, makeLowPass(e.outSampleRate()));
    d->setFloat(0, freq);
    d->setFloat(1, res);
    return d;
}

Dsp *addBitcrusher(Engine &e, int ch, int bits, int targetRate) {
    Dsp *d = e.addDsp(ch, std::unique_ptr<Dsp>(new BitcrusherDsp(e.outSampleRate(), bits, targetRate)));
    return d;
}

Dsp *addRingMod(Engine &e, int ch, float freq) {
    Dsp *d = e.addDsp(ch, std::unique_ptr<Dsp>(new RingModulationDsp(e.outSampleRate())));
    d->setFloat(0, freq);
    return d;
}

Dsp *addInvert(Engine &e, int ch) {
    return e.addDsp(ch, std::unique_ptr<Dsp>(new InvertDsp()));
}

Dsp *addConvolutionReverb(Engine &e, int ch, float wetDb, float dryDb) {
    Dsp *d = e.addDsp(ch, makeConvolutionReverb(e.outSampleRate()));
    d->setFloat(1, wetDb);
    d->setFloat(2, dryDb);
    return d;
}

void setSoundFrequency(Engine &e, float f) {
    e.setPlaybackFrequency(f);
}

void addRadioEffect(Engine &e) {
    Dsp *mb = e.addDsp(0, makeMultibandEq(e.outSampleRate()));
    mb->setInt(0, 7);
    mb->setFloat(1, 600.0f);
    mb->setFloat(3, -30.0f);
    mb->setInt(8, 8);
    mb->setFloat(9, 9000.0f);
    mb->setFloat(11, -18.0f);
    addDistortion(e, 0, 0.9f);
    addParamEq(e, 0, 3650.0f, 1.05f, 9.5f);
    addLimiter(e, 0, 0, 1000.0f, -0.0f, 0.0f);
    addHighPass(e, 0, 600.0f, 1.0f);
    addLowPass(e, 0, 2500.0f, 1.0f);
}

void buildMusicEffect(Engine &e, int effectId) {
    const MusicScore *sc = findMusicScore(effectId);
    if (!sc) return;
        float p[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (!sc->steps.empty()) {
        const auto &s0 = sc->steps[0];
        for (int i = 0; i < 4 && i < (int)s0.size(); ++i) p[i] = s0[(size_t)i];
    }
    if (effectId == kFxMusic08) addPitch(e, 0, 1024, 1.2f);
    if (effectId == kFxMusic07) addPitch(e, 0, 256, 1.5f);
    addVocoder(e, 0, p[0], p[1], p[2], p[3]);
    if (e.bgmExpected_) {
        addNormalize(e, 0, 500.0f, 0.2f, 1.6f);
        addCompressor(e, 0, -15.0f, 50.0f, 20.0f, 100.0f, 0.0f);
        e.bgmVol_ = 0.7f;
    }
    if (effectId == kFxMusic05) addEcho(e, 0, 697.67f, 20.0f, 0.0f, -16.0f);
}

}

void buildEffect(Engine &e, int effectId, int nativeFreq) {
    const float nf = (float)nativeFreq;

    if (effectId >= kFxMusic01 && effectId <= kFxMusic09) {
        buildMusicEffect(e, effectId);
        return;
    }

    switch (effectId) {
        case kFxPassthrough:
            break;
        case kFxPitchX2:
            addPitch(e, 0, 1024, 2.0f);
            break;
        case kFxRobotEcho:
            setSoundFrequency(e, nf * 1.2f);
            addEcho(e, 0, 12.0f, 85.0f, 0.0f, 0.0f);
            addFlange(e, 0, 100.0f, 0.75f, 0.1f);
            break;
        case kFxRobotDeep:
            setSoundFrequency(e, nf * 0.85f);
            addEcho(e, 0, 20.0f, 85.0f, 0.0f, 0.0f);
            addFlange(e, 0, 100.0f, 0.75f, 0.1f);
            break;
        case kFxSpeedX2:
            setSoundFrequency(e, nf + nf);
            break;
        case kFxSlowDrift:
            setSoundFrequency(e, nf * 0.48f);
            addPitch(e, 0, 2048, 2.0f);
            break;
        case kFxDarkEcho:
            setSoundFrequency(e, nf * 0.8f);
            addEcho(e, 0, 5.0f, 50.0f, 0.0f, 0.0f);
            addFlange(e, 0, 50.0f, 0.75f, 0.1f);
            break;
        case kFxReverse:
            setSoundFrequency(e, -nf);
            break;
        case kFxLowGrowl:
            setSoundFrequency(e, nf * 0.75f);
            addPitch(e, 0, 256, 0.75f);
            break;
        case kFxFastLow:
            setSoundFrequency(e, nf / 0.6f);
            addPitch(e, 0, 256, 0.6f);
            break;
        case kFxSlowDeep:
            setSoundFrequency(e, nf * 0.75f);
            break;
        case kFxPhoneBand:
            addHighPass(e, 0, 5000.0f, 1.0f);
            addLowPass(e, 0, 5000.0f, 1.0f);
            addNormalize(e, 0, 0.0f, 0.1f, 20.0f);
            addDistortion(e, 0, 0.1f);
            break;
        case kFxSmallRoom:
            addReverb(e, 0, 1000.0f, 20.0f, 40.0f, 5000.0f, 50.0f, 100.0f, 65.0f, 250.0f, 0.0f, 20000.0f, 100.0f, -6.0f, 0.0f);
            break;
        case kFxHallReverb:
            addReverb(e, 0, 4500.0f, 20.0f, 40.0f, 5000.0f, 50.0f, 100.0f, 100.0f, 250.0f, 0.0f, 20000.0f, 100.0f, -6.0f, 0.0f);
            break;
        case kFxLongEcho:
            addEcho(e, 0, 450.0f, 50.0f, 0.0f, -5.0f);
            break;
        case kFxTremoloSlow:
            addTremolo(e, 0, 12.0f, 1.0f, 1.0f, 0.0f, 0.5f, 0.5f, 0.0f, 0.0f);
            break;
        case kFxLowWobble:
            setSoundFrequency(e, nf * 0.75f);
            addPitch(e, 0, 256, 1.0f);
            break;
        case kFxPitchBright:
            addPitch(e, 0, 1024, 1.6f);
            break;
        case kFxHighVibrato:
            addPitch(e, 0, 1024, 2.0f);
            break;
        case kFxPitchWobble:
        case kFxPitchWobbleHigh:
            addPitch(e, 0, 1024, 1.0f);
            break;
        case kFxDarkHall:
            setSoundFrequency(e, nf * 0.75f);
            addPitch(e, 0, 256, 1.0f);
            addReverb(e, 0, 4500.0f, 20.0f, 40.0f, 5000.0f, 50.0f, 100.0f, 100.0f, 250.0f, 0.0f, 20000.0f, 100.0f, -6.0f, 0.0f);
            addEcho(e, 0, 450.0f, 50.0f, 0.0f, -60.0f);
            break;
        case kFxHornDrive:
            addHighPass(e, 0, 600.0f, 1.0f);
            addLowPass(e, 0, 2600.0f, 1.0f);
            addDistortion(e, 0, 0.9f);
            break;
        case kFxHauntedHall:
            setSoundFrequency(e, nf * 0.8f);
            addReverb(e, 0, 4000.0f, 55.0f, 81.0f, 5000.0f, 75.0f, 100.0f, 100.0f, 400.0f, 0.0f, 20000.0f, 100.0f, -6.0f, 0.0f);
            addEcho(e, 0, 325.0f, 40.0f, -80.0f, 0.0f);
            break;
        case kFxSpinMod:
            addPitch(e, 0, 256, 1.0f);
            break;
        case kFxPitchDeep:
            addPitch(e, 0, 256, 0.64f);
            break;
        case kFxRobotLead:
            setSoundFrequency(e, nf * 0.8f);
            addEcho(e, 0, 20.0f, 50.0f, 0.0f, 0.0f);
            addFlange(e, 0, 100.0f, 0.75f, 0.1f);
            break;
        case kFxHeavyChain:
            setSoundFrequency(e, nf * 0.75f);
            addEcho(e, 0, 20.0f, 40.0f, 0.0f, 0.0f);
            addFlange(e, 0, 100.0f, 0.75f, 0.1f);
            addHighPass(e, 0, 600.0f, 1.0f);
            addLowPass(e, 0, 2600.0f, 1.0f);
            addDistortion(e, 0, 0.5f);
            break;
        case kFxRobotMod:
            addEcho(e, 0, 20.0f, 85.0f, 0.0f, 0.0f);
            addFlange(e, 0, 100.0f, 0.75f, 0.1f);
            break;
        case kFxSpeedHigh:
            setSoundFrequency(e, nf * 1.6f);
            break;
        case kFxMachineMod:
            addEcho(e, 0, 10.0f, 50.0f, 0.0f, 0.0f);
            addTremolo(e, 0, 15.0f, 0.75f, 0.0f, 0.0f, 0.75f, 0.0f, 0.0f, 0.0f);
            addFlange(e, 0, 50.0f, 0.75f, 0.1f);
            addPitch(e, 0, 1024, 0.9f);
            break;
        case kFxPitchDrop:
        case kFxPitchRise:
            break;
        case kFxSlowPitchX2:
            setSoundFrequency(e, nf * 0.7f);
            addPitch(e, 0, 256, 2.0f);
            break;
        case kFxDualPitchX2:
            setSoundFrequency(e, nf * 0.85f);
            addPitch(e, 0, 256, 2.0f);
            addPitch(e, 0, 256, 2.0f);
            break;
        case kFxDualPitchDeep:
            setSoundFrequency(e, nf * 0.8f);
            addPitch(e, 0, 512, 0.6f);
            addPitch(e, 0, 256, 2.0f);
            break;
        case kFxSlowCrawl:
            setSoundFrequency(e, nf * 0.45f);
            break;
        case kFxSubmerged:
            addReverb(e, 0, 1500.0f, 40.0f, 11.0f, 5000.0f, 10.0f, 100.0f, 100.0f, 250.0f, 0.0f, 500.0f, 92.0f, 7.0f, 0.0f);
            addLowPass(e, 0, 700.0f, 2.0f);
            addHighPass(e, 0, 700.0f, 1.0f);
            addCompressor(e, 0, 0.0f, 50.0f, 0.1f, 5.0f, 0.0f);
            break;
        case kFxConvWidthUp:
            addConvolutionReverb(e, -1, -15.0f, -80.0f);
            addPitch(e, 1, 1024, 1.2599f);
            break;
        case kFxConvEchoUp:
            setSoundFrequency(e, nf * 0.7f);
            addEcho(e, -1, 325.0f, 20.0f, -80.0f, 0.0f);
            addPitch(e, 1, 512, 1.2f);
            break;
        case kFxSplitDetuneLow:
            addPitch(e, 0, 512, 0.7f);
            addPitch(e, 1, 512, 0.644f);
            addInvert(e, 1);
            break;
        case kFxTripleDetune:
            addPitch(e, 0, 512, 0.8f);
            addPitch(e, 2, 512, 1.2f);
            break;
        case kFxHighTremolo:
            setSoundFrequency(e, nf * 1.2f);
            addPitch(e, -1, 1024, 2.0f);
            addPitch(e, 0, 1024, 1.1f);
            addPitch(e, 1, 1024, 1.2f);
            addTremolo(e, 1, 15.0f, 0.75f, 0.0f, 0.0f, 0.75f, 0.0f, 0.0f, 0.0f);
            break;
        case kFxTripleHigh: {
            setSoundFrequency(e, ((nf * 1.0595f) * 1.0595f) * 1.0595f);
            addEcho(e, 1, 50.0f, 0.0f, -80.0f, 0.0f);
            addEcho(e, 2, 160.0f, 0.0f, -80.0f, 0.0f);
            addPitch(e, 0, 1024, 1.3348f);
            addPitch(e, 1, 1024, 2.0f);
            addPitch(e, 2, 1024, 1.6818f);
            e.setChannelVolume(0, 0.5f);
            e.setChannelVolume(2, 0.5f);
            break;
        }
        case kFxTripleConv:
            setSoundFrequency(e, nf * 0.75f);
            addPitch(e, 0, 256, 1.0595f);
            addPitch(e, 1, 256, 0.70711f);
            addPitch(e, 2, 256, 2.0f);
            addPitch(e, 2, 256, 1.1225f);
            addConvolutionReverb(e, -1, -15.0f, -80.0f);
            e.setChannelVolume(0, 0.5f);
            e.setChannelVolume(1, 0.5f);
            break;
        case kFxMaskDrive:
            addHighPass(e, 0, 5000.0f, 1.0f);
            addLowPass(e, 0, 5000.0f, 1.0f);
            addDistortion(e, 0, 0.95f);
            addPitch(e, 0, 256, 0.68f);
            e.setChannelVolume(0, 0.5f);
            break;
        case kFxVocoderTriad:
            addVocoder(e, 0, 261.63f, 329.63f, 392.0f, 0.0f);
            break;
        case kFxVocoderSeq:
            addVocoder(e, 0, 261.63f, 0.0f, 0.0f, 0.0f);
            break;
        case kFxPitchSoftHigh:
            setSoundFrequency(e, nf * 0.9f);
            addPitch(e, 0, 1024, 1.3f);
            addPitch(e, 0, 512, 1.1f);
            break;
        case kFxPitchLayers:
            setSoundFrequency(e, nf * 0.8f);
            addPitch(e, 0, 512, 0.6f);
            addPitch(e, 0, 1024, 0.8f);
            addPitch(e, 0, 256, 2.0f);
            break;
        case kFxBitcrush:
            addBitcrusher(e, 0, 8, 4096);
            addLowPass(e, 0, 4096.0f, 1.0f);
            break;
        case kFxRingRobot:
            addPitch(e, 0, 1024, 1.2f);
            addRingMod(e, 0, 24.0f);
            addEcho(e, 0, 5.0f, 50.0f, 0.0f, 0.0f);
            addParamEq(e, 0, 3000.0f, 1.0f, 4.0f);
            addReverb(e, 0, 1.5f, 20.0f, 50.0f, 5000.0f, 50.0f, 80.0f, 80.0f, 250.0f, 0.0f, 6000.0f, 100.0f, -6.0f, 0.0f);
            addFlange(e, 0, 100.0f, 0.5f, 0.5f);
            addDistortion(e, 0, 0.6f);
            e.setChannelVolume(0, 0.5f);
            break;
        case kFxVocoderLow:
            addVocoder(e, 0, 60.0f, 0.0f, 0.0f, 0.0f);
            addParamEq(e, 0, 1000.0f, 1.0f, 4.0f);
            addParamEq(e, 0, 8000.0f, 1.0f, 4.0f);
            addReverb(e, 0, 1.5f, 20.0f, 50.0f, 5000.0f, 50.0f, 80.0f, 80.0f, 250.0f, 0.0f, 6000.0f, 100.0f, -6.0f, 0.0f);
            break;
        case kFxRadioBand:
            addRadioEffect(e);
            break;
        default:
            break;
    }
}

}
