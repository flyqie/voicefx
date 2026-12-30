#include "voicefx_internal.h"

#include <cstdint>
#include <cstring>

#include "bgm_resources.h"

namespace voicefx {

const int16_t *builtinBgmPcm(int effectId, int *frames, int *sampleRate) {
    const MusicScore *score = findMusicScore(effectId);
    if (!score || !score->track) return nullptr;
    for (int i = 0; i < resources::kBuiltinTrackCount; ++i) {
        const resources::BuiltinTrackData &track = resources::kBuiltinTracks[i];
        if (std::strcmp(track.name, score->track) == 0) {
            if (frames) *frames = track.frames;
            if (sampleRate) *sampleRate = track.sampleRate;
            return track.pcm;
        }
    }
    return nullptr;
}

}
