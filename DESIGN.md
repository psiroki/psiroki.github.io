# Ikarus Drift

You drive a blue Ikarus 260 city bus along a road floating in the sky. The road
bends left and right, with jumps and loops on the way. The bus slides around the
corners, and animals are waiting at the stops. For players of about 5 years old.

Status: initial design. Items marked **(proposal)** are ideas not yet agreed.

## Principles

1. **Nobody loses.** No game over, no lives, no countdown. The bus can't fall
   off the road. The worst that happens is going slower for a moment.
2. **No reading needed.** Icons, colours and sounds carry everything. The few words
   there are (mostly for grown-ups) are in Hungarian.
3. **Fun with one thumb.** Steering alone gets you to the end. Everything else is
   a bonus.
4. **Sliding feels great.** It's in the name, so it gets the most tuning time.
5. **Small and plain.** Static files, no build step, no dependencies.

## The ride

A route goes from a depot to a terminus and takes 2-3 minutes on the slow setting
(1-1.5 on normal), with about five
stops on the way. A bus route is naturally A to B, and it makes
random tracks much simpler than closed laps (see Track).

- The bus accelerates by itself. Holding "go" for three minutes is
  tiring for small hands. A setting switches to manual. Brake is available but never required.
- Holding drift in a bend swings the tail out and charges the nitro.
- Jumps and loops are the highlights of a route (see Track).
- Driving slowly through a glowing stop zone picks up the waiting animals: doors
  hiss, a bell dings, they hop in. Missing a stop has no penalty. **(proposal)**
- At the terminus everyone gets out and dances, one animal at a time, so the
  player can count them. That is the score. **(proposal)**
- The horn always works, and things react to it: birds scatter, cows moo.
  **(proposal)**

### Nitro

- **Drifting** charges it: the longer the slide, the more it fills.
- **Straight jumps** add a big chunk at once, about a third of the canister: the bus
  has to point along the road when it lands. The check is generous, and a crooked landing just gives no bonus.
- The nitro button spends it: flames from the exhaust, wider view, louder engine.
  It works at any charge level, so there's no wrong moment to press it.
- The meter is a fuel canister that fills up and wobbles when full. No numbers.

### Edge of the road

The road has a soft shoulder on both sides. On it the bus rumbles, throws up dust
and slows to about half speed, and steering help brings it back. At the outer edge
of the shoulder it simply can't go further: no crash, no bounce, no falling.

### Speed setting

Three speeds, switched with one key or in the pause menu, and remembered: slow
(🐌, 90 km/h), normal (🚌, twice that, the default) and fast (🚀, three times). They
speed up the game's clock, so bends, jumps and loops work the same way at every
speed. Only the steering is toned down to match, because the player's hands don't get
faster: a quick tap should be a small correction at every speed. A route is correspondingly shorter in time.

### Steering help

On by default: gentle pull towards the road direction, stronger near the edges.
A grown-up setting reduces it for older siblings.

## Controls

| Action | Keyboard | Controller (standard mapping) |
|---|---|---|
| Steer | Left / Right, A / D | Left stick, D-pad |
| Drift | Space | A, right bumper |
| Nitro | Up, W, Enter | X, right trigger |
| New road | R | in the pause menu |
| Speed setting | V | Select / Back |
| Brake | Down, S | B, left trigger |
| Horn | H | Y |
| Sound: all, no music, none | M | in the pause menu |
| Pause | Esc, P | Start |

- With manual acceleration on, Up / W and the right trigger accelerate, and nitro
  stays on Enter and X.
- Shift is unused on purpose: tapping it five times opens the Sticky Keys prompt on
  Windows.
- Every device works at any time, with no selection screen.
- Keys are read by physical position (`event.code`), so the Hungarian layout is
  not a problem.
- Rumble on the shoulder, drifts and landings where the browser supports it.
- Browsers only start audio after a user gesture, and a controller button may not
  count as one everywhere. The start screen must handle "playing, but still
  silent" by starting sound on the first gesture that does count.

### Phones and tablets

The buttons appear on touch screens, and leave when a key or controller button is
pressed.

- **Steering pad** at the bottom left: the further from its middle, the sharper the
  turn. The thumb can slide across it without lifting.
- **Drift** and **nitro** at the bottom right. The fuel canister itself is the nitro
  button. Horn and pause are at the top, away from the thumbs.
- **Tilting** instead of the pad is a setting in the pause menu. It works like a steering
  wheel or a tray, in any screen position, with no calibration. Drift then moves to the
  left, so each thumb has one button. It uses the device's orientation, or the bare
  accelerometer where there's no gyroscope. If there's no sensor, or the player says
  no, it goes back to the pad.
- There's no brake button, because it's never needed.
- Full screen is in the pause menu, and locks the picture's orientation, so tilting
  doesn't turn it round. iPhones don't allow it for web pages; adding the game to the home screen
  does the same.
- The screen is kept on while driving.
- In portrait the view gets taller instead of narrower, so the road stays in sight.

Browsers only allow tilting and keeping the screen on for https pages and localhost.
Everything else works over plain http too, and the tilt setting is hidden there.

## Track

### Randomness

SquirrelNoise5 is Squirrel Eiserloh's integer hash: position and seed in, 32
well-mixed bits out. It has no state, so any part of the track can be computed
independently. The port in
`src/noise.js` is tested against results from the original C++ code. Its licence
(CC-BY-3.0 US) requires the attribution comment to stay.

Smooth curves come from interpolating between the random values at integer
positions. Every use gets its own channel (heading, hills,
scenery, stops, music), derived from the main seed, so changing the scenery code
doesn't change the roads.

### Shape

The noise sets the **heading**, not the curvature:

    heading = maxHeading * noise(b)      maxHeading = 75 degrees

Here b is the progress through the bends. It normally grows steadily with distance,
but more slowly where a bend would get tighter than 38 m, and not at all on
straights. So tight bends become clean arcs, straights are exactly straight, and
the heading limit always holds. The random values mostly alternate between left
and right.

Position is the running sum of the heading. Because the heading never reaches 90
degrees, the road always makes forward progress and **cannot cross itself**, so no
self-crossing checks or retries are needed. Height and banking work the same way:
gentle noise for hills, banking derived from the curvature.

The first 20 seconds have easier bends. `npm test` checks the limits on all 4096
roads, including that separate parts never come close to each other.

### Jumps and loops

The track is a chain of pieces: noise-driven road, with **set pieces** inserted
where the seed says so, always between straight stretches. Expect 3-4 jumps and
1-2 loops per route, never right next to a stop.

- **Jump:** a ramp, a gap and a wide landing. The flight is an arc fitted to the
  bus's speed, so it always reaches the landing. No jump can fail.
- **Loop:** a full vertical circle that shifts sideways by a bit more than a road
  width, so the exit passes beside the entrance. That sideways shift stays inside
  the loop's own stretch, so the road still can't cross itself. The bus sticks to
  the road and gets a minimum speed, so it can't stall upside down.

Because of loops, the road can't be described by heading and height alone, and
"up" isn't always the sky. Each road sample stores a position and a full
orientation (forward, right, up). The noise-driven parts fill these from heading,
slope and banking; set pieces fill them from their own formulas. The mesh, the bus
and the camera only ever read the samples.

### Choosing a seed

A seed is **three pictures**, for example cat + tractor + ice cream (macska, traktor, fagyi), picked from
16 each (4096 routes). **(proposal)** A child can remember their favourite road and
tell it to a friend. The URL carries it too (`#macska-traktor-fagyi`, without accents). There's a
dice button for a random one.

## The bus

### Source texture

`assets-src/ikarus.png`, 2154x1616, is a paper cutout of an Ikarus 260.45.
Coordinates below are pixels in that image, from the layout note. The exact measured
values are in `src/gl/bus-layout.js`.

| Part | Area (x, y) | Orientation |
|---|---|---|
| Roof | 432,536 to 1722,855 | front of the bus is at +x |
| Left side | y 536 (roof) to 184 (bottom), x ~407 to ~1770 | upside down |
| Right side | y 855 (roof) to 1209 (bottom), x ~407 to ~1770 | upright |
| Front | 1768,864 to 2091,1197 | upright |
| Back | 87,207 to 404,532 | upside down |
| Left rear wheel | 686,152 to 821,286 | |
| Left front wheel | 1381,152 to 1516,286 | |
| Right wheels | same size, similar x, bottom at y ~1239 | |

The roof is about 320 px wide. Taking that as 2.5 m gives **1 px = 7.8 mm**, and a
body about 10.6 m long and 2.8 m tall.

### Mesh

Not quite a box: the side pieces are longer than the roof, the windscreen slants,
and the underside tapers up at both ends. So the body is the **side outline
extruded across the width**, about 8 points:

- both side faces use the side pieces directly;
- the front is split at the bottom of the windscreen (y ~1033), so the glass
  slants and the lower half stands upright;
- the back, roof and a plain dark underside complete it.

Because the geometry follows the outline, the texture needs no transparency.

Wheels are separate short cylinders with the wheel pictures on their outer faces,
so they can spin and steer. The body has real arches cut out around them. Without
those, the painted wheels would show behind the steered ones.

The body leans in bends, dips when braking and squashes on landing. Exaggerated,
like a toy.

### Shipping the texture

    node tools/make-texture.mjs

This writes `assets/ikarus.webp`: full size, about 150 KB, down from 2.5 MB. It also
replaces the white paper with colours bled out from the bus parts. Mipmaps average
neighbouring pixels, so the paper would otherwise show as pale edges at a distance.

The small lettering is garbled in the source (number plates, the ad under the
windscreen). It's invisible at game distance, but close-ups on the title screen
would need a touch-up.

**Credit:** the sheet is signed "Készítette: Dave_94" (the last letters are hard to
read). Find out who made it and whether reuse is allowed before the game is public.
"Ikarus" is also a real brand name. Neither matters for playing at home.

### Later: the articulated 280

An Ikarus 280 has a second half behind a rubber bellows, and a tail that swings out
separately in a drift is the funniest thing this game could have. It can be built
from the same texture by cutting the sides and adding a bellows. **(proposal)**
Good as an unlock, after the 260 drives well.

## Driving model

The simulation lives in **road coordinates**: distance along the road, offset from
the centre, and the angle of the bus relative to the road. World position is
derived from those and the road samples. This makes edges, loops, steering help, stops and progress trivial,
and no general physics or collision engine is needed.

- Fixed 120 Hz steps, with rendering interpolated between them.
- All the tuning values are at the top of `src/bus.js`. The tests drive whole roads
  with simulated drivers: one who does nothing, one who mashes every button, and a
  good one. The first two must always arrive, and the good one must be the fastest.
- Drift is the gap between where the bus points and where it moves. Grip closes
  the gap; holding drift lowers the grip.
- Bends push the bus outwards in proportion to speed, gently enough that steering
  help alone survives an easy route.
- On the shoulder, top speed drops smoothly; the offset is clamped at its outer edge.
- In a jump the bus also has a height above the road. Steering in the air turns the
  bus a little, which is what makes a straight landing a small skill.
- Nitro raises top speed and acceleration while it lasts.

## Look

- Ordinary grey road with white lines, soft shoulders and Hungarian-style stop signs,
  floating among clouds. The contrast is the joke.
- Low-poly scenery on small floating islands: panel blocks, poplars, haystacks,
  cows, a water tower. Placed by seed, drawn with instancing.
- Themes by seed: morning, sunset, night with headlights, snow. **(proposal)**
- One directional light, fog into the sky colour, a soft blob shadow under the bus.
- Chase camera that lags in drifts so the side of the bus shows, and looks slightly
  into the coming bend. It follows the road's own "up", smoothed, so loops are seen
  from behind the bus. Loops can make some people queasy, so a setting should keep
  the camera calmer there. No fast shaking or flashing.

Target: 60 fps at 1080p on an ordinary laptop with integrated graphics.

## Sound

All of it is synthesised with Web Audio. No audio files.

- **Engine:** detuned saws through a low-pass filter, pitch following speed with
  audible gear changes. The low diesel grumble is half the character of the bus.
- **Effects:** door hiss, bell, two-tone horn, tyre squeal (kept soft), nitro
  whoosh, a "wheee" in jumps, landing thump.
- **Music:** real driving music, not children's music. The seed picks one of three
  styles: a synthwave night drive, jazz-fusion, or a steady motorik groove. Chords are
  sevenths and ninths, melodies are syncopated and leave room, and every piece has a
  groove, verses, choruses and a break. Drifting adds a fast arpeggio.
- Music and effects have separate volumes (`src/audio/audio.js`), and a limiter keeps
  anything from getting loud suddenly. The music gets a little faster with the speed
  setting, and quieter in the pause menu.

## Language

The interface is Hungarian, with symbols first and words second:

| Where | Symbol | Word |
|---|---|---|
| Start | green arrow | Indulás |
| Random route | dice | Új út |
| Pause | two bars | Szünet |
| Continue | green arrow | Folytatás |
| Speed | snail, bus, rocket | Lassú, Normál, Gyors |
| Sound | note, speaker, muted speaker | Zene, Zene nélkül, Némítva |
| Steering, on touch screens | finger, phone | Érintés, Döntögetés |
| Full screen, on touch screens | square button | Teljes kép, Kis kép |
| Settings (for grown-ups) | cog | Beállítások |
| Last stop | flag | Végállomás |

All texts live in one file, and the page is marked `lang="hu"`. The font must have
proper ő and ű. Code and documents stay in English.

## Code layout

    index.html
    src/
      main.js        loop and game states
      viewer.js      the bus on a table (viewer.html)
      noise.js       SquirrelNoise5, smooth noise, channels
      settings.js    speed, sound and steering, remembered in the browser
      seeds.js       seed <-> three pictures
      track.js       seed -> road, stops, scenery positions
      bus.js         driving model
      input.js       keyboard + controller + touch + tilt -> one set of actions
      touch.js       buttons on the screen
      tilt.js        steering with the motion sensors
      screen.js      full screen, keeping the screen on
      camera.js      follows the bus
      effects.js     dust, smoke, flames, stars
      math.js        small vector and matrix helpers
      gl/            context, shaders, meshes, bus model, road, scenery, sky
      audio/         context, engine, effects, music
      texts.js       all Hungarian texts
      ui.js          title, seed picker, pause (HTML over the canvas)
    assets/          files the game loads
    assets-src/      originals
    test/            run with `npm test`

`noise.js`, `track.js` and `bus.js` don't touch the DOM or WebGL, so they can be
tested directly in Node.

ES modules don't load from `file://`, so run a local server:

    python3 -m http.server 8000

Then open http://localhost:8000. `package.json` only tells Node that the `.js` files
are modules; there is nothing to install.

To try it on an Android phone with tilting, connect it by USB with debugging on, run
`adb reverse tcp:8000 tcp:8000`, and open http://localhost:8000 on the phone. An iPhone
or iPad needs an https address for tilting.

## Milestones

1. **Bus on a table.** (done) The textured bus model with an orbiting camera. Settles the
   texture coordinates.
2. **Road from a seed.** (done) Generated road, sky, fog, a camera flying along it,
   including jumps and loops, since they shape the road format.
3. **Driving.** (built, needs tuning with the target audience) Keyboard and controller, drift, nitro, shoulders, jumps, loops.
   Stay here until it's fun without anything else.
4. **Sound.** (built, needs listening to) Engine and effects, then music.
5. **A real route.** Stops, animals, terminus, scenery.
6. **Front door.** Title screen, picture seeds, pause, settings.
7. **Extras.** Themes, the 280, two-player split screen.

Let the target audience play from milestone 3 onwards.

## Open questions

| Question | Assumed until decided |
|---|---|
| Other vehicles on the road? | No |
| Tilting: are 24 degrees for full steering right for small hands? | Yes, needs trying on real devices |
| Where will it be hosted? | Local only, so the texture credit can wait |
| Music: which of the three styles is best? Drop one, or make one more common? | All three, equally often |
| Music: do the melodies help, or would mostly groove be better? | Melodies in verses and choruses |
| Music: is there a band or game soundtrack to aim for? | None in particular |
| Sound: are the engine, horn and effects right, and is anything too loud or shrill? | As they are; checked by measuring only, not by ear |
| Sound: does it start with only a controller, without a key press or click? | Unknown, needs trying |
| Should roads be twice as long, for 2-3 minutes on the normal speed? It changes every existing road. | No |
