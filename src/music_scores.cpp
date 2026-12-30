#include "voicefx_internal.h"

#include <cmath>
#include <utility>
#include <vector>

namespace voicefx {

namespace {

constexpr float kFSharp4 = 370.0008f, kG4 = 392.00223f, kGSharp4 = 415.3119f, kA4 = 440.00766f;
constexpr float kB4 = 493.89194f, kC5 = 523.2603f, kD5 = 587.33984f, kE5 = 659.2668f;
constexpr float kF5 = 698.4689f, kG5 = 784.0049f, kA5 = 880.01575f, kB5 = 987.7844f;
constexpr float kC6 = 1046.5211f;
constexpr float kA2 = 110.00179f, kB2 = 123.47285f, kC3 = 130.81493f, kCSharp3 = 138.5936f;
constexpr float kD3 = 146.83481f, kDSharp3 = 155.56607f, kE3 = 164.81651f, kF3 = 174.61703f;
constexpr float kFSharp3 = 185.0003f, kG3 = 196.001f, kGSharp3 = 207.65584f, kA3 = 220.00371f;
constexpr float kASharp3 = 233.08582f, kB3 = 246.94582f, kCSharp4 = 277.18735f, kD4 = 293.66977f;
constexpr float kDSharp4 = 311.13232f, kE4 = 329.6332f, kF4 = 349.23425f;
constexpr float kMiddleC = 261.63f;

using Note = std::vector<float>;

float pitchDivisor(float f) {
    if (f > 0.0f && f != 1.0f) {
        const double e = std::round(std::log((double)f) / 0.057762311286495956);
        return (float)std::pow(1.0594631433486938, e);
    }
    return 1.0f;
}

struct ScoreBuilder {
    int count;
    float divisor;
    std::vector<Note> steps;
    explicit ScoreBuilder(int totalSteps, float ratio = 0.0f) : count(totalSteps) {
        divisor = pitchDivisor(ratio);
        steps.resize((size_t)totalSteps);
    }
    void fill(int start, int end, const Note &note) {
        Note n = note;
        if (divisor != 1.0f && divisor != 0.0f)
            for (auto &v : n) v = v / divisor;
        for (int i = start; i <= end && i < count; ++i) {
            if (i < 0) continue;
            steps[(size_t)i] = n;
        }
    }
    void placeRange(int bar, int pos, int barEnd, int posEnd, const Note &note) {
        const int startStep = ((bar - 1) << 4) + pos;
        const int endStep = ((barEnd - 1) << 4) + posEnd;
        fill(startStep, endStep, note);
    }
};

std::vector<std::pair<int, MusicScore>> buildScores() {
    std::vector<std::pair<int, MusicScore>> out;

    {
        ScoreBuilder b(32);
        const Note noteA = {kFSharp3, kASharp3, kCSharp4};
        const Note noteB = {kGSharp3, kMiddleC, kDSharp4};
        const Note noteC = {kA3, kCSharp4, kE4};
        const Note noteE = {kB3, kDSharp4, kFSharp4};
        b.fill(0, 7, noteA);
        b.fill(8, 15, noteB);
        b.fill(16, 23, noteC);
        b.fill(24, 31, noteE);
        out.push_back({kFxMusic01, MusicScore{"track_01", 97, b.steps}});
    }
    {
        ScoreBuilder b(32);
        const Note noteG = {kD4, kFSharp4, kA4};
        const Note noteD = {kASharp3, kD4, kF4};
        const Note noteF = {kMiddleC, kE4, kG4};
        b.fill(0, 13, noteG);
        b.fill(14, 21, noteD);
        b.fill(22, 31, noteF);
        out.push_back({kFxMusic02, MusicScore{"track_02", 110, b.steps}});
    }
    {
        ScoreBuilder b(64);
        b.fill(0, 15, Note{kE4, kB4, kE5});
        b.fill(16, 23, Note{kMiddleC, kG4, kE5});
        b.fill(24, 31, Note{kG4, kB4, kD5});
        b.fill(32, 47, Note{kG4, kG4, kC5});
        b.fill(48, 55, Note{kG4, kB4, kD5});
        b.fill(56, 63, Note{kD4, kA4, kD5});
        out.push_back({kFxMusic03, MusicScore{"track_03", 126, b.steps}});
    }
    {
        ScoreBuilder b(64);
        const Note noteA = {kA2, kA3};
        const Note noteB = {kB2, kB3};
        const Note noteC = {kC3, kMiddleC};
        const Note noteD = {kCSharp3, kCSharp4};
        const Note noteE = {kD3, kD4};
        const Note noteF = {kDSharp3, kDSharp4};
        const Note noteG = {kE3, kE4};
        const Note noteH = {kF3, kF4};
        const Note noteI = {kG3, kG4};
        const Note noteJ = {kA3, kA4};
        b.fill(0, 1, noteG);
        b.fill(2, 2, noteB);
        b.fill(3, 3, noteC);
        b.fill(4, 5, noteE);
        b.fill(6, 6, noteC);
        b.fill(7, 7, noteB);
        b.fill(8, 9, noteA);
        b.fill(10, 10, noteA);
        b.fill(11, 11, noteC);
        b.fill(12, 13, noteG);
        b.fill(14, 14, noteE);
        b.fill(15, 15, noteC);
        b.fill(16, 17, noteB);
        b.fill(18, 18, noteB);
        b.fill(19, 19, noteC);
        b.fill(20, 21, noteE);
        b.fill(22, 23, noteG);
        b.fill(24, 25, noteC);
        b.fill(26, 27, noteA);
        b.fill(28, 32, noteA);
        b.fill(33, 34, noteE);
        b.fill(35, 35, noteH);
        b.fill(36, 37, noteJ);
        b.fill(38, 38, noteI);
        b.fill(39, 39, noteH);
        b.fill(40, 42, noteG);
        b.fill(43, 43, noteC);
        b.fill(44, 45, noteG);
        b.fill(46, 46, noteE);
        b.fill(47, 47, noteC);
        b.fill(48, 49, noteB);
        b.fill(50, 50, noteB);
        b.fill(51, 51, noteC);
        b.fill(52, 53, noteE);
        b.fill(54, 55, noteG);
        b.fill(56, 57, noteC);
        b.fill(58, 59, noteA);
        b.fill(60, 63, noteA);
        out.push_back({kFxMusic04, MusicScore{"track_04", 75, b.steps}});
    }
    {
        ScoreBuilder b(64);
        const Note noteA = {kC3, kMiddleC};
        const Note noteB = {kCSharp3, kCSharp4};
        const Note noteC = {kD3, kD4};
        const Note noteD = {kDSharp3, kDSharp4};
        const Note noteE = {kB2, kB3};
        b.fill(0, 15, noteA);
        b.fill(16, 31, noteB);
        b.fill(32, 47, noteC);
        b.fill(48, 59, noteD);
        b.fill(60, 63, noteE);
        out.push_back({kFxMusic05, MusicScore{"track_05", 86, b.steps}});
    }
    {
        ScoreBuilder b(64);
        b.fill(0, 9, Note{kF3, kA3, kDSharp4});
        b.fill(10, 17, Note{kF3, kGSharp3, kD4});
        b.fill(18, 25, Note{kF3, kA3, kCSharp4});
        b.fill(26, 33, Note{kF3, kA3, kMiddleC});
        b.fill(34, 37, Note{kF3, kASharp3, kD4});
        b.fill(38, 41, Note{kG3, kMiddleC, kG4});
        b.fill(42, 55, Note{kA3, kMiddleC, kF4});
        b.fill(56, 56, Note{kB3, kD4, kA4});
        b.fill(57, 58, Note{kA3, kD4, kGSharp4});
        b.fill(59, 63, Note{kG3, kMiddleC, kG4});
        out.push_back({kFxMusic06, MusicScore{"track_06", 124, b.steps}});
    }
    {
        ScoreBuilder b(8 << 4, 4.0f);
        b.placeRange(1, 0, 1, 7, Note{kD4});
        b.placeRange(1, 8, 1, 9, Note{kCSharp4});
        b.placeRange(1, 10, 1, 13, Note{kD4});
        b.placeRange(1, 14, 2, 7, Note{kA4});
        b.placeRange(2, 8, 2, 15, Note{kE4});
        b.placeRange(3, 0, 3, 7, Note{kFSharp4});
        b.placeRange(3, 8, 3, 9, Note{kE4});
        b.placeRange(3, 10, 3, 13, Note{kFSharp4});
        b.placeRange(3, 14, 4, 9, Note{kG4});
        b.placeRange(4, 10, 4, 11, Note{kFSharp4});
        b.placeRange(4, 12, 4, 15, Note{kE4});
        b.placeRange(5, 0, 5, 7, Note{kD4});
        b.placeRange(5, 8, 5, 13, Note{kMiddleC});
        b.placeRange(5, 14, 6, 9, Note{kE4});
        b.placeRange(6, 10, 6, 11, Note{kF4});
        b.placeRange(6, 12, 6, 13, Note{kG4});
        b.placeRange(6, 14, 7, 9, Note{kA4});
        b.placeRange(7, 10, 7, 11, Note{kG4});
        b.placeRange(7, 12, 7, 13, Note{kFSharp4});
        b.placeRange(7, 14, 8, 7, Note{kD4});
        b.placeRange(8, 8, 8, 15, Note{kCSharp4});
        out.push_back({kFxMusic07, MusicScore{"track_07", 165, b.steps}});
    }
    {
        ScoreBuilder b(8 << 4, 2.0f);
        const Note xa = {kA3, kA3, kA3};
        const Note xb = {kMiddleC, kMiddleC, kMiddleC};
        const Note xc = {kD4, kD4, kD4};
        const Note xd = {kFSharp4, kFSharp4, kFSharp4};
        const Note xe = {kG4, kG4, kG4};
        const Note xf = {kA4, kA4, kA4};
        const Note xg = {kB4, kB4, kB4};
        const Note xh = {kC5, kC5, kC5};
        const Note xi = {kD5, kD5, kD5};
        const Note xj = {kF5, kF5, kF5};
        const Note oa = {kB4, kB3, kB5};
        const Note ob = {kC5, kMiddleC, kC6};
        b.placeRange(1, 0, 1, 3, xc);
        b.placeRange(1, 4, 1, 7, xf);
        b.placeRange(1, 8, 1, 9, xe);
        b.placeRange(1, 10, 1, 11, xd);
        b.placeRange(1, 12, 1, 13, xc);
        b.placeRange(1, 14, 2, 3, xb);
        b.placeRange(2, 4, 2, 13, xc);
        b.placeRange(2, 14, 2, 15, xa);
        b.placeRange(3, 0, 3, 3, xc);
        b.placeRange(3, 4, 3, 7, xf);
        b.placeRange(3, 8, 3, 9, xe);
        b.placeRange(3, 10, 3, 13, xd);
        b.placeRange(3, 14, 4, 5, xh);
        b.placeRange(4, 6, 4, 15, xg);
        b.placeRange(5, 0, 5, 1, xh);
        b.placeRange(5, 2, 5, 3, xi);
        b.placeRange(5, 4, 5, 7, xj);
        b.placeRange(5, 8, 5, 9, xi);
        b.placeRange(5, 10, 6, 1, xh);
        b.placeRange(6, 2, 6, 3, xi);
        b.placeRange(6, 4, 6, 7, xj);
        b.placeRange(6, 8, 6, 9, xi);
        b.placeRange(6, 10, 6, 15, xh);
        b.placeRange(7, 0, 7, 1, xf);
        b.placeRange(7, 2, 7, 3, xe);
        b.placeRange(7, 4, 7, 5, xd);
        b.placeRange(7, 6, 7, 15, xc);
        b.placeRange(8, 0, 8, 5, ob);
        b.placeRange(8, 6, 8, 15, oa);
        out.push_back({kFxMusic08, MusicScore{"track_08", 140, b.steps}});
    }
    {
        ScoreBuilder b(16 << 4, 2.0f);
        const Note noteA = {kMiddleC, kE4, kG4};
        const Note noteB = {kMiddleC, kF4, kA4};
        const Note noteC = {kD4, kG4, kB4};
        const Note noteD = {kE4, kG4, kC5};
        const Note noteE = {kG4, kB4, kD5};
        const Note noteF = {kG4, kC5, kE5};
        const Note noteG = {kA4, kC5, kF5};
        const Note noteH = {kC5, kE5, kG5};
        const Note noteI = {kC5, kF5, kA5};
        const Note noteJ = {kG4, kB4, kD5};
        const Note noteK = {kG4, kB4, kE5};
        const Note noteL = {kA4, kD5, kF5};
        const Note noteM = {kB4, kD5, kG5};
        const Note noteN = {kF4, kA4, kD5};
        const Note noteO = {kA4, kC5, kE5};
        b.placeRange(1, 0, 2, 1, noteF);
        b.placeRange(2, 2, 2, 3, noteH);
        b.placeRange(2, 4, 2, 6, noteD);
        b.placeRange(2, 7, 2, 7, noteE);
        b.placeRange(2, 8, 2, 15, noteF);
        b.placeRange(3, 0, 3, 9, noteG);
        b.placeRange(3, 10, 4, 1, noteF);
        b.placeRange(4, 2, 4, 5, noteJ);
        b.placeRange(4, 6, 4, 7, noteK);
        b.placeRange(4, 8, 4, 11, noteJ);
        b.placeRange(4, 12, 4, 15, noteM);
        b.placeRange(5, 0, 6, 1, noteF);
        b.placeRange(6, 2, 6, 3, noteH);
        b.placeRange(6, 4, 6, 6, noteD);
        b.placeRange(6, 7, 6, 7, noteE);
        b.placeRange(6, 8, 6, 15, noteF);
        b.placeRange(7, 0, 7, 9, noteG);
        b.placeRange(7, 10, 7, 15, noteF);
        b.placeRange(8, 0, 8, 3, noteM);
        b.placeRange(8, 4, 8, 5, noteL);
        b.placeRange(8, 6, 8, 7, noteJ);
        b.placeRange(8, 8, 8, 15, noteD);
        b.placeRange(9, 0, 9, 1, noteA);
        b.placeRange(9, 2, 9, 3, noteF);
        b.placeRange(9, 4, 9, 5, noteE);
        b.placeRange(9, 6, 9, 7, noteD);
        b.placeRange(9, 8, 10, 1, noteA);
        b.placeRange(10, 2, 10, 3, noteF);
        b.placeRange(10, 4, 10, 5, noteE);
        b.placeRange(10, 6, 10, 7, noteD);
        b.placeRange(10, 8, 11, 1, noteB);
        b.placeRange(11, 2, 11, 3, noteG);
        b.placeRange(11, 4, 11, 5, noteO);
        b.placeRange(11, 6, 11, 7, noteN);
        b.placeRange(11, 8, 11, 15, noteC);
        b.placeRange(12, 0, 12, 3, noteM);
        b.placeRange(12, 4, 12, 5, noteL);
        b.placeRange(12, 6, 12, 7, noteJ);
        b.placeRange(12, 8, 12, 15, noteF);
        b.placeRange(13, 0, 13, 1, noteA);
        b.placeRange(13, 2, 13, 3, noteF);
        b.placeRange(13, 4, 13, 5, noteE);
        b.placeRange(13, 6, 13, 7, noteD);
        b.placeRange(13, 8, 14, 1, noteA);
        b.placeRange(14, 2, 14, 3, noteF);
        b.placeRange(14, 4, 14, 5, noteE);
        b.placeRange(14, 6, 14, 7, noteD);
        b.placeRange(14, 8, 15, 1, noteB);
        b.placeRange(15, 2, 15, 3, noteG);
        b.placeRange(15, 4, 15, 5, noteO);
        b.placeRange(15, 6, 15, 7, noteN);
        b.placeRange(15, 8, 15, 15, noteM);
        b.placeRange(16, 0, 16, 1, noteI);
        b.placeRange(16, 2, 16, 3, noteM);
        b.placeRange(16, 4, 16, 5, noteL);
        b.placeRange(16, 6, 16, 7, noteJ);
        b.placeRange(16, 8, 16, 11, noteD);
        b.placeRange(16, 12, 16, 15, noteM);
        out.push_back({kFxMusic09, MusicScore{"track_09", 140, b.steps}});
    }
    return out;
}

}

const MusicScore *findMusicScore(int effectId) {
    static const std::vector<std::pair<int, MusicScore>> scores = buildScores();
    for (const auto &kv : scores)
        if (kv.first == effectId) return &kv.second;
    return nullptr;
}

}
