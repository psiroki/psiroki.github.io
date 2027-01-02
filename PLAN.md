# Project Nocturnia: the infinite city

Drive a car through an endless city where it is always night and always raining. WebGL2, in the browser.

## Technology
- **Rendering: raw WebGL2 and plain ES modules**, no engine or bundler. The look depends on custom passes that Three.js would mostly get in the way of.
- **WASM for generation and simulation.** It builds chunks without garbage-collection stutter, and runs the car, collisions and traffic.
- **Language: C, built with plain clang.** Freestanding, with no Emscripten and no C library.
- **Physics: our own, not Rapier or Jolt.** Fixed 120 Hz step, tyre grip curve, wet grip and puddles, car-versus-box collisions. Body pitch and roll are visual springs. Revisit if we want ramps or wreckage.
- **Threads: none needed.** A chunk takes about 0.02 ms to generate, so everything runs on the main thread. Any static host works.

## City generation
- Core rules: hash by place, territories tile, and every block is inset on all sides. Roads are the leftover space, so every block is reachable by car.
- **Long sightlines that end:** districts of about 240 m and avenue runs of up to 5 give straights up to about 1.3 km that finish at a building.
- Road widths: 28 m avenues, then 16, 12 and 9 m streets by depth. Small hubs between districts become hologram plazas.
- Blocks split into lots, and lots into stacked-box towers. Noise fields set height, neon density and colour; landmarks are rare megatowers.
- Chain `squirrelHash` over x, y, channel and seed. The same integer code runs in C and GLSL.
- Generate each chunk relative to its own index, keep the car in 64-bit floats, and draw relative to the camera, so distant places don't jitter.

## The look
- **Wet streets are the signature effect.** The ground is flat, so mirror the city in a half-resolution pass, then smear it vertically and ripple it with raindrops. Unlike screen-space reflections, this keeps off-screen neon.
- **Windows and signs are procedural** in the shader, hashed per window. Distant windows fade to their average brightness to avoid shimmer.
- **Lighting:** forward HDR with a light grid laid over the street plan, so hundreds of street lamps stay affordable. Headlights are separate.
- **Rain:** instanced streaks around the camera, splashes, lamp halos, tyre spray and drops on the lens. Fog hides the chunk edge. Bloom and filmic tone mapping finish it.

## Performance
Target: 60 fps at 1080p on a mid-range GPU. The mirror pass is the main risk, so it gets its own resolution and draw-distance settings.

The first version, measured while driving, as shown in the pause menu (January 2027):

| Device | Quality | Resolution | Frame rate |
|---|---|---|---|
| Google Pixel 10a | Ultra | 100% | 60 fps |
| iPad (9th generation) | Medium and Low, little difference | 50% | 50 fps |
| Lenovo Tab M9 | Low | 50% | 20–24 fps |
| Nokia T21 10.4" | Low | 50% | 15–20 fps |

The last three were stuck at 50%, then the lowest the automatic resolution would go. `?bench=1` changes one thing at a time to show what holds a device back. Milliseconds per frame on that version's Low at 50%:

| Change | Nokia T21 | Tab M9 | iPad |
|---|---|---|---|
| None | 122 | 72 | 31 |
| Resolution 25% | 56 | 47 | 19 |
| 2 lights per pixel instead of 8 | 101 | 66 | 27 |
| Half-size canvas, same 3D resolution | 105 | 72 | 27 |
| No mirror pass | 112 | 71 | 27 |
| All six faces of every box | 120 | 78 | 30 |

**Pixels are the limit, not geometry.** What follows from that:
- **Low has cheaper pixels:** 3 lights instead of 8, 3 reflection samples instead of 9, no ripples, a shorter view and a canvas of at most one pixel per page pixel.
- **These numbers are written into the shader source** for each quality, so nothing is checked while running. The light grid lists the strongest lights first, so Low keeps the ones that matter.
- **Only trees and road paint use `discard`,** in shaders of their own. It can stop tablet chips from skipping pixels hidden behind walls.
- **The automatic resolution goes down to 35%,** in bigger steps when a device is far too slow.
- **The game starts on Medium and switches to Low by itself** if Medium runs below about 26 fps or would have to go below 50%, unless the player picked a quality.
- **Boxes draw only the three faces that can face the camera.** It nearly halves the vertices but made little difference on these devices.

The result, measured again with the benchmark:

| | Nokia T21 | Tab M9 | iPad |
|---|---|---|---|
| Old Low at 50% | 122 ms, 10 fps | 72 ms, 20 fps | 31 ms, 36 fps |
| Same settings, new shaders | 69 ms, 15 fps | 37 ms, 30 fps | 27 ms, 32 fps |
| New Low at 50% | 35 ms, 31–45 fps | 28 ms, 58 fps | 15 ms, 59 fps |
| New Low at 35% | 28 ms, 58 fps | 22 ms, 58 fps | 13 ms, 59 fps |
| Medium at 50%, before | 133 ms, 9 fps | 90 ms, 15 fps | 35 ms, 28 fps |
| Medium at 50%, now | 79 ms, 15 fps | 46 ms, 29 fps | 34 ms, 32 fps |

Real driving on the Nokia gives 42 fps at 35%, up from 15–20 at 50%.

### Handhelds
The native version's speed test, on muOS. "Plain" shading (`PLAIN` in `shaders.glsl`) has no lens drops, colour fringes or grain in the final pass, no texture on the road and no rooms behind the windows. "Savings" are 2 lights, 32-bit colour, a 260 m view and less rain.

| | RG35XXSP, 640x480 (Mali-G31) | TrimUI Brick, 1024x768 (PowerVR GE8300) |
|---|---|---|
| Low at 50% | 49 ms, 23 fps | 99 ms, 12 fps |
| Plain final pass | 40 ms, 28 fps | 76 ms, 15 fps |
| Plain ground | 42 ms, 28 fps | 82 ms, 15 fps |
| Plain walls | 46 ms, 25 fps | 96 ms, 12 fps |
| All plain | 33 ms, 37 fps | 57 ms, 20 fps |
| All plain, savings, 35% | 20 ms, 60 fps | 32 ms, 30 fps |
| All plain, savings, 50% | 28 ms, 41 fps | 50 ms, 20 fps |
| All plain, savings, 75% | 46 ms, 25 fps | 98 ms, 12 fps |
| All plain, savings, 50%, no reflections | 26 ms, 49 fps | 51 ms, 30 fps |

- **The final pass counts the most,** because it always runs at the screen's full resolution.
- **Target: a steady 30 fps,** with plain shading and the savings: 50–60% resolution on the RG35XXSP, about 35% on the Brick.
- **Sharp pixels and 4x antialiasing beat plain shading.** With the final pass at the small size too, about 30 fps is possible with Medium at 213x160 on the RG35XXSP and with High at 204x153 on the Brick.
- **Defaults on handhelds:** 30 fps, 4x antialiasing and sharp pixels that give about 160 lines. Medium, or High from 768 lines up, as on the Brick. The RG35XXSP gets 28 fps that way; 2x antialiasing would only gain one.
- **Loading streets stuttered:** about 44 ms, once a second at speed, nearly 80% of it sorting lights into the grid. The sorting is now twice as fast, and a load is spread over about 12 frames. Until it is complete, the car, traffic and lights use the old streets.
- **The Brick stalls for 50–100 ms in some sessions,** in 7 to 10 of 1000 frames, with or without sound. In others, such as one of 7 minutes, it hardly ever does and never for more than 60 ms. The game only waits meanwhile, and the sound thread is held up too. A sound buffer of 85 ms instead of 21 ms bridges that; the game switches to it after two dropouts and remembers. The cause is unknown, but outside the game. The RG35XXSP doesn't do this.

**Invalid pixels.** At the edge of a distant wall, a pixel can be evaluated metres outside it. Formulas that grow there, or `pow` with a base just below 0, give invalid numbers, and bloom spreads them over the screen. It showed as dots on the web with antialiasing, and as flashes on the Brick even without. The shaders now guard against both. `nocturnia --shot check --window 512x384` looks for such pixels.

## Decisions
- **Flat ground:** yes. It makes the reflections and physics above possible. Hills or flyovers would mean changing both.
- **Handling:** arcade with weight: easy to drive, slides in the wet.
- **Style:** neon noir with a slightly retro-futuristic city, rather than a realistic modern one.
