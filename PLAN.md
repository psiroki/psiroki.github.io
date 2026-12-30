# Project Nocturnia: the infinite city

Drive a car through an endless city where it is always night and always raining. WebGL2, in the browser.

## Technology
- **Rendering: raw WebGL2 and plain ES modules**, no engine or bundler. The look depends on custom passes that Three.js would mostly get in the way of.
- **WASM: yes, but not because of the car.** One car against nearby boxes is cheap in JS. WASM earns its place by generating and meshing chunks without garbage-collection stutter, and by simulating traffic later.
- **Language: C, built with clang.** Your installed clang already compiles `sq_hash.c` to a 316-byte module; it matched a JS port on 1M inputs. Rust would need an extra target, Emscripten an extra install.
- **Physics: our own, not Rapier or Jolt.** Fixed 120 Hz step, tyre grip curve, wet grip and puddles, car-versus-box collisions. Body pitch and roll are visual springs. Revisit if we want ramps or wreckage.
- **Threads: none needed.** The plan was a Web Worker for generation, but a chunk takes about 0.02 ms to generate, so everything runs on the main thread. Any static host works.

## City generation (adapted from the office guide)
- Keep its core rules: hash by place, territories tile, and every block is inset on all sides. Roads are the leftover space, so every block is reachable by car.
- **Reverse one goal:** the office kills long sightlines, but a city wants them. Use districts of about 240 m and avenue runs of 3 to 5, giving straights up to about 1.3 km that end in a building.
- Road widths by depth: 28 m avenue, 16 m street, 9 m alley. Hubs become plazas, roundabouts and neon squares.
- Blocks split into lots, and lots into stacked-box towers. Noise fields set height, wealth and neon density; landmarks are rare megatowers. "Wrongness" can return later.
- Chain `squirrelHash` over x, y, channel and seed. The same integer code runs in C, JS and GLSL.
- Generate each chunk relative to its own index, keep the car in 64-bit floats, and draw relative to the camera, so distant places don't jitter.

## The look
- **Wet streets are the signature effect.** The ground is flat, so mirror the city in a half-resolution pass, then smear it vertically and ripple it with raindrops. Unlike screen-space reflections, this keeps off-screen neon.
- **Windows and signs are procedural** in the shader, hashed per window. Distant windows fade to their average brightness to avoid shimmer.
- **Lighting:** forward HDR with a light grid laid over the street plan, so hundreds of street lamps stay affordable. Headlights are separate.
- **Rain:** instanced streaks around the camera, splashes, lamp halos, tyre spray and drops on the lens. Fog hides the chunk edge. Bloom and filmic tone mapping finish it.

## Milestones (each one runs)
1. 2D map viewer of the street plan, with tests: tiling, determinism, connectivity, far coordinates.
2. Fly-through of grey-box chunks streamed around the camera.
3. Drivable car with chase camera, collisions, keyboard and gamepad.
4. Night: windows, neon, street lamps, fog, bloom.
5. Rain: reflections, ripples, streaks, spray. **This is the first real Nocturnia.**
6. Sound (rain, engine, tyres), then traffic, landmarks and a quality slider.

Target: 60 fps at 1080p on a mid-range GPU. The mirror pass is the main risk, so it gets its own resolution and draw-distance settings.

## Decisions
- **Flat ground:** yes. It makes the reflections and physics above possible. Hills or flyovers would mean changing both.
- **Handling:** arcade with weight: easy to drive, slides in the wet.
- **Style:** neon noir with a slightly retro-futuristic city, rather than a realistic modern one.
