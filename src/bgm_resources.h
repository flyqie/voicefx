#pragma once

#include <cstdint>

namespace voicefx {
namespace resources {

struct BuiltinTrackData {
    const char *name;
    const int16_t *pcm;
    int frames;
    int sampleRate;
};

extern const BuiltinTrackData kBuiltinTracks[];
extern const int kBuiltinTrackCount;

}
}
