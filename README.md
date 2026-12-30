# voicefx

Mono audio effect library delivered as a static or shared library with a C API. It ships 63 ready-to-use effects and 9 backing tracks covering voice transformation, reverb, echo, distortion, vocoder and music effects. Input is 32-bit float PCM; rendering is offline.

- C ABI (C99 and later), callable from C/C++, C#, Java/JNI, Python and other hosts
- Depends only on the C++17 standard library; no third-party dependencies
- Built-in default convolution reverb impulse response and all music backing tracks; every effect works without external resources
- One-shot processing and streaming context APIs
- Supports Windows, Linux, Android and WebAssembly

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix <install-dir>
```

The library is static by default. Build it as a shared library with:

```bash
cmake -S . -B build-shared -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON
cmake --build build-shared
```

| Artifact | Description |
| --- | --- |
| `libvoicefx.a` (MSVC: `voicefx.lib`) | Static library (default) |
| `libvoicefx.so` / `libvoicefx.dylib` / `voicefx.dll` (MinGW: `libvoicefx.dll`) (`-DBUILD_SHARED_LIBS=ON`) | Shared library |
| `include/voicefx.h` | Public header |
| `voicefx_cli` | Command-line WAV renderer |
| `voicefx_quick_start`, `voicefx_streaming` | API examples |
| `test_voicefx` | Full-effect self-test |

Examples are built by default. Disable them with `-DVOICEFX_BUILD_EXAMPLES=OFF`.

Platform-specific build instructions (Android NDK, Emscripten/WebAssembly) are in [docs/platforms.md](docs/platforms.md).

## Quick start

```c
#include "voicefx.h"

float *out = NULL;
int outFrames = 0;
int rc = voicefx_process(1003, pcm, frames, 22050, NULL, &out, &outFrames);
if (rc == VOICEFX_OK) {
    /* out: outFrames mono float samples; release with voicefx_free(out) */
}
```

`voicefx_process()` creates the context, processes the audio and releases resources in a single call. Pass `voicefx_options` to control the output sample rate, block size, tail padding, backing track or convolution reverb IR; use `voicefx_create()` / `voicefx_render()` to reuse a context or drive rendering block by block.

Example sources:

- [examples/quick_start.c](examples/quick_start.c)
- [examples/streaming.c](examples/streaming.c)
- [examples/wasm_demo.js](examples/wasm_demo.js): WebAssembly / Node.js example
- [examples/web/index.html](examples/web/index.html): WebAssembly browser example

## Documentation

- [docs/sdk.md](docs/sdk.md): API reference, parameters, return codes and integration
- [docs/effects.md](docs/effects.md): effect IDs, channel counts, tail lengths and descriptions
- [docs/platforms.md](docs/platforms.md): build and usage on Windows / Linux / Android / WebAssembly

## Command-line tool

```text
voicefx_cli --list
voicefx_cli --in input.wav --out output.wav --effect 1003 --sr 22050
```

Supports `--block`, `--bgm`, `--no-bgm`, `--ir`, `--pcm16` and `--no-pad`. See [docs/sdk.md](docs/sdk.md#11-command-line-tool).

## Bundled resources

- The default convolution reverb impulse response and 9 backing tracks (`track_01`–`track_09`) are compiled into the library; no extra files need to be distributed.
- Music effects 2001–2009 use a built-in backing track by default. Replace it via `voicefx_set_bgm()` / `voicefx_options.bgm_*`, or disable it via `voicefx_options.no_bgm` or CLI `--no-bgm`.
- Supply a custom IR via `voicefx_set_ir()` or `voicefx_options.ir_*`; `voicefx_reset_ir()` restores the built-in default.
