# voicefx SDK Guide

## 1. Overview

voicefx is a mono audio effect library exposing a pure C interface (`include/voicefx.h`). It is implemented in C++17 and delivered as a static or shared library.

There are two usage modes:

| Mode | Use case | Entry points |
| --- | --- | --- |
| One-shot processing | Apply one effect to a PCM buffer without managing a context | `voicefx_process()` |
| Streaming processing | Reuse a context, control block scheduling, switch effects or render repeatedly | `voicefx_create()` / `voicefx_render()` |

In both modes the library allocates the output buffer. Release it with `voicefx_free()`.

## 2. Integration

Build and install:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix <install-dir>
```

The library is static by default. Pass `-DBUILD_SHARED_LIBS=ON` to build and install the shared library instead.

The install contains `include/voicefx.h` and:
- Static build: `lib/libvoicefx.a` (MSVC: `lib/voicefx.lib`)
- Shared build: `lib/libvoicefx.so*`, `lib/libvoicefx.dylib`, `bin/voicefx.dll` or `bin/libvoicefx.dll` on MinGW (import library in `lib/`)

Link the library from a CMake project:

```cmake
add_subdirectory(voicefx)
target_link_libraries(my_app PRIVATE voicefx)
```

Manual linking outside CMake:

```bash
gcc app.c -Iinclude libvoicefx.a -lstdc++ -lm -o app      # static, MinGW / Linux
gcc app.c -Iinclude -L<lib-dir> -lvoicefx -lstdc++ -lm -o app   # shared, MinGW / Linux
cl app.c voicefx.lib                                       # MSVC
```

When linking against the Windows DLL outside CMake, define `VOICEFX_SHARED` while compiling so the header uses `dllimport`; the CMake target sets this automatically.

The library depends only on the C++17 standard library and supports Windows, Linux and macOS.

## 3. Data conventions

| Item | Convention |
| --- | --- |
| Channels | Mono |
| Sample format | 32-bit float; 0 dBFS = 1.0 |
| Input sample rate | Any positive integer, supplied by the caller |
| Output sample rate | Same as input by default; can be set independently |
| Block size | 1024 frames by default |
| Output length | Always a multiple of `block_size`, including a final flush block |
| Amplitude handling | No additional limiting; output may exceed [-1, 1] and should be handled by the caller if needed |

## 4. One-shot API

```c
int voicefx_process(int effect_id, const float *in, int in_frames, int in_sample_rate,
                const voicefx_options *options, float **out, int *out_frames);
```

`voicefx_options` fields:

| Field | Description |
| --- | --- |
| `out_sample_rate` | Output sample rate; 0 means same as input |
| `block_size` | Processing block size; 0 means 1024 |
| `no_pad` | 0: append tail silence per the effect list; non-zero: do not append |
| `no_bgm` | 0: music effects use the built-in backing track; non-zero: disable it (only applies when `bgm_pcm` is not supplied) |
| `bgm_pcm` / `bgm_frames` / `bgm_sample_rate` | Custom backing track, mono float PCM; when empty or zero, music effects use the built-in track |
| `ir_pcm` / `ir_frames` / `ir_sample_rate` | Convolution reverb impulse response; uses the built-in default IR when NULL or not needed |

Notes:

- `options` may be `NULL` to use all defaults: output rate equals input rate, block size 1024, tail appended, built-in backing track and default IR.
- The function creates the context, renders and destroys it internally; no state is retained.
- Every call resets the convolution reverb IR from `options`: a valid custom IR is applied when supplied, otherwise the built-in default is restored, independent of any earlier `voicefx_set_ir()` call.
- On failure, `*out` is `NULL` and `*out_frames` is 0.

Example:

```c
float *out = NULL;
int outFrames = 0;
int rc = voicefx_process(1003, pcm, frames, 22050, NULL, &out, &outFrames);
if (rc != VOICEFX_OK) {
    fprintf(stderr, "%s\n", voicefx_error_string(rc));
} else {
    /* out holds outFrames mono float samples */
    voicefx_free(out);
}
```

See `examples/quick_start.c` for the full program.

## 5. Streaming API

Call sequence:

```c
voicefx_ctx *ctx = voicefx_create(out_sample_rate, block_size);

voicefx_set_ir(irPcm, irFrames, irRate);        /* optional, process-wide */
voicefx_set_bgm(ctx, bgmPcm, bgmFrames, bgmRate); /* optional; built-in track is used otherwise */

voicefx_set_effect(ctx, effect_id, in_sample_rate);

float *out = NULL;
int outFrames = 0;
voicefx_render(ctx, input, inputFrames, &out, &outFrames);
voicefx_free(out);

voicefx_destroy(ctx);
```

Rules:

- Call `voicefx_set_bgm()` before `voicefx_set_effect()`. Music effects adapt their chain based on whether a backing track is present; the track is retained across later `voicefx_set_effect()` calls.
- When no custom backing track is set, music effects load their corresponding built-in track in `voicefx_set_effect()`. Switching to another music effect loads its built-in track automatically.
- Passing `frames = 0` or `pcm = NULL` clears the backing track and disables automatic built-in loading until `voicefx_set_bgm()` is called again.
- Pad the input with zeros at the end according to `voicefx_effect_pad_seconds(effect_id)` to preserve reverb and echo tails.
- Each `voicefx_render()` call starts playback from the beginning of its input (effect 1008 plays in reverse from the end), advances block by block, outputs a multiple of `block_size` frames and renders one extra flush block after playback ends, so the output is usually slightly longer than the input.
- DSP state (delay lines, reverb, filter state and so on) carries over between `voicefx_render()` calls. For a clean initial state, call `voicefx_set_effect()` again or create a new context.
- `voicefx_set_effect()` rebuilds the effect chain and clears all DSP state, so effects can be switched on the same context.
- `voicefx_effect_pad_seconds()` is a recommended padding length; it does not affect internal processing.

See `examples/streaming.c` for the full program.

## 6. Effect information

```c
int voicefx_effect_count(void);
int voicefx_effect_id_at(int index);
int voicefx_effect_info_at(int index, voicefx_effect_info *info);
const char *voicefx_effect_name(int effect_id);
int voicefx_effect_channels(int effect_id);
int voicefx_effect_pad_seconds(int effect_id);
int voicefx_effect_is_reverse(int effect_id);
int voicefx_effect_is_music(int effect_id);
const char *voicefx_effect_bgm(int effect_id);
```

`voicefx_effect_info` fields:

| Field | Description |
| --- | --- |
| `id` | Effect ID |
| `name` | Effect identifier |
| `channels` | Internal mix channel count |
| `pad_seconds` | Recommended tail silence (seconds) |
| `is_reverse` | Whether the effect plays in reverse |
| `is_music` | Whether this is a music effect |
| `bgm` | Backing track identifier for music effects; `NULL` otherwise |

See [effects.md](effects.md) for the full effect list.

## 7. Resources and built-in data

The following resources are compiled into the library, so all effects work out of the box:

| Resource | Description |
| --- | --- |
| Default convolution reverb IR | 44.1 kHz mono impulse response used by effects 1039, 1040 and 1045 |
| Built-in backing tracks `track_01`–`track_09` | Mono PCM backing tracks for the 9 music effects, loaded automatically with the effect |

## 8. Convolution reverb IR

Effects 1039, 1040 and 1045 use convolution reverb. A default impulse response (44.1 kHz, mono) is built in. Related functions:

| Function | Behavior |
| --- | --- |
| `voicefx_set_ir(pcm, frames, sample_rate)` | Set a custom mono float PCM IR; resampled to the output sample rate internally |
| `voicefx_set_ir(NULL, 0, 0)` | Clear the IR; convolution wet output is silent |
| `voicefx_reset_ir()` | Restore the built-in default IR |

The IR is a process-wide global setting, not bound to a context. It applies to all existing and future convolution reverb instances and is prepared again on the next processing call.

## 9. Return codes

| Constant | Value | Meaning |
| --- | ---: | --- |
| `VOICEFX_OK` | 0 | Success |
| `VOICEFX_ERR_INVALID_ARG` | -101 | Invalid parameter (NULL pointer, negative length, non-positive sample rate, etc.) |
| `VOICEFX_ERR_NO_MEMORY` | -102 | Memory allocation failure |
| `VOICEFX_ERR_NOT_SUPPORTED` | -103 | Unknown effect ID |

`voicefx_error_string(code)` returns the corresponding English error description.

## 10. Threading and concurrency

- `voicefx_ctx` is not thread-safe; the same context must not be used concurrently from multiple threads.
- Separate contexts can be processed in parallel on different threads.
- The IR is process-wide shared state: `voicefx_set_ir()`, `voicefx_reset_ir()` and `voicefx_process()` all modify it. In multithreaded programs, set the IR once during initialization; do not call `voicefx_process()` or `voicefx_set_ir()` while other threads are streaming with a custom IR.

## 11. Command-line tool

`voicefx_cli` processes WAV files offline:

```text
voicefx_cli --list
voicefx_cli --in <in.wav> --out <out.wav> --effect <id> [options]

  --sr <hz>         Output sample rate, default 22050
  --block <frames>  Processing block size, default 1024
  --bgm <wav>       Custom backing track WAV; music effects use the built-in track by default
  --no-bgm          Disable the built-in backing track for music effects
  --ir <wav>        Impulse response WAV for effects 1039/1040/1045
  --pcm16           Output 16-bit PCM WAV (default: 32-bit float)
  --no-pad          Do not append tail silence
```

Input WAV supports PCM 8/16/24/32-bit, float32/64 and WAVE_FORMAT_EXTENSIBLE; multichannel input is mixed down to mono automatically.

## 12. Version

`voicefx_version()` returns the build version, also exposed as `VOICEFX_VERSION_STRING` in `voicefx_version.h`. CI builds use the 7-character Git commit hash; release builds use the release tag with any leading `v` removed (for example, tag `v1.2.3` gives version `1.2.3`).
