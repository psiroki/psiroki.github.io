# Nocturnia

An infinite city where it is always night and always raining. Drive through it in the browser.

    cmake -B build
    cmake --build build                  # the WASM module and the native program
    cmake --build build --target serve   # builds the WASM module, then serves http://localhost:8080
    cmake --build build --target test    # generator and driving tests (needs Node)

The web version needs clang with the wasm32 target and `wasm-ld`. The native one is built with gcc and needs SDL2, SDL2_ttf and the OpenGL ES 3 headers. If either set is missing, CMake builds the other.

## The native version

`build/target/nocturnia` is for Linux handhelds such as the RG35XX family, and also runs on the desktop. See `platforms/README.md` for building the handheld package.

- **Without sticks:** D-pad steers, R1, R2 or B is the gas, L1 or L2 the brake, A handbrake, X lights, Y camera, Select back on the road, Start pauses. Guide, or Select + X, quits. With sticks and on the keyboard it works like the web version.
- **Graphics page in the menu:** quality, resolution from 20%, antialiasing, frame rate, and sharp pixels from 1x to 5x. Those enlarge the picture by a whole number without blurring it, which can leave a thin black border. Start switches between driving and this page, for comparing settings.
- `--window 640x480` runs it in a window, `--seed 7` picks a city.
- `--bench 1` is a speed test, which writes `speedtest.txt` to the current directory.
- `--script test/play.txt` tests the controls and menu by pressing buttons itself.
- `--sound out.wav` checks the sound and saves 16 seconds of it.

## The web version

- `http://localhost:8080` is the game. It picks a random city each time; the menu shows its number. Add `?seed=7` for a particular city, `?quality=low|medium|high|ultra`, `?x=…&z=…` to start elsewhere, and `?auto=0` to keep the resolution fixed.
- `http://localhost:8080/map.html` is the street plan of a random city, or of the one in `?seed=7`. Drag to pan, scroll or pinch to zoom, and click or tap a spot to drive there.

- `http://localhost:8080/?bench=1` is a benchmark of about 40 seconds that shows what holds a device back. Copy or share the results at the end.

## Controls

The game follows whichever device you used last, and shows on-screen controls only for touch. The pause menu works with all of them.

- **Keyboard:** W A S D or arrows drive, Space is the handbrake, C changes camera, R puts you back on the road, T takes you billions of metres away, F flies, L switches the lights, M mutes, Esc, P or H pauses. Drag to look around.
- **Gamepad:** triggers for gas and brake, left stick steers, right stick looks, A handbrake, X lights, Y camera, Select back on the road, Start pauses.
- **Touch:** slide the left thumb to steer, pedals on the right. The pause menu can switch steering to tilt, which needs https (or localhost). On an upright phone the page is turned to stay landscape.

## Where things are

| File | What it does |
|---|---|
| `src/base.h` | squirrelHash, random streams, noise |
| `src/city.c` | Districts, streets, blocks, buildings, signs, lamps |
| `src/sim.c` | Car physics, collisions, traffic |
| `src/grid.c` | Which lights reach which patch of street |
| `src/game.c` | The other rules both versions share: streaming, camera, spray, glows, weather, automatic resolution |
| `src/core.h`, `src/game.h` | What all of the above offers, documented |
| `web/shaders.glsl` | All GLSL, for both versions |
| `web/js/shaders.js` | Puts the shaders together for a quality level |
| `web/js/renderer.js` | Mirror pass, main pass, bloom |
| `web/js/game.js` | Passes controls to `game.c` and reads the state back. Keep it in step with `game.h` |
| `web/js/main.js` | HUD, settings, game loop |
| `web/js/input.js` | Keyboard, gamepad, touch and tilt |
| `web/js/menu.js` | Start and pause menu |
| `web/js/bench.js` | The benchmark |
| `native/render.c` | The native renderer, a port of `renderer.js` |
| `native/world.c` | Hands the streets that `game.c` asks for to the renderer |
| `native/main.c` | The native program: window, command line |
| `native/play.c` | The native game loop, and the log of slow frames |
| `native/input.c`, `menu.c`, `hud.c`, `settings.c` | Controls, menu, display and saved settings, native |
| `native/sound.c` | The sound, a port of `web/js/audio.js`. SDL mixes it on its own thread |
| `native/ui.c` | Draws text and flat shapes |
| `assets/` | The font, Rajdhani, with its licence (SIL OFL) |
| `native/tests.c` | The speed test and the search for invalid pixels |
| `platforms/` | Building and packing for handhelds |
| `test/native.mjs` | Tests that the native city, car and rules match the web |
| `test/shot.mjs` | Runs the game in headless Chrome for screenshots |
| `test/controls.mjs` | Tests the controls and menu; the command is at the top |
| `test/map.mjs` | Tests the street plan page; the command is at the top |
| `test/bench.mjs` | Tests the benchmark and the box drawing; the command is at the top |

`puddle()` exists twice, in `src/sim.c` and in the ground shader, so that the car slips exactly where the water is. Change both together. The same goes for `render.c` and `renderer.js`, and for `models.c` and `models.js`.

See `PLAN.md` for the design and `MAP_GENERATION.md` for how the city is generated.
