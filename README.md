# Lux in Tenebris

A 64K Christmas demo in WebAssembly. `web/demo.wasm` holds everything you see and hear and is at most 65,536 bytes, uncompressed. It imports nothing: it computes every pixel and every audio sample itself. The JavaScript only moves buffers between workers, the canvas and the audio output.

## Run

```sh
python3 -m http.server -d web
```

Open http://localhost:8000 and press *Incipe* (the page speaks Latin). Opening `index.html` straight from disk does not work, because browsers block loading the WASM that way.

| Key | Action |
|---|---|
| Space | pause |
| Left / Right | jump 10 seconds |
| F or double-click | full screen |

URL options: `?t=100` starts at a given second, `?res=360`, `270` or `180` fixes the resolution (otherwise it drops when the frame rate falls below 24), `?workers=4` sets the number of render threads.

## Build

Needs CMake, Ninja, Node, and Homebrew's `llvm` and `lld` (Apple's clang has no WASM backend).

```sh
./build.sh
```

The build fails if the result is over 65,536 bytes. After linking, `tools/shrink.mjs` rewrites the 18-byte SIMD constants LLVM emits into shorter equivalents. The output is still an ordinary WASM file.

### Preview image

```sh
cmake --build build --target preview
```

This writes `web/preview.jpg` (1200x630, quality 70, 4:2:0), the picture that link previews show. It compiles the same sources with `PREVIEW` defined, which renders the final scene at 2400x1260 with the title on top, then halves it. It needs `cjpeg` (`brew install jpeg-turbo`). The normal build does not touch it, and the size limit does not apply. The addresses in the `og:` and `twitter:` tags in `web/index.html` assume the page lives at https://psiroki.github.io/vibes/lit/.

## Scenes

| Time | Scene | Music |
|---|---|---|
| 0:00 | Advent wreath | Veni, veni Emmanuel, as chant |
| 0:36 | Annunciation, in stained glass | the refrain, on organ |
| 0:56 | The road to Bethlehem | build-up |
| 1:16 | Gloria | Adeste Fideles |
| 1:40 | Nativity | Venite adoremus, choir and bells |
| 2:08 | Gifts of the Magi | second verse |
| 2:24 | Cathedral | full refrain |
| 2:48 | The star becomes a cross | bells |

## How it works

Each frame depends only on the time, so every worker runs its own copy of the module and draws separate bands of the picture. No shared memory or special server headers are needed. One more copy joins the bands and adds text, bloom, light rays and grain. The soundtrack is synthesised in full while the start screen is up, and its clock drives the picture.

The [developer's guide](docs/developers-guide.md) explains every scene and effect, the synth, and how it all fits into 64K.

## Tools

| Command | Purpose |
|---|---|
| `node tools/stills.mjs` | render the pictures in the developer's guide |
| `node tools/frame.mjs out.png 46 90 118` | render still frames |
| `node tools/wav.mjs song.wav` | render the soundtrack and show levels |
| `node tools/pitch.mjs song.wav` | compare the opening chant with the score |
| `node tools/bench.mjs` | time per frame for each scene, one thread |
| `node tools/bands.mjs` | check that bands match a whole frame exactly |
| `node tools/sizes.mjs` | code size per function |
| `node tools/browser.mjs 0 190` | play it in headless Chrome, report frame rate and sync |
