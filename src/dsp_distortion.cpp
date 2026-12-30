#include "dsp.h"
#include "fma.h"

#include <cmath>

namespace voicefx {

class DistortionDsp : public Dsp {
public:
    explicit DistortionDsp(int) {}

    void setFloat(int index, float value) override {
        if (index == 0) target_ = value;
    }

    void process(float *buf, int n) override {
        if (applied_ != target_) applied_ = target_;
        const float d = applied_;
        float k;
        if (!(d >= 1.0f)) k = (d + d) / (1.0f - d);
        else k = 19994.681640625f;
        const float k1 = k + 1.0f;
        for (int i = 0; i < n; ++i) {
            const float x = buf[i];
            buf[i] = (x * k1) / fmaRn(std::fabs(x), k, 1.0f);
        }
    }

private:
    float applied_ = 0.0f;
    float target_ = 0.5f;
};

std::unique_ptr<Dsp> makeDistortion(int sampleRate) {
    return std::unique_ptr<Dsp>(new DistortionDsp(sampleRate));
}

}
