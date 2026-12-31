# Nocturnia

An infinite city where it is always night and always raining. Drive through it in the browser.

    make serve      # builds the WASM module, then serves http://localhost:8080
    make test       # generator and driving tests (needs Node)

Building needs clang with the wasm32 target and `wasm-ld`. There are no other dependencies.

- `http://localhost:8080` is the game. It picks a random city each time; the help panel shows its number. Add `?seed=7` for a particular city, `?quality=low|medium|high|ultra`, `?x=…&z=…` to start elsewhere, and `?auto=0` to keep the resolution fixed.
- `http://localhost:8080/map.html` is the street plan, with a link to drive at the spot you are looking at.

## Controls

W A S D or arrows drive, Space is the handbrake, C changes camera, R puts you back on the road, T takes you billions of metres away, F flies, L switches the lights, M mutes, H shows help. Drag to look around. Gamepads work too: triggers, left stick, A for the handbrake.

## Where things are

| File | What it does |
|---|---|
| `src/base.h` | squirrelHash, random streams, noise |
| `src/city.c` | Districts, streets, blocks, buildings, signs, lamps |
| `src/sim.c` | Car physics, collisions, traffic |
| `src/grid.c` | Which lights reach which patch of street |
| `web/js/shaders.js` | All GLSL |
| `web/js/renderer.js` | Mirror pass, main pass, bloom |
| `web/js/main.js` | Streaming, camera, HUD, game loop |
| `test/shot.mjs` | Runs the game in headless Chrome for screenshots |

`puddle()` exists twice, in `src/sim.c` and in the ground shader, so that the car slips exactly where the water is. Change both together.

See `PLAN.md` for the design and `MAP_GENERATION.md` for how the city is generated.
