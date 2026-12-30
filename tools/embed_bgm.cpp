#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct Track {
    std::string name;
    int sampleRate = 0;
    std::vector<int16_t> pcm;
};

static bool readPcm(const char *path, std::vector<int16_t> &out) {
    FILE *f = std::fopen(path, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (size <= 0 || (size & 1) != 0) {
        std::fclose(f);
        return false;
    }
    std::vector<uint8_t> bytes((size_t)size);
    const bool ok = std::fread(bytes.data(), 1, (size_t)size, f) == (size_t)size;
    std::fclose(f);
    if (!ok) return false;
    out.resize((size_t)size / 2);
    for (size_t i = 0; i < out.size(); ++i) {
        const uint16_t v = (uint16_t)(bytes[2 * i] | ((uint16_t)bytes[2 * i + 1] << 8));
        out[i] = (int16_t)v;
    }
    return true;
}

static std::string symbolOf(const std::string &name) {
    std::string s = "k";
    bool upper = true;
    for (char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            if (upper && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            s.push_back(c);
            upper = false;
        } else {
            upper = true;
        }
    }
    s += "Pcm";
    return s;
}

int main(int argc, char **argv) {
    if (argc < 5 || ((argc - 2) % 3) != 0) {
        std::fprintf(stderr, "usage: embed_bgm <out.cpp> <name> <sample_rate> <pcm> ...\n");
        return 2;
    }
    std::vector<Track> tracks;
    for (int i = 2; i + 2 < argc; i += 3) {
        Track t;
        t.name = argv[i];
        t.sampleRate = std::atoi(argv[i + 1]);
        if (t.sampleRate <= 0 || !readPcm(argv[i + 2], t.pcm)) {
            std::fprintf(stderr, "embed_bgm: cannot read %s\n", argv[i + 2]);
            return 1;
        }
        tracks.push_back(std::move(t));
    }
    FILE *o = std::fopen(argv[1], "wb");
    if (!o) {
        std::fprintf(stderr, "embed_bgm: cannot write %s\n", argv[1]);
        return 1;
    }
    std::fprintf(o, "#include \"bgm_resources.h\"\n\nnamespace voicefx {\nnamespace resources {\n\n");
    for (const Track &t : tracks) {
        const std::string sym = symbolOf(t.name);
        std::fprintf(o, "static const int16_t %s[] = {\n", sym.c_str());
        for (size_t i = 0; i < t.pcm.size(); ++i) {
            std::fprintf(o, "%d,", (int)t.pcm[i]);
            if ((i & 15) == 15) std::fputc('\n', o);
        }
        std::fprintf(o, "\n};\n\n");
    }
    std::fprintf(o, "extern const BuiltinTrackData kBuiltinTracks[] = {\n");
    for (const Track &t : tracks) {
        std::fprintf(o, "    {\"%s\", %s, %d, %d},\n", t.name.c_str(), symbolOf(t.name).c_str(),
                     (int)t.pcm.size(), t.sampleRate);
    }
    std::fprintf(o, "};\n");
    std::fprintf(o, "extern const int kBuiltinTrackCount = %d;\n\n}\n}\n", (int)tracks.size());
    std::fclose(o);
    return 0;
}
