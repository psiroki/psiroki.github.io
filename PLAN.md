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

## Decisions
- **Flat ground:** yes. It makes the reflections and physics above possible. Hills or flyovers would mean changing both.
- **Handling:** arcade with weight: easy to drive, slides in the wet.
- **Style:** neon noir with a slightly retro-futuristic city, rather than a realistic modern one.
