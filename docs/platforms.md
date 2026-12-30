# Platform Builds

voicefx uses a single CMake project and exposes the same C API on every platform.

| Platform | Toolchain | Artifacts |
| --- | --- | --- |
| Windows | MinGW-w64 or MSVC (Windows 7 SP1+ x64 release builds) | `libvoicefx.a` / `voicefx.lib`, `voicefx.dll` / `libvoicefx.dll` and executables |
| Linux | GCC or Clang (glibc 2.17+ release builds) | `libvoicefx.a`, `libvoicefx.so` and executables |
| Android | Android NDK r23c (API 16+; 64-bit ABIs require API 21), `arm64-v8a` / `armeabi-v7a` / `x86_64` | `libvoicefx.a` or `libvoicefx.so` |
| WebAssembly | Emscripten | `libvoicefx.a`, `voicefx.js` + `voicefx.wasm` |

The library is static by default. Configure with `-DBUILD_SHARED_LIBS=ON` to build the shared library instead. On Windows the DLL is copied next to the built executables, and installation places it in `bin/`. WebAssembly builds are always static.

## Cross-compilation notes

Cross-compiling requires a host executable, `voicefx_embed_bgm`, to generate the built-in backing track data at configure time. CMake builds it automatically under `<build>/host-tools` with the host compiler (one of `g++`, `clang++` or `c++` must be on `PATH`); no manual setup is needed.

To use a prebuilt tool, build it separately and pass its path:

```bash
cmake -S . -B host-build -DVOICEFX_BUILD_GENERATOR_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build host-build
cmake -S . -B build-target ... -DVOICEFX_EMBED_BGM_TOOL=/path/to/voicefx_embed_bgm
```

Floating-point options: `/fp:precise` for MSVC and `-ffp-contract=off` for GCC, Clang and Emscripten, keeping arithmetic behavior consistent across platforms. Math library implementations (`sin`/`cos`/`atan2`, etc.) may differ in the last bit between platforms, so bit-identical rendering is not guaranteed.

## Windows

MinGW-w64 (MSYS2):

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Visual Studio (x64; use the generator matching the installed version):

```bat
cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64
cmake --build build-msvc --config Release
ctest --test-dir build-msvc -C Release --output-on-failure
```

Use the generator name for your Visual Studio version. The MSVC library is `build-msvc/Release/voicefx.lib`.

Release packages are built with `-DVOICEFX_STATIC_RUNTIME=ON`, which links the MSVC runtime statically. The DLL and tools have no Visual C++ Redistributable dependency and support 64-bit Windows 7 SP1 or later. When linking the static library from such a build, use the matching static runtime (`/MT`).

## Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
cmake --install build --prefix <install-dir>
```

Requirements: CMake 3.16 or later and a C++17-capable GCC or Clang. No other system libraries are required.

Release packages are built in a glibc 2.17 environment (CentOS 7 / manylinux2014) with `-DVOICEFX_STATIC_RUNTIME=ON`, which links the C++ runtime statically. The shared library and tools therefore run on glibc 2.17 or later, including CentOS 7 / RHEL 7 and Ubuntu 14.04 or later.

## Android

Android NDK r23c is used for release builds. The minimum API level is 16 (Android 4.1) for `armeabi-v7a`; `arm64-v8a` and `x86_64` require API 21 (Android 5.0) by platform. Newer NDK releases raise their minimum supported API level, so use r23c when API 16 compatibility is required. The examples below use `$ANDROID_NDK` for the NDK root directory:

```bash
cmake -S . -B build-android-armv7 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-16 \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-android-armv7
```

`ANDROID_ABI` can be `arm64-v8a`, `armeabi-v7a`, `x86_64` or `x86`. Use a separate build directory for each ABI.

The artifact is `libvoicefx.a`, or `libvoicefx.so` with `-DBUILD_SHARED_LIBS=ON`. To integrate it into an application project, link the library and include `include/voicefx.h`. The `voicefx_*` symbols are exported; no JNI glue layer is required, and the host app calls them through JNI directly.

Android builds also produce the test and example executables by default. They can be ignored when only integrating the library, or examples can be disabled with `-DVOICEFX_BUILD_EXAMPLES=OFF`.

## WebAssembly

Set up an Emscripten environment (`emcc` on `PATH`), for example via `<emsdk>/emsdk_env.sh`, or pass the toolchain file directly:

```bash
cmake -S . -B build-wasm -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=<emsdk>/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-wasm
```

Artifacts:

| File | Description |
| --- | --- |
| `build-wasm/libvoicefx.a` | wasm static library, linkable from an Emscripten project |
| `build-wasm/voicefx.js` | ES/CommonJS loader exporting the factory function `createVoicefx` |
| `build-wasm/voicefx.wasm` | Module binary |
| `build-wasm/test_voicefx.js` | Full-effect self-test (runs under Node) |

Run the self-test and demo:

```bash
node build-wasm/test_voicefx.js
node examples/wasm_demo.js build-wasm/voicefx.js
```

### Calling from JavaScript

The module exports every `voicefx_*` C function plus `malloc` / `free`, called through `ccall` / `cwrap`:

```js
const createVoicefx = require('./voicefx.js');
const mod = await createVoicefx();

const count = mod.ccall('voicefx_effect_count', 'number', [], []);

const rate = 22050;
const frames = rate * 2;
const inPtr = mod._malloc(frames * 4);
const outPtrPtr = mod._malloc(4);
const outFramesPtr = mod._malloc(4);

for (let i = 0; i < frames; i++) {
  mod.HEAPF32[(inPtr >> 2) + i] = 0.4 * Math.sin(2 * Math.PI * 220 * i / rate);
}

const rc = mod.ccall('voicefx_process', 'number',
  ['number', 'number', 'number', 'number', 'number', 'number', 'number'],
  [1003, inPtr, frames, rate, 0, outPtrPtr, outFramesPtr]);

const outFrames = mod.HEAP32[outFramesPtr >> 2];
const outPtr = mod.HEAP32[outPtrPtr >> 2];
// outPtr points to outFrames float samples; use mod.HEAPF32 as the float view

if (outPtr) mod.ccall('voicefx_free', null, ['number'], [outPtr]);
mod._free(outFramesPtr);
mod._free(outPtrPtr);
mod._free(inPtr);
```

Notes:

- Memory growth is enabled (`ALLOW_MEMORY_GROWTH=1`). Views such as `HEAPF32` may become stale after `_malloc` or any `voicefx_*` call; read them from `mod` again.
- String return values are converted automatically by the `'string'` ccall type, or manually with `mod.UTF8ToString(ptr)`.
- The library creates no threads, so `SharedArrayBuffer` and COOP/COEP headers are not required.
- The module environment is `web,node,worker`, so it loads in browser main threads, Web Workers and Node.js.

Full example: [examples/wasm_demo.js](../examples/wasm_demo.js).

### Browser demo

The WASM build automatically copies the browser demo to `build-wasm/web/` (containing `index.html`, `voicefx.js` and `voicefx.wasm`):

```bash
python -m http.server 8080 -d build-wasm/web
```

Open `http://localhost:8080` in a browser. You can load a local audio file or use the built-in sample tone, choose an effect and sample rate, then render, play back and download a 16-bit mono WAV. The page must be served over HTTP; opening it via `file://` will not work because browsers restrict wasm loading.

Source: [examples/web/index.html](../examples/web/index.html).
