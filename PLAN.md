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
- **Boxes draw only the three faces that can face the camera.** It nearly halves the vertices but made little difference on these devices.

On the Nokia, the shader changes alone took the old Low at 50% from 122 to 69 ms. The new Low takes 35 ms at 50% and 28 ms at 35%, which ran at 31–45 and 58 fps. Real driving gives 42 fps at 35%, up from 15–20 at 50%. The other two haven't been measured again.

## Decisions
- **Flat ground:** yes. It makes the reflections and physics above possible. Hills or flyovers would mean changing both.
- **Handling:** arcade with weight: easy to drive, slides in the wet.
- **Style:** neon noir with a slightly retro-futuristic city, rather than a realistic modern one.
