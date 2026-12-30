#pragma once
#include "fma.h"

namespace voicefx {
namespace pitch_fft {

inline void swapPair(float *d, int a, int b) {
    const float ar = d[a], ai = d[a + 1];
    d[a] = d[b]; d[a + 1] = d[b + 1];
    d[b] = ar; d[b + 1] = ai;
}
inline void swapPairConj(float *d, int a, int b) {
    const float ar = d[a], ai = d[a + 1];
    const float br = d[b], bi = d[b + 1];
    d[a] = br; d[a + 1] = -bi;
    d[b] = ar; d[b + 1] = -ai;
}

inline void digitReversePlain(float *d, int size, int *scratch) {
    scratch[0] = 0;
    int half = 1;
    while (8 * half < size) {
        size >>= 1;
        for (int i = 0; i < half; i++) scratch[half + i] = scratch[i] + size;
        half *= 2;
    }
    if (8 * half == size) {
        int base = 0;
        for (int group = 0; group < half; group++) {
            int offset = 0, idx = 0;
            const int groupOffset = 2 * group;
            const int scratchGroup = scratch[group];
            while (offset != base) {
                const int s = scratch[idx++];
                const int first = s + groupOffset;
                const int second = offset + scratchGroup;
                swapPair(d, first, second);
                swapPair(d, first + 4 * half, second + 2 * half);
                swapPair(d, first + 2 * half, second + 4 * half);
                swapPair(d, first + 6 * half, second + 6 * half);
                offset += 2;
            }
            const int center = scratchGroup + 2 * (half + group);
            base += 2;
            swapPair(d, center, center + 2 * half);
        }
    } else {
        for (int j = 1; j < half; j++) {
            const int scratchJ = scratch[j];
            const int twiceJ = 2 * j;
            const int scratchJPlus2Half = 2 * half + scratchJ;
            for (int k = 0; k < j; k++) {
                const int base = scratch[k] + twiceJ;
                swapPair(d, base, scratchJ + 2 * k);
                swapPair(d, base + 2 * half, scratchJPlus2Half + 2 * k);
            }
        }
    }
}

inline void digitReverseConjugate(float *d, int size, int *scratch) {
    scratch[0] = 0;
    int half = 1;
    while (8 * half < size) {
        size >>= 1;
        for (int i = 0; i < half; i++) scratch[half + i] = scratch[i] + size;
        half *= 2;
    }
    if (8 * half == size) {
        int base = 0;
        for (int group = 0; group < half; group++) {
            int offset = 0, idx = 0;
            const int scratchGroup = scratch[group];
            const int groupOffset = 2 * group;
            while (offset != base) {
                const int s = scratch[idx++];
                const int first = s + groupOffset;
                const int second = scratchGroup + offset;
                swapPairConj(d, first, second);
                swapPairConj(d, first + 4 * half, second + 2 * half);
                swapPairConj(d, first + 2 * half, second + 4 * half);
                swapPairConj(d, first + 6 * half, second + 6 * half);
                offset += 2;
            }
            const int center = scratchGroup + 2 * group;
            d[center + 1] = -d[center + 1];
            swapPairConj(d, center + 2 * half, center + 4 * half);
            d[center + 6 * half + 1] = -d[center + 6 * half + 1];
            base += 2;
        }
    } else {
        d[1] = -d[1];
        d[2 * half + 1] = -d[2 * half + 1];
        for (int j = 1; j < half; j++) {
            const int scratchJ = scratch[j];
            const int twiceJ = 2 * j;
            const int scratchJPlus2Half = 2 * half + scratchJ;
            for (int k = 0; k < j; k++) {
                const int base = scratch[k] + twiceJ;
                swapPairConj(d, base, scratchJ + 2 * k);
                swapPairConj(d, base + 2 * half, scratchJPlus2Half + 2 * k);
            }
            const int firstNeg = scratchJ + 2 * j + 1;
            const int secondNeg = 2 * half + 1 + scratchJ + 2 * j;
            d[firstNeg] = -d[firstNeg];
            d[secondNeg] = -d[secondNeg];
        }
    }
}

inline void radix8Stage(float *d, const float *tw, int N) {
    {
        const float cos45 = tw[2];
        const float ar = d[0], ai = d[1], br = d[2], bi = d[3];
        const float cr = d[4], ci = d[5], dr = d[6], di = d[7];
        const float er = d[8], ei = d[9], fr = d[10], fi = d[11];
        const float gr = d[12], gi = d[13], hr = d[14], hi = d[15];
        const float sumABr = br + ar, sumABi = bi + ai, diffABr = ar - br, diffABi = ai - bi;
        const float sumCDr = dr + cr, sumCDi = di + ci, diffCDr = cr - dr, diffCDi = ci - di;
        const float y0r = sumCDr + sumABr, y0i = sumCDi + sumABi;
        const float y2r = sumABr - sumCDr, y2i = sumABi - sumCDi;
        d[0] = y0r; d[1] = y0i;
        const float y1r = diffABr - diffCDi;
        d[4] = y2r; d[5] = y2i;
        const float y1i = diffCDr + diffABi;
        const float y3r = diffCDi + diffABr, y3i = diffABi - diffCDr;
        d[2] = y1r; d[3] = y1i;
        d[6] = y3r; d[7] = y3i;
        const float diffEFr = er - fr, diffEFi = ei - fi, diffGHr = gr - hr, diffGHi = gi - hi;
        const float sumEFr = fr + er, sumEFi = fi + ei, sumGHr = hr + gr, sumGHi = hi + gi;
        const float diagA = diffEFr - diffGHi, diagB = diffGHr + diffEFi;
        const float diagC = diffGHi + diffEFr, diagD = diffGHr - diffEFi;
        const float z0r = sumGHr + sumEFr, z2r = sumEFr - sumGHr;
        const float z0i = sumGHi + sumEFi, z2i = sumGHi - sumEFi;
        const float u0 = diagA - diagB, u2 = diagA + diagB;
        const float u6 = diagD - diagC, u1 = diagC + diagD;
        d[8] = z0r; d[9] = z0i;
        d[12] = z2i; d[13] = z2r;
        d[10] = u0 * cos45; d[11] = u2 * cos45;
        d[14] = u6 * cos45; d[15] = u1 * cos45;
    }
    const int blocks = N >> 3;
    for (int m = 1; m < blocks; m++) {
        float *p = d + 16 * m;
        const float ar = p[0], ai = p[1], br = p[2], bi = p[3];
        const float cr = p[4], ci = p[5], dr = p[6], di = p[7];
        const float wac = tw[2 * m], was = tw[2 * m + 1];
        const float wbr = tw[4 * m], wbi = tw[4 * m + 1];
        const float wcr = tw[4 * m + 2], wci = tw[4 * m + 3];
        float sumABi = bi + ai;
        float sumABr = br + ar;
        float diffABi = ai - bi;
        float diffABr = ar - br;
        float sumCDi = di + ci;
        float sumCDr = dr + cr;
        float diffCDr = cr - dr;
        float diffCDi = ci - di;
        float twiceWas = was + was;
        float sumDiffI = sumABi - sumCDi;
        float sumDiffR = sumABr - sumCDr;
        float mixR = diffCDr + diffABi;
        sumABr = sumCDr + sumABr;
        sumABi = sumCDi + sumABi;
        float combR = diffABr - diffCDi;
        float combI = diffABi - diffCDr;
        float twBConjR = fmaRn(-wbi, twiceWas, wbr);
        float twAIm = sumDiffI * was;
        float twARe = sumDiffR * was;
        float twBMixI = mixR * wbi;
        float twBMixR = mixR * wbr;
        twiceWas = fmaRn(twiceWas, wbr, -wbi);
        p[0] = sumABr; p[1] = sumABi;
        diffABr = diffCDi + diffABr;
        float out4R = fmaRn(sumDiffR, wac, -twAIm);
        sumDiffR = fmaRn(sumDiffI, wac, twARe);
        float out2R = fmaRn(combR, wbr, -twBMixI);
        float out2I = fmaRn(combR, wbi, twBMixR);
        sumABi = combI * twiceWas;
        float combITwB = combI * twBConjR;
        const float er = p[8], ei = p[9], fr = p[10], fi = p[11];
        p[4] = out4R; p[5] = sumDiffR;
        const float gr = p[12], gi = p[13];
        p[2] = out2R; p[3] = out2I;
        diffABi = fmaRn(diffABr, twiceWas, combITwB);
        const float hr = p[14], hi = p[15];
        out2I = fmaRn(diffABr, twBConjR, -sumABi);
        diffABr = fi + ei;
        float twiceWac = wac + wac;
        combR = fr + er;
        sumABi = hi + gi;
        sumCDi = ei - fi;
        sumCDr = hr + gr;
        diffCDr = gr - hr;
        p[6] = out2I; p[7] = diffABi;
        diffCDi = er - fr;
        const float twCConjR = fmaRn(-wci, twiceWac, wcr);
        out2R = gi - hi;
        const float diffSumI2 = diffABr - sumABi;
        twiceWac = fmaRn(wcr, twiceWac, -wci);
        sumDiffR = sumCDr + combR;
        out2I = diffCDr + sumCDi;
        sumABr = combR - sumCDr;
        diffCDr = sumCDi - diffCDr;
        diffABr = sumABi + diffABr;
        sumABi = diffCDi - out2R;
        sumCDr = diffSumI2 * wac;
        const float diffSumI2Was = diffSumI2 * was;
        sumCDi = out2I * wci;
        out2I = out2I * wcr;
        out2R = out2R + diffCDi;
        diffCDi = diffCDr * twiceWac;
        diffCDr = diffCDr * twCConjR;
        p[8] = sumDiffR; p[9] = diffABr;
        const float out6R = -fmaRn(sumABr, was, sumCDr);
        const float out6I = fmaRn(sumABr, wac, -diffSumI2Was);
        const float out5R = fmaRn(sumABi, wcr, -sumCDi);
        const float out5I = fmaRn(sumABi, wci, out2I);
        const float out7R = fmaRn(out2R, twCConjR, -diffCDi);
        p[12] = out6R; p[13] = out6I;
        const float out7I = fmaRn(out2R, twiceWac, diffCDr);
        p[10] = out5R; p[11] = out5I;
        p[14] = out7R; p[15] = out7I;
    }
}

inline void radix4Stage(float *d, const float *tw, int N, int k) {
    const float cos45 = tw[2];
    for (int f = 0; f < k; f += 2) {
        const float ar = d[f], ai = d[f + 1];
        const float br = d[f + k], bi = d[f + k + 1];
        const float cr = d[f + 2 * k], ci = d[f + 2 * k + 1];
        const float dr = d[f + 3 * k], di = d[f + 3 * k + 1];
        const float sumABr = br + ar, sumABi = bi + ai, diffABr = ar - br, diffABi = ai - bi;
        const float sumCDr = dr + cr, sumCDi = di + ci, diffCDi = ci - di, diffCDr = cr - dr;
        const float y0r = sumCDr + sumABr, y0i = sumCDi + sumABi;
        const float y2r = sumABr - sumCDr, y2i = sumABi - sumCDi;
        d[f] = y0r; d[f + 1] = y0i;
        d[f + 2 * k] = y2r; d[f + 2 * k + 1] = y2i;
        d[f + k] = diffABr - diffCDi; d[f + k + 1] = diffCDr + diffABi;
        d[f + 3 * k] = diffCDi + diffABr; d[f + 3 * k + 1] = diffABi - diffCDr;
    }
    for (int m = 0; m < k / 2; m++) {
        const int c = 2 * k + m;
        const float ar = d[2 * c + k], ai = d[2 * c + k + 1];
        const float br = d[2 * c], bi = d[2 * c + 1];
        const float cr = d[2 * c + 2 * k], ci = d[2 * c + 2 * k + 1];
        const float dr = d[2 * c + 3 * k], di = d[2 * c + 3 * k + 1];
        const float diffABr = br - ar, diffABi = bi - ai;
        const float sumABr = ar + br, sumABi = ai + bi;
        const float diffCDr = cr - dr, diffCDi = ci - di;
        const float sumCDr = dr + cr, sumCDi = di + ci;
        const float y0r = sumCDr + sumABr, y0i = sumCDi + sumABi;
        const float diagA = diffABr - diffCDi, diagB = diffCDi + diffABr;
        d[2 * c] = y0r; d[2 * c + 1] = y0i;
        d[2 * c + 2 * k] = sumCDi - sumABi; d[2 * c + 2 * k + 1] = sumABr - sumCDr;
        d[2 * c + k] = (diagA - (diffCDr + diffABi)) * cos45;
        d[2 * c + k + 1] = (diagA + (diffCDr + diffABi)) * cos45;
        d[2 * c + 3 * k] = ((diffCDr - diffABi) - diagB) * cos45;
        d[2 * c + 3 * k + 1] = (diagB + (diffCDr - diffABi)) * cos45;
    }
    int q = 0;
    for (int blk = 4 * k; 2 * blk < 2 * N; blk += 4 * k, q += 2) {
        const float w1 = tw[q + 2], w0 = tw[q + 3];
        const float w2 = tw[2 * q + 4], w3 = tw[2 * q + 5];
        const float w4 = fmaRn(-w3, w0 + w0, w2);
        const float w5 = fmaRn(w0 + w0, w2, -w3);
        for (int m = 0; m < k / 2; m++) {
            const int c = blk + m;
            const float ar = d[2 * c + k], ai = d[2 * c + k + 1];
            const float br = d[2 * c], bi = d[2 * c + 1];
            const float cr = d[2 * c + 2 * k], ci = d[2 * c + 2 * k + 1];
            const float dr = d[2 * c + 3 * k], di = d[2 * c + 3 * k + 1];
            const float sumABr = ar + br, sumABi = ai + bi;
            const float sumCDr = dr + cr, sumCDi = di + ci;
            const float diffABr = br - ar, diffABi = bi - ai;
            const float diffCDr = cr - dr, diffCDi = ci - di;
            const float diffSumR = sumABr - sumCDr, diffSumI = sumABi - sumCDi;
            const float y1i = diffCDr + diffABi, y3i = diffABi - diffCDr;
            const float y1r = diffABr - diffCDi, y3r = diffCDi + diffABr;
            const float y0r = sumCDr + sumABr, y0i = sumCDi + sumABi;
            d[2 * c] = y0r; d[2 * c + 1] = y0i;
            const float t24 = diffSumR * w0, t22 = diffSumI * w0;
            const float t25 = y1i * w3, t7 = y1i * w2;
            const float o2i = fmaRn(diffSumI, w1, t24);
            const float o2r = fmaRn(diffSumR, w1, -t22);
            const float t20 = y3i * w5, t16 = y3i * w4;
            const float o1r = fmaRn(y1r, w2, -t25);
            const float o1i = fmaRn(y1r, w3, t7);
            const float o3r = fmaRn(y3r, w4, -t20);
            const float o3i = fmaRn(y3r, w5, t16);
            d[2 * c + 2 * k] = o2r; d[2 * c + 2 * k + 1] = o2i;
            d[2 * c + k] = o1r; d[2 * c + k + 1] = o1i;
            d[2 * c + 3 * k] = o3r; d[2 * c + 3 * k + 1] = o3i;
        }
        const float t2r = tw[2 * q + 6], t2i = tw[2 * q + 7];
        const float twiceW1 = w1 + w1;
        const float negW0 = -w0;
        const float u4 = fmaRn(-t2i, twiceW1, t2r);
        const float u5 = fmaRn(t2r, twiceW1, -t2i);
        for (int m = 0; m < k / 2; m++) {
            const int c = blk + 2 * k + m;
            const float ar = d[2 * c + k], ai = d[2 * c + k + 1];
            const float br = d[2 * c], bi = d[2 * c + 1];
            const float cr = d[2 * c + 2 * k], ci = d[2 * c + 2 * k + 1];
            const float dr = d[2 * c + 3 * k], di = d[2 * c + 3 * k + 1];
            const float sumABr = ar + br, sumABi = ai + bi;
            const float sumCDr = dr + cr, sumCDi = di + ci;
            const float diffABr = br - ar, diffABi = bi - ai;
            const float diffCDr = cr - dr, diffCDi = ci - di;
            const float diffSumR = sumABr - sumCDr, diffSumI = sumABi - sumCDi;
            const float y1r = diffABr - diffCDi, y1i = diffCDr + diffABi;
            const float y3r = diffCDi + diffABr, y3i = diffABi - diffCDr;
            const float y0r = sumCDr + sumABr, y0i = sumCDi + sumABi;
            const float t18 = diffSumI * w1, t19 = diffSumI * w0;
            const float t21 = y1i * t2i, t20 = y1i * t2r;
            const float o2r = fmaRn(diffSumR, negW0, -t18);
            const float o2i = fmaRn(diffSumR, w1, -t19);
            const float t22 = y3i * u5, t7 = y3i * u4;
            const float o1r = fmaRn(y1r, t2r, -t21);
            const float o1i = fmaRn(y1r, t2i, t20);
            d[2 * c] = y0r; d[2 * c + 1] = y0i;
            const float o3i = fmaRn(y3r, u5, t7);
            const float o3r = fmaRn(y3r, u4, -t22);
            d[2 * c + 2 * k] = o2r; d[2 * c + 2 * k + 1] = o2i;
            d[2 * c + k] = o1r; d[2 * c + k + 1] = o1i;
            d[2 * c + 3 * k] = o3r; d[2 * c + 3 * k + 1] = o3i;
        }
    }
}

inline void finalRadix4Inverse(float *d, int k) {
    for (int i = 0; i < k; i += 2) {
        const float ar = d[i + k], ai = d[i + k + 1];
        const float br = d[i + 2 * k], bi = d[i + 2 * k + 1];
        const float cr = d[i + 3 * k], ci = d[i + 3 * k + 1];
        const float dr = d[i], di = d[i + 1];
        const float sumCDr = cr + br, diffCDr = br - cr, sumABr = ar + dr, sumABi = ai + di;
        const float sumCDi = ci + bi, diffADr = dr - ar, diffADi = di - ai, diffBCi = bi - ci;
        const float y0r = sumCDr + sumABr, midR = sumABr - sumCDr;
        const float y0i = sumCDi + sumABi, midI = sumABi - sumCDi;
        d[i] = y0r; d[i + 1] = y0i;
        const float o1r = diffADr - diffBCi, o1i = diffCDr + diffADi;
        d[i + 2 * k] = midR; d[i + 2 * k + 1] = midI;
        const float o3r = diffBCi + diffADr, o3i = diffADi - diffCDr;
        d[i + k] = o1r; d[i + k + 1] = o1i;
        d[i + 3 * k] = o3r; d[i + 3 * k + 1] = o3i;
    }
}
inline void finalRadix2Inverse(float *d, int k) {
    for (int i = 0; i < k; i += 2) {
        const float ar = d[i + k], ai = d[i + k + 1];
        const float br = d[i], bi = d[i + 1];
        const float sumABr = ar + br, sumABi = ai + bi, diffABr = br - ar, diffABi = bi - ai;
        d[i] = sumABr; d[i + 1] = sumABi;
        d[i + k] = diffABr; d[i + k + 1] = diffABi;
    }
}
inline void finalRadix4Forward(float *d, int k) {
    for (int i = 0; i < k; i += 2) {
        const float ar = d[i + k], ai = d[i + k + 1];
        const float br = d[i + 2 * k], bi = d[i + 2 * k + 1];
        const float cr = d[i + 3 * k], ci = d[i + 3 * k + 1];
        const float dr = d[i], di = d[i + 1];
        const float sumAiDi = ai + di, diffAiDi = ai - di, sumBiCi = ci + bi, diffBiCi = bi - ci;
        const float sumArDr = ar + dr, diffArDr = dr - ar, sumBrCr = cr + br, diffBrCr = br - cr;
        const float out0Re = sumBiCi + sumAiDi, out2Im = sumBiCi - sumAiDi;
        const float out0Im = sumBrCr + sumArDr, out2Re = sumArDr - sumBrCr;
        d[i] = out0Im; d[i + 1] = -out0Re;
        const float o1r = diffArDr - diffBiCi, o3r = diffBiCi + diffArDr;
        const float o1i = diffAiDi - diffBrCr, o3i = diffBrCr + diffAiDi;
        d[i + k] = o1r; d[i + k + 1] = o1i;
        d[i + 2 * k] = out2Re; d[i + 2 * k + 1] = out2Im;
        d[i + 3 * k] = o3r; d[i + 3 * k + 1] = o3i;
    }
}
inline void finalRadix2Forward(float *d, int k) {
    for (int i = 0; i < k; i += 2) {
        const float ar = d[i + k], ai = d[i + k + 1];
        const float br = d[i], bi = d[i + 1];
        const float sumABr = ar + br, diffABr = br - ar, sumABi = ai + bi, diffABi = ai - bi;
        d[i] = sumABr; d[i + 1] = -sumABi;
        d[i + k] = diffABr; d[i + k + 1] = diffABi;
    }
}

inline void inverse(float *d, const float *tw, int *scratch, int N) {
    digitReversePlain(d, 2 * N, scratch);
    int k;
    if (2 * N < 9) {
        k = 2;
    } else {
        radix8Stage(d, tw, N);
        k = 8;
        while (4 * k < 2 * N) { radix4Stage(d, tw, N, k); k *= 4; }
    }
    if (2 * N == 4 * k) finalRadix4Inverse(d, k); else finalRadix2Inverse(d, k);
}
inline void forward(float *d, const float *tw, int *scratch, int N) {
    digitReverseConjugate(d, 2 * N, scratch);
    int k;
    if (2 * N < 9) {
        k = 2;
    } else {
        radix8Stage(d, tw, N);
        k = 8;
        while (4 * k < 2 * N) { radix4Stage(d, tw, N, k); k *= 4; }
    }
    if (2 * N == 4 * k) finalRadix4Forward(d, k); else finalRadix2Forward(d, k);
}

}
}
