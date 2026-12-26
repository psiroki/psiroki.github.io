# Ikarus Drift

A browser game for players of about 5 years old. You drive a blue Ikarus 260 city
bus along a road floating in the sky, sliding round bends and flying through jumps
and loops. The bus accelerates by itself, can't fall off, and nobody loses.

It's plain JavaScript and WebGL 2, with no dependencies and no build step. The
interface is in Hungarian, and mostly symbols.

The driving, sound and touch controls work. Still to come: animals at the stops,
scenery and a title screen. See the milestones in [DESIGN.md](DESIGN.md).

## Running it

ES modules don't load from `file://`, so start a local server in this folder:

    python3 -m http.server 8000

Then open http://localhost:8000.

To play on an Android phone, connect it by USB with debugging on, run
`adb reverse tcp:8000 tcp:8000`, and open the same address on the phone. Steering by
tilting only works on localhost or https, so an iPhone or iPad needs an https address
for that.

## Controls

| Action | Keyboard | Controller (Xbox names) |
|---|---|---|
| Steer | Left / Right, A / D | Left stick, D-pad |
| Drift | Space | A, right bumper |
| Nitro | Up, W, Enter | X, right trigger |
| Brake | Down, S | B, left trigger |
| Horn | H | Y |
| Pause | Esc, P | Start |
| Speed: slow, normal, fast | V | Back |
| Sound: all, no music, none | M | in the pause menu |
| New road | R | in the pause menu |

Drifting and straight landings fill the nitro canister.

Touch screens get buttons on the screen. Tilting instead of the steering pad, and full
screen, are in the pause menu where the browser supports them.

## Roads

Each road is made from a seed of three pictures, shown on the screen and in the
address, for example `#macska-traktor-fagyi` (cat, tractor, ice cream). The same
address always gives the same road. There are 16 pictures, so 4096 roads. The words are
listed in [src/seeds.js](src/seeds.js).

## Development

    npm test

This needs Node, but there is nothing to install. It takes about 10 seconds, because it
checks all 4096 roads and drives some of them with simulated drivers.

- [DESIGN.md](DESIGN.md) explains how everything works, the code layout and the open
  questions.
- `viewer.html` shows the bus on its own. Drag to look around, scroll to zoom.
- For testing, `?s=500` starts 500 metres along the road, and `?help=0.3` reduces the
  steering help (0 to 1, normally 0.75). They go before the `#`.
- `node tools/make-texture.mjs` rebuilds `assets/ikarus.webp` from `assets-src/`. It
  needs ImageMagick and ffmpeg.

## Credits

- The bus texture comes from a paper cutout signed "Készítette: Dave_94" (the last
  letters are hard to read). **Permission to reuse it hasn't been cleared**, so sort that
  out before making the game public.
- The random numbers come from SquirrelNoise5 by Squirrel Eiserloh, ported to
  JavaScript, under [CC-BY-3.0 US](https://creativecommons.org/licenses/by/3.0/us/).
