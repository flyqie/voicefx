#include "voicefx.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct WavData {
    std::vector<float> mono;
    int sampleRate = 0;
    int channels = 0;
};

uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

bool readWav(const char *path, WavData &out, std::string &err) {
    FILE *f = std::fopen(path, "rb");
    if (!f) {
        err = std::string("cannot open ") + path;
        return false;
    }
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz < 44) {
        std::fclose(f);
        err = "file too small";
        return false;
    }
    std::vector<uint8_t> buf((size_t)sz);
    if (std::fread(buf.data(), 1, (size_t)sz, f) != (size_t)sz) {
        std::fclose(f);
        err = "read error";
        return false;
    }
    std::fclose(f);
    if (std::memcmp(buf.data(), "RIFF", 4) != 0 || std::memcmp(buf.data() + 8, "WAVE", 4) != 0) {
        err = "not a RIFF/WAVE file";
        return false;
    }
    int format = 0, channels = 0, rate = 0, bits = 0;
    const uint8_t *data = nullptr;
    uint32_t dataSize = 0;
    size_t pos = 12;
    while (pos + 8 <= buf.size()) {
        const uint8_t *ch = buf.data() + pos;
        uint32_t csz = rd32(ch + 4);
        if (std::memcmp(ch, "fmt ", 4) == 0 && csz >= 16 && pos + 8 + 16 <= buf.size()) {
            const uint8_t *p = ch + 8;
            format = rd16(p);
            channels = rd16(p + 2);
            rate = (int)rd32(p + 4);
            bits = rd16(p + 14);
            if (format == 0xFFFE && csz >= 40 && pos + 8 + 40 <= buf.size()) {
                format = rd16(p + 24);
            }
        } else if (std::memcmp(ch, "data", 4) == 0) {
            data = ch + 8;
            dataSize = csz;
            if (pos + 8 + (size_t)dataSize > buf.size()) dataSize = (uint32_t)(buf.size() - pos - 8);
        }
        pos += 8 + (size_t)csz + (csz & 1);
    }
    if (!data || channels <= 0 || rate <= 0) {
        err = "missing fmt/data chunk";
        return false;
    }
    int bytesPer = bits / 8;
    if (bytesPer <= 0) {
        err = "bad bit depth";
        return false;
    }
    const size_t frames = dataSize / ((size_t)bytesPer * (size_t)channels);
    out.sampleRate = rate;
    out.channels = channels;
    out.mono.assign(frames, 0.0f);
    for (size_t i = 0; i < frames; ++i) {
        float acc = 0.0f;
        for (int c = 0; c < channels; ++c) {
            const uint8_t *p = data + (i * (size_t)channels + (size_t)c) * (size_t)bytesPer;
            float v = 0.0f;
            if (format == 3) {
                if (bits == 32) {
                    uint32_t u = rd32(p);
                    std::memcpy(&v, &u, 4);
                } else if (bits == 64) {
                    double d;
                    std::memcpy(&d, p, 8);
                    v = (float)d;
                }
            } else {
                if (bits == 16) {
                    int16_t s = (int16_t)rd16(p);
                    v = (float)s / 32768.0f;
                } else if (bits == 24) {
                    int32_t s = (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16));
                    if (s & 0x800000) s |= ~0xFFFFFF;
                    v = (float)s / 8388608.0f;
                } else if (bits == 32) {
                    int32_t s = (int32_t)rd32(p);
                    v = (float)((double)s / 2147483648.0);
                } else if (bits == 8) {
                    v = ((float)p[0] - 128.0f) / 128.0f;
                }
            }
            acc += v;
        }
        out.mono[i] = acc / (float)channels;
    }
    return true;
}

void wr16(std::vector<uint8_t> &b, uint16_t v) {
    b.push_back((uint8_t)(v & 0xFF));
    b.push_back((uint8_t)(v >> 8));
}
void wr32(std::vector<uint8_t> &b, uint32_t v) {
    b.push_back((uint8_t)(v & 0xFF));
    b.push_back((uint8_t)((v >> 8) & 0xFF));
    b.push_back((uint8_t)((v >> 16) & 0xFF));
    b.push_back((uint8_t)((v >> 24) & 0xFF));
}

bool writeWav(const char *path, const float *pcm, int frames, int sampleRate, bool pcm16) {
    const int bits = pcm16 ? 16 : 32;
    const int bytesPer = bits / 8;
    const uint32_t dataBytes = (uint32_t)frames * (uint32_t)bytesPer;
    std::vector<uint8_t> h;
    h.insert(h.end(), {'R', 'I', 'F', 'F'});
    wr32(h, 36 + dataBytes);
    h.insert(h.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    wr32(h, 16);
    wr16(h, pcm16 ? 1 : 3);
    wr16(h, 1);
    wr32(h, (uint32_t)sampleRate);
    wr32(h, (uint32_t)sampleRate * (uint32_t)bytesPer);
    wr16(h, (uint16_t)bytesPer);
    wr16(h, (uint16_t)bits);
    h.insert(h.end(), {'d', 'a', 't', 'a'});
    wr32(h, dataBytes);
    FILE *f = std::fopen(path, "wb");
    if (!f) return false;
    std::fwrite(h.data(), 1, h.size(), f);
    if (pcm16) {
        std::vector<int16_t> s((size_t)frames);
        for (int i = 0; i < frames; ++i) {
            float v = pcm[i];
            if (v > 1.0f) v = 1.0f;
            if (v < -1.0f) v = -1.0f;
            s[(size_t)i] = (int16_t)std::lrint(v * 32767.0f);
        }
        std::fwrite(s.data(), sizeof(int16_t), (size_t)frames, f);
    } else {
        std::fwrite(pcm, sizeof(float), (size_t)frames, f);
    }
    std::fclose(f);
    return true;
}

void usage() {
    std::printf(
        "voicefx_cli %s - offline audio effect renderer\n"
        "usage:\n"
        "  voicefx_cli --list\n"
        "  voicefx_cli --in <in.wav> --out <out.wav> --effect <id> [options]\n"
        "options:\n"
        "  --sr <hz>         output sample rate (default 22050)\n"
        "  --block <frames>  processing block size (default 1024)\n"
        "  --bgm <wav>       background music input (mono, own rate); default: built-in track\n"
        "  --no-bgm          disable background music for music effects\n"
        "  --ir <wav>        impulse response for 1039/1040/1045\n"
        "  --pcm16           write 16-bit PCM WAV instead of 32-bit float\n"
        "  --no-pad          do not append tail-silence padding\n",
        VOICEFX_VERSION_STRING);
}

}

int main(int argc, char **argv) {
    std::string inPath, outPath, bgmPath, irPath;
    int effect = -1;
    int sr = 22050;
    int block = 1024;
    bool pcm16 = false, noPad = false, noBgm = false, list = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char *name) -> std::string {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", name);
                std::exit(2);
            }
            return argv[++i];
        };
        if (a == "--in") inPath = next("--in");
        else if (a == "--out") outPath = next("--out");
        else if (a == "--effect") effect = std::atoi(next("--effect").c_str());
        else if (a == "--sr") sr = std::atoi(next("--sr").c_str());
        else if (a == "--block") block = std::atoi(next("--block").c_str());
        else if (a == "--bgm") bgmPath = next("--bgm");
        else if (a == "--ir") irPath = next("--ir");
        else if (a == "--pcm16") pcm16 = true;
        else if (a == "--no-pad") noPad = true;
        else if (a == "--no-bgm") noBgm = true;
        else if (a == "--list") list = true;
        else if (a == "--help" || a == "-h") { usage(); return 0; }
        else {
            std::fprintf(stderr, "unknown option: %s\n", a.c_str());
            usage();
            return 2;
        }
    }

    if (list) {
        const int n = voicefx_effect_count();
        for (int i = 0; i < n; ++i) {
            int id = voicefx_effect_id_at(i);
            const char *bgm = voicefx_effect_bgm(id);
            std::printf("%7d  %-28s ch=%d pad=%ds%s%s\n", id, voicefx_effect_name(id),
                        voicefx_effect_channels(id), voicefx_effect_pad_seconds(id),
                        voicefx_effect_is_reverse(id) ? " reverse" : "",
                        bgm ? (" bgm=" + std::string(bgm)).c_str() : "");
        }
        return 0;
    }

    if (inPath.empty() || outPath.empty() || effect < 0) {
        usage();
        return 2;
    }

    WavData in;
    std::string err;
    if (!readWav(inPath.c_str(), in, err)) {
        std::fprintf(stderr, "input: %s\n", err.c_str());
        return 1;
    }
    std::vector<float> src = in.mono;

    const int pad = noPad ? 0 : voicefx_effect_pad_seconds(effect);
    if (pad > 0) src.resize(src.size() + (size_t)pad * (size_t)in.sampleRate, 0.0f);

    if (!irPath.empty()) {
        WavData ir;
        if (!readWav(irPath.c_str(), ir, err)) {
            std::fprintf(stderr, "ir: %s\n", err.c_str());
            return 1;
        }
        voicefx_set_ir(ir.mono.data(), (int)ir.mono.size(), ir.sampleRate);
    }

    voicefx_ctx *ctx = voicefx_create(sr, block);
    if (!ctx) {
        std::fprintf(stderr, "voicefx_create failed\n");
        return 1;
    }

    if (noBgm) {
        voicefx_set_bgm(ctx, nullptr, 0, 0);
    } else if (!bgmPath.empty()) {
        WavData bgm;
        if (!readWav(bgmPath.c_str(), bgm, err)) {
            std::fprintf(stderr, "bgm: %s\n", err.c_str());
            voicefx_destroy(ctx);
            return 1;
        }
        voicefx_set_bgm(ctx, bgm.mono.data(), (int)bgm.mono.size(), bgm.sampleRate);
    }

    int rc = voicefx_set_effect(ctx, effect, in.sampleRate);
    if (rc != VOICEFX_OK) {
        std::fprintf(stderr, "voicefx_set_effect(%d) failed: %d (%s)\n", effect, rc, voicefx_effect_name(effect));
        voicefx_destroy(ctx);
        return 1;
    }

    float *out = nullptr;
    int outFrames = 0;
    rc = voicefx_render(ctx, src.data(), (int)src.size(), &out, &outFrames);
    if (rc != VOICEFX_OK) {
        std::fprintf(stderr, "voicefx_render failed: %d\n", rc);
        voicefx_destroy(ctx);
        return 1;
    }

    if (!writeWav(outPath.c_str(), out, outFrames, sr, pcm16)) {
        std::fprintf(stderr, "cannot write %s\n", outPath.c_str());
        voicefx_free(out);
        voicefx_destroy(ctx);
        return 1;
    }

    std::printf("effect %d (%s): in %d frames @%d Hz, pad %ds, out %d frames @%d Hz, block %d\n",
                effect, voicefx_effect_name(effect), (int)in.mono.size(), in.sampleRate, pad,
                outFrames, sr, block);

    voicefx_free(out);
    voicefx_destroy(ctx);
    return 0;
}
