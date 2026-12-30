#pragma once

#include <cmath>
#include <vector>

namespace voicefx {

class Fft {
public:
    Fft() = default;
    explicit Fft(int n) { init(n); }

    void init(int n) {
        n_ = n;
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        bitrev_.assign(n, 0);
        for (int i = 0; i < n; ++i) {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            bitrev_[i] = r;
        }
        twRe_.assign(n / 2, 1.0f);
        twIm_.assign(n / 2, 0.0f);
        for (int k = 0; k < n / 2; ++k) {
            double a = -2.0 * 3.14159265358979323846 * (double)k / (double)n;
            twRe_[k] = (float)std::cos(a);
            twIm_[k] = (float)std::sin(a);
        }
    }

    int size() const { return n_; }

        void forward(const float *in, float *out) const { transform(in, out, false); }
    void inverse(const float *in, float *out) const { transform(in, out, true); }

private:
    void transform(const float *in, float *out, bool inv) const {
        const int n = n_;
        for (int i = 0; i < n; ++i) {
            const int j = bitrev_[i];
            out[2 * j] = in[2 * i];
            out[2 * j + 1] = in[2 * i + 1];
        }
        const float sign = inv ? -1.0f : 1.0f;
        for (int len = 2; len <= n; len <<= 1) {
            const int half = len >> 1;
            const int step = n / len;
            for (int i = 0; i < n; i += len) {
                for (int k = 0; k < half; ++k) {
                    const float wr = twRe_[k * step];
                    const float wi = sign * twIm_[k * step];
                    const int a = i + k;
                    const int b = a + half;
                    const float br = out[2 * b], bi = out[2 * b + 1];
                    const float tr = br * wr - bi * wi;
                    const float ti = br * wi + bi * wr;
                    const float ar = out[2 * a], ai = out[2 * a + 1];
                    out[2 * a] = ar + tr;
                    out[2 * a + 1] = ai + ti;
                    out[2 * b] = ar - tr;
                    out[2 * b + 1] = ai - ti;
                }
            }
        }
    }

    int n_ = 0;
    std::vector<int> bitrev_;
    std::vector<float> twRe_, twIm_;
};

}
