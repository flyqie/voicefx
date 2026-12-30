#pragma once

#include <cmath>

namespace voicefx {

inline float fmaRn(float x, float y, float z) {
    const double p = (double)x * (double)y;
    const double zd = (double)z;
    const double s = p + zd;
    float r = (float)s;
    if (!(s - s == 0.0)) return r;
    const double bb = s - p;
    const double e = (p - (s - bb)) + (zd - bb);
    if (e == 0.0) return r;
    if (std::isinf(r)) {
        const double t = std::ldexp(1.0, 128) - std::ldexp(1.0, 103);
        if (std::fabs(s) == t) {
            if ((e < 0.0) == (s > 0.0)) return std::copysign(3.4028234663852886e38f, (float)s);
            return (float)s;
        }
        return r;
    }
    const double d = s - (double)r;
    const double ar = (r < 0.0f) ? -(double)r : (double)r;
    const double next = (double)std::nextafter((float)ar, INFINITY);
    const double halfUlp = (next - ar) * 0.5;
    if (d == halfUlp || d == -halfUlp) {
        if ((e > 0.0) == (d > 0.0))
            r = std::nextafter(r, (d > 0.0) ? INFINITY : -INFINITY);
    }
    return r;
}

}
