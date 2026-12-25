# PHOSPHOR

A 128-second demo in one WebAssembly file of at most 65,536 bytes. The WASM computes every pixel
and every audio sample. It has no imports, and there is no WebGL, WebGPU or WebAudio synthesis.
The JavaScript only loads the module, spreads work over Web Workers and shows the result.

## Run

    python3 -m http.server -d web 8000

Open <http://localhost:8000>. It has to come from a web server; browsers block the loader on `file://`.

| Key | Action |
|---|---|
| F | fullscreen |
| Space | pause |
| Left / Right | seek 4 s |
| R | restart |

URL options: `?t=64` start time, `?stats` frame rate and size, `?h=720` fixed height (90 to 720).
Without `h`, the resolution adapts between 180 and 720 lines to what the machine can hold.

## Build

Needs CMake, Ninja and Homebrew's `llvm` and `lld` (Apple's clang cannot target WebAssembly).

    cmake -G Ninja -B build
    cmake --build build

This writes `web/demo.wasm`, prints its size and largest functions, and **deletes the file and fails
if it is over 65,536 bytes**. For a compiler elsewhere, pass `-DLLVM_BIN=/path/to/bin`.

## Test tool

    node tools/shot.mjs frames OUTDIR 10 64 95       # PNG frames and render times
    node tools/shot.mjs strips 10 64 95              # strip rendering equals whole-frame rendering
    node tools/shot.mjs wav out.wav                  # soundtrack and loudness per section

## Source

[docs/DEVELOPERS_GUIDE.md](docs/DEVELOPERS_GUIDE.md) explains how every scene, effect and instrument works.

| File | Contents |
|---|---|
| `src/text.h` | all words: title, scroller, greetings |
| `src/timeline.h` | scene times and the kick pattern, shared by picture and sound |
| `src/oldschool.cpp` | first half: 320x180, 15-bit colour |
| `src/scenes3d.cpp`, `src/march.h` | raymarched half |
| `src/post.cpp` | captions, bloom, grain, flashes |
| `src/synth.cpp` | soundtrack |
| `src/simd.h` | math; four pixels are computed at a time |

To save space, only the main ray loop inlines a scene's distance function. Normals, shadows and
occlusion call one shared copy. Keep it that way: inlining everything gave a 102 KB file.

The font is from the public domain `font8x8_basic`.
