#pragma once

#include <cmath>
#include <cstdint>

namespace voicefx {

constexpr float kPi        = 3.1415927410125732f;
constexpr float kTwoPi     = 6.2831854820251465f;
constexpr float kDbToExp   = 0.16609640419483185f;
constexpr float kDbToExpSq = 0.3321928083896637f;
constexpr float kInv32767  = 3.0518509447574615e-05f;
constexpr float kInv16384  = 6.103515625e-05f;
constexpr float kInv2Pi    = 0.15915493667125702f;
constexpr float kInvPiVec  = 0.31830987334251404f;

extern float ditherLowPass;
extern float ditherHighPass;

inline int32_t toInt32(float v) {
    if (std::isnan(v)) return 0;
    if (v >= 2147483648.0f) return 0x7FFFFFFF;
    if (v <= -2147483648.0f) return (-2147483647 - 1);
    return (int32_t)v;
}

inline float dbToLinear(float db, float floorDb = -80.0f) {
    return (db > floorDb) ? std::exp2(kDbToExp * db) : 0.0f;
}

inline void fillCosTable(float *table, int count = 8192) {
    for (int i = 0; i < count; ++i)
        table[i] = std::cos((float)i * 0.0001917476038215682f);
}

inline float cosLookup(const float *table, float x) {
    int32_t w = toInt32(x * 32768.0f);
    if (w < 0) w = -w;
    const uint32_t idx = (uint32_t)w & 0x7FFFu;
    switch (idx >> 13) {
        case 0: return table[idx];
        case 1: return -table[0x3FFF - idx];
        case 2: return -table[idx - 0x4000];
        default: return table[idx ^ 0x7FFF];
    }
}

inline float sinLookup(const float *table, float x) {
    return cosLookup(table, x + -0.25f);
}

}
