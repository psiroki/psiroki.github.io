# Lux in Tenebris: developer's guide

This guide explains how the demo makes its pictures and its music. It assumes you can read C and JavaScript, but not that you have written a demo or a renderer before. Graphics and audio terms are explained where they first come up.

Code excerpts are trimmed to the interesting part. The source is dense, because it was written for size, so the guide also translates some of the short names.

- [1. The big picture](#1-the-big-picture)
- [2. Rendering basics](#2-rendering-basics)
- [3. The scenes](#3-the-scenes)
- [4. Post-processing and text](#4-post-processing-and-text)
- [5. Music and synth](#5-music-and-synth)
- [6. Fitting into 64K](#6-fitting-into-64k)
- [7. The player](#7-the-player)
- [8. Tools and the preview image](#8-tools-and-the-preview-image)
- [9. Changing things](#9-changing-things)

## 1. The big picture

`web/demo.wasm` contains all the pictures and sound, as code. There are no images, samples or 3D models, and it imports nothing. JavaScript calls its exported functions and copies the results to the canvas and the audio output.

One rule shapes the whole design: **a frame depends only on the time `t`**. Nothing is carried over from the previous frame. This has three useful effects:

- Several workers can draw parts of the same frame, each with its own copy of the module, without sharing memory.
- Seeking is free: ask for a different `t`.
- A late frame can be skipped without upsetting anything after it.

```
 render worker 1 ─ render(t, 0, 16)  ─┐
 render worker 2 ─ render(t, 16, 32) ─┤  16-bit        compositor worker          page
 render worker 3 ─ render(t, 32, 48) ─┼─ HDR bands ──▶ composite(t) ── RGBA8 ──▶ putImageData
 ...                                 ─┘

 audio worker ─ audio_render(n), whole song up front ──▶ AudioBuffer ──▶ its clock supplies t
```

| Export | Purpose |
|---|---|
| `init(w, h)` | set the picture size, up to 640x360 |
| `render(t, y0, y1)`, `hdr_ptr()` | draw rows `y0` to `y1`; get the 16-bit result |
| `composite(t)`, `out_ptr()` | turn a complete frame into final RGBA pixels |
| `audio_init()`, `audio_render(n)`, `audio_ptr()` | make the next `n` stereo samples (at most 8192) |
| `duration()` | length in seconds (184) |

| File | Contents |
|---|---|
| [rt.h](../src/rt.h), [rt.c](../src/rt.c) | vector types, maths functions, noise |
| [main.c](../src/main.c) | camera, raymarcher, band renderer, shared lighting helpers |
| [sdf.h](../src/sdf.h), [figures.c](../src/figures.c) | shapes, people, animals, manger, rose window, star |
| [scenes.c](../src/scenes.c) | the list of scenes and their start times |
| `scene_*.c` | the scenes; [scene_desert.c](../src/scene_desert.c) holds both Bethlehem and the Magi |
| [post.c](../src/post.c), [font.c](../src/font.c) | compositor and text |
| [synth.c](../src/synth.c) | the soundtrack |

## 2. Rendering basics

### Four pixels at a time

Almost all drawing code works on `f4`, a vector of four floats that maps to one WASM SIMD register. `V` is three of them: four 3D points, one per pixel. The code reads like normal maths, but every line handles four neighbouring pixels.

The catch is that four pixels can't take different branches. Instead of `if`, the code computes both results and picks one per pixel with `sel(mask, a, b)`, or `selv` for vectors. An ordinary `if` appears only as `if (any(mask))`, to skip work that none of the four needs.

Common short names in [rt.h](../src/rt.h):

| Name | Meaning |
|---|---|
| `F(x)`, `vf(x, y, z)` | the same constant in all four lanes |
| `mn`, `mx`, `ab`, `fl`, `fr`, `sq` | min, max, absolute value, floor, fraction, square root |
| `sat(x)` | clamp to 0..1 |
| `sst(a, b, x)` | smoothstep: a soft ramp from 0 to 1 as `x` goes from `a` to `b` |
| `mad(a, b, k)` | `a + b * k` |
| `T`, `L` | time in the demo, time in the current scene |
| `beat` | jumps to 1 on every beat, then decays |

There is no C library, so [rt.c](../src/rt.c) has its own approximations. `vsin`, for example, folds the angle into one period and uses two parabolas. `vexp` puts the whole part of the exponent directly into the float's exponent bits and uses a polynomial for the rest. They aren't exact, but the errors are invisible here.

`hash` scrambles an integer into a repeatable "random" number from 0 to 1. `noise` blends hashes smoothly between grid points, and `fbm` adds four sizes of noise for clouds and hills. Since they always give the same answer for the same input, "random" detail stays put from frame to frame.

### Distance fields and raymarching

The 3D scenes contain no triangles. Each has a `map` function that answers one question: *how far is this point from the nearest surface?* That is a **signed distance function** (SDF), and it is negative inside an object. A ball is the simplest one:

```c
S f4 ball(V p, float x, float y, float z, float r) { return len(off(p, x, y, z)) - r; }
```

**Raymarching** uses that answer to find what a pixel sees. Start at the camera and ask for the distance. Nothing can be closer than that, so it is safe to step that far along the ray. Repeat until the distance is almost zero (a hit) or the ray has gone 90 units (sky):

```c
while (steps--) {
  f4 d = m(mad(o, rd, t));                    // distance at the current point
  live &= (d > .0012f * t) & (t < FAR);       // still flying?
  if (!any(live)) break;                      // all four pixels are done
  t = sel(live, t + d, t);
}
```

Distances combine easily:

- `min(a, b)` is both shapes together, and `max(a, -b)` cuts `b` out of `a`.
- `smin` is a minimum with a rounded seam, so an arm grows out of a shoulder instead of being stuck on.
- `fr(x)` or `x - rnd(x)` folds space, so one shape repeats forever at no extra cost.
- Adding a little sine or noise to the distance gives folds, wool or straw.

After such tricks the result is no longer an exact distance, and rays could step through a surface. That is why many `map` functions multiply their result by something like `.75f`: shorter, safer steps.

### Materials, and a trap

`PUT(d, e, m)` merges shape `e` into the scene distance `d` and, where `e` is nearest, stores material number `m` in the global `M`. `palette()` turns the number into a colour.

Because `M` is a global, *every* call to `map` overwrites it, including the calls made for shadows and normals. Scenes therefore call `map` once more at the hit point and copy `M` right away. That is what this odd-looking line is for:

```c
f4 e = map_nativity(p); (void)e;
f4 m = M;
```

### Making it fast

- **Cone march.** Before drawing an 8x8 block of pixels, `render` marches one thick ray, a cone that covers the whole block. All 64 pixels then start from where the cone first came close to something, skipping most of the empty space.
- **Bounding spheres.** `NEAR(p, x, y, z, r, d, ...)` runs its body (a whole person, say) only if at least one of the four points is close to a sphere around it. Otherwise it uses the distance to the sphere. Without it, every step would evaluate every figure.

### Light

The 3D scenes share these helpers in [main.c](../src/main.c):

- **`normal`** finds which way a surface faces by sampling the distance at four points around the hit.
- **`shadow`** marches from the surface towards the light. If the ray only just misses an object, it returns a value between 0 and 1, which gives soft shadow edges.
- **`ao`** (ambient occlusion) checks a few points above the surface. If they are nearer to something than expected, the spot is in a corner and gets darker.
- **`glow`** adds the haze around a light. The light scattered along a ray past a point source has an exact formula with two arctangents, so no marching is needed.
- **`stars`** divides directions into small cells and puts a twinkling dot in the few cells with a high hash.

Another recurring term is **rim light**: `sat(1 + dot(n, rd))` is largest where a surface turns away from the viewer. It outlines dark figures against a dark background.

### The shared cast

[figures.c](../src/figures.c) holds the figures that several scenes reuse:

- **`figure`** is every 3D person in the demo apart from the Child. It is a tapered capsule for the robe (with sine folds), arms joined by `smin`, a hollowed ball as a hood, a plain face and an optional halo. Robe and veil materials are parameters. `kneel` sinks the figure and adds folded legs behind. Leaving faces blank keeps the figures statue-like and small in code.
- **`beast`** is one animal described by a table of ten numbers. The rows are ass, ox, camel and sheep. A camel also gets a hump, a sheep gets wool, and the ox gets horns instead of ears. `walk` swings the legs, and a negative value lays the animal down.
- **`manger`** is the trough, the straw and the swaddled Child.
- **`rose`** and **`flare`** draw the rose window and the star, in 2D.

## 3. The scenes

Every scene fills in one row in [scenes.c](../src/scenes.c):

| Function | Runs | Job |
|---|---|---|
| `setup` | at every `render` or `composite` call | camera, animation values, god-ray position |
| `map` | many times per pixel | the distance field, or 0 for a purely 2D scene |
| `shade` | once per four pixels | the colour, from ray direction and distance |
| `over` | once per band | extra light drawn on top (only Gloria uses it) |

In 2D scenes `shade` gets the pixel position instead of a ray: `y` runs from -1 to 1 and `x` from about -1.78 to 1.78.

Colours are *linear light* and may be far brighter than 1. Bright values are what later bloom.

### Advent wreath (0:00)

![Advent wreath with four burning candles](images/advent.jpg)

Source: [scene_advent.c](../src/scene_advent.c)

**Shapes.** The wreath starts as a torus (a ring). The needles come from two sets of sine ridges that run around the ring in opposite directions and are pushed into its surface, plus some noise. This is only computed close to the wreath. The berries are a single ball: the angle around the ring is rounded to the nearest of 18 positions, so one ball appears 18 times, and a hash varies each one slightly. The candles are one cylinder mirrored with `ab(p.x)` and `ab(p.z)`.

The material is then chosen by position, so that the third candle is rose, as on Gaudete Sunday:

```c
M = sel(k, sel((p.x < 0) & (p.z < 0), F(12), F(11)), M); // Gaudete: the third is rose
```

**Light.** The candles light up at 3, 9, 15 and 21 seconds, halfway through each of the first four six-second phrases of the chant. `lit[i]` ramps up and then flickers with two sines. Each lit candle is a real light source with its own shadow, so this scene does more shadow work as it goes on.

**Wax and flames.** Wax near a flame gets extra light regardless of its direction, which looks like light shining through it. The flames are not in the distance field. The shader finds where the ray passes closest to the wick and draws a soft blob there that narrows towards the top. `glow` adds the halo.

**Camera.** It starts close to the first candle, then pulls back and circles as more light up.

### Annunciation (0:36)

![Stained-glass window showing Gabriel, Mary and the dove](images/annunciation.jpg)

Source: [scene_annunciation.c](../src/scene_annunciation.c)

This scene is flat, so it needs no raymarching and is the cheapest to draw.

**The picture** is a table called `art`. Each row is a capsule (a line with a radius at each end) and a colour, with coordinates in hundredths stored as single bytes. Rows are painted in order, later ones on top. Gabriel, the lily, Mary and the dove are 33 rows.

`pane` does two things: it colours the pixels inside the shape, and it remembers the distance to the nearest outline in `lead`. Drawing dark lines where `lead` is small gives the lead strips between the pieces of glass for free.

**The shards** are a Voronoi pattern. Every grid cell has one randomly placed point, and each pixel belongs to its nearest point. The difference between the nearest and second-nearest distance is close to zero along the border, which gives the cracks. Each shard also has an `id`, so it can have its own delay, brightness and starting offset:

```c
f4 a = L * .32f - h * 1.7f - .1f, in = sst(0, .6f, a), flash = sat(1 - ab(a - .5f) * 3);
V p = v3(x + (1 - in) * (h2 - .5f), y + (1 - in) * (h - .2f), F(0));
```

`in` goes from 0 to 1 as a shard arrives. Until then the shard looks up the picture at a shifted position, so its piece of the image slides into place, with a flash of light.

**The surroundings.** `lancet` is the distance to a pointed arch, used for all three windows. Below the floor line the coordinates are flipped and disturbed by stretched noise, so the same code draws the reflection. The light streaming from the dove comes from the compositor's [god rays](#god-rays).

### Road to Bethlehem (0:56)

![Joseph leading Mary on the donkey, with Bethlehem on the horizon](images/road.jpg)

Source: [scene_desert.c](../src/scene_desert.c), functions ending in `_road`

**Desert.** `dune` adds a few slow sine waves to get a height. The SDF is simply the point's height above that, times a safety factor. A finer sine adds wind ripples. The dunes are flattened near `z = 0`, where the travellers walk.

**Movement is faked.** The travellers stay where they are and the dunes slide past, by adding `mv = L * .75f` to the dune coordinates. The donkey's legs swing, and Mary and Joseph bob slightly.

**Sky.** `desert_sky`, shared with the Magi scene, layers a gradient, the stars, a faint Milky Way (`fbm` within a soft band) and the star.

**Bethlehem** isn't 3D. The horizon is cut into narrow columns and each gets a random height, tallest in the middle of the town. Some get a dome. Lit windows are cells of a finer grid with a high enough hash. The bottom of the town fades into the sky colour, so it seems to stand in haze.

**Light.** The key light comes from the direction of the star, so shadows fall towards the viewer. A weak blue light fills them, and rim light picks out the edges.

### Gloria (1:16)

![Angels made of light over the shepherds](images/gloria.jpg)

Source: [scene_gloria.c](../src/scene_gloria.c)

This is two pictures in one: a raymarched field with shepherds and sheep, and 16,800 particles forming seven angels on top.

**Building an angel.** Each angel has 2,400 particles. A particle's number decides which part of the body it belongs to, and hashes of the number decide where in that part it sits:

| Share | Part | Shape |
|---|---|---|
| 28% | robe | a widening cone that sways at the hem |
| 52% | wings | feathers hanging from an arched arm; the arch moves to flap |
| 8% | head | a small sphere |
| 7% | halo | a flat ring |
| 5% | trumpet | a line, wider at the end |

**Arrival.** `kk` runs from 0 to 1 for each particle, at slightly different times. It blends from a wide spiral around the light to the particle's place in the angel. No positions or speeds are stored between frames, so the swarm can still be drawn at any time `t`.

**Drawing.** `project` converts a 3D point to pixels, and `splat` adds a small soft disc of light there. Overlapping discs add up, so dense areas glow.

`setup` runs again for every band, which would repeat all this work. The `NEW_FRAME` macro remembers the last `T`, and the particles are only recomputed when it changes.

**Sky.** The burst is made of clouds from `fbm`, a falloff around the centre, and rays. The rays are noise sampled by *direction* from the centre, so each one keeps its brightness all the way out. Everything pulses with `beat`.

This is the most expensive scene, at roughly 130 ms per frame on one thread.

### Nativity (1:40)

![The Holy Family in the stable, lit by the Child](images/nativity.jpg)

Source: [scene_nativity.c](../src/scene_nativity.c)

**Shapes.** The whole shared cast is here: Mary, Joseph, a shepherd, the ox, the ass and a lamb around the manger, each inside its own `NEAR` sphere. In the stable, the posts are mirrored left and right, the rafters repeat along the roof, and the planks are grooves cut by a repeating distance. The window is a box subtracted from the back wall.

**The Child is the light.** Theologically and technically, the main light source is in the manger:

```c
V l = sub(vf(-.05f, LY, .1f), p); f4 d2 = dot(l, l), dist = sq(d2);
...
f4 sh = shadow(map_nativity, mad(p, n, F(.01f)), l, dist - .3f, 9);
```

The light point floats just above the Child, and the shadow ray stops `.3` before reaching it. Otherwise the Child and the straw would block their own light. Brightness falls with distance, so the faces glow while the corners stay dark. `pulse` makes the light breathe slowly and grow stronger in the second half.

A faint blue light from above and in front keeps the shadows from going black. The warm haze is `glow` again. Where rays leave through the window they show the sky and the star, drawn as two exponential falloffs around a fixed direction.

**Camera.** One slow arc inwards, from 5.6 to 2.9 units away.

### Gifts of the Magi (2:08)

![Gold casket, censer and jar in front of the camel caravan](images/magi.jpg)

Source: [scene_desert.c](../src/scene_desert.c), functions containing `magi`

**Shapes.** The casket is a box with half a cylinder as its lid. The censer and the jar are *lathe* shapes: with `r = len2(q.x, q.z)`, the distance from the vertical axis, a 2D outline becomes a round object. The jar's outline is a few smoothsteps on top of each other. The censer's openings are cut using the angle around the axis. Behind them, three camels with riders cross the ridge, using `beast` and `figure`.

**Reflections.** For shiny materials only, the scene marches a second ray in the mirrored direction and lights whatever it hits:

```c
V r = mad(rd, n, -2 * dot(rd, n)), o = mad(p, n, F(.02f));
f4 s = march(map_magi, o, r, F(.03f), 36);
```

If the ray hits nothing, it shows the sky plus an artificial bright spot that acts as a studio light. Gold tints its reflection and keeps little colour of its own, which is what makes it look like metal. The jar and the gems use the **Fresnel effect** instead: weak reflections face-on and strong ones at the edges.

**Cloth pattern.** The trim and lozenges are painted on by position in `magi_lit`. They are not part of the shape.

**Incense.** The smoke is a flat sheet standing at the censer. The shader finds where the ray crosses it and draws a wavering column of upward-moving `fbm`.

### Cathedral (2:24)

![Flight through the Gothic nave, with light through the windows](images/cathedral.jpg)

Source: [scene_cathedral.c](../src/scene_cathedral.c)

**Carving.** Here the *empty space* is modelled. `arch` is negative inside a pointed arch. The nave, the cross vaults, the arcade and the side aisles are four such arches. Their minimum is all the open space, and negating it turns everything else into stone:

```c
f4 d = -mn(mn(a1, a2), mn(a3, a4)) - groin;
```

Ribs and groins are small ridges added to these distances. The line `zc = p.z - 4 * rnd(p.z * .25f)` repeats everything every four units, so the whole building costs as much as one bay. Only the altar, the candles and the monstrance at the end are single objects.

**Windows.** `glass(y, z, s)` returns the colour of the upper windows at a point on the side wall: a hash picks each pane's colour, and the arch shape limits it.

**Sunbeams.** The sun direction is constant, so there is no need to march a shadow ray. `sun` slides the point along that direction to the left wall and looks up the colour there. The surface shader uses it to put coloured patches on floor and piers. The shafts in the air take 20 samples of the same function along each view ray:

```c
for (int i = 0; i < 20; i++, u += dt) sc = add(sc, sun(mad(ro, rd, u), 6));
```

The starting offset differs per pixel and per frame. That turns the banding you would get from only 20 samples into fine noise.

**Floor.** The polished floor marches a mirrored ray, as with the gifts, and disturbs it slightly with noise.

**Finish.** The rose window glows on the end wall, and `project` gives its position on screen to the god rays. The camera sways and rolls during the flight and settles before the altar.

### Finale (2:48)

![The star as a cross of light over a snowy church](images/finale.jpg)

Source: [scene_finale.c](../src/scene_finale.c)

This scene is 2D and works like a stage set, painted from back to front.

**The star** is `flare`: thin vertical and horizontal streaks, two diagonal ones and a round core. Each streak is bright in inverse proportion to the distance from its axis. The `cross` parameter moves from 0 to 1 between seconds 1 and 7 of the scene. It fades the diagonals, shortens the arms and lengthens the lower beam until the star is a cross.

**Hills.** There are three layers, each with an `fbm` skyline. Each is brighter than the one behind it.

**The church** is drawn just before the front hill, which then covers its base. It is built from 2D rectangles: nave, roof, tower, spire and cross. The small rose window is the cathedral's `rose` function at about 1/28 size. `CHURCH` sets its horizontal position.

**Snow.** There are six grids of cells that move down at different speeds. About 40% of the cells contain a flake at a random position. Finer grids give smaller, dimmer flakes, which look further away.

## 4. Post-processing and text

Everything here runs in `composite` ([post.c](../src/post.c)), once per frame, on one worker. It takes only about 4 to 6 ms, so it isn't split into bands.

Bands arrive as the square root of the light, in 16 bits. The square root gives dark tones more precision, where the eye notices steps most, and still leaves room for light values up to 60.

The steps, in order:

1. Square the values to get linear light back.
2. Draw the [text](#text) into the picture, so that it also glows.
3. Make a copy at a quarter of the width and height for bloom and god rays.
4. God rays, if the scene asks for them.
5. Blur the small copy twice: a narrow blur, then a wide one.
6. Add bloom, god rays and flash, then apply fades, vignette and tone mapping.
7. Smooth jagged edges, add grain and write 8-bit pixels.

### Bloom

Bright light spills over in cameras and eyes. To imitate it, the two blurred copies are added on top of the picture at 22% and 28%. Working at quarter size makes the blur 16 times cheaper, and nobody can tell, because the result is soft anyway. Each blur is done along the rows and then along the columns, which is much less work than a square filter.

### God rays

A scene sets a screen position (`rayx`, `rayy`) and a strength (`rayk`). For each small pixel, the compositor walks 26 steps towards that position and adds up everything brighter than a threshold, with nearer samples counting more. Bright spots smear outwards from the centre, and dark objects in front of them leave streaks of shadow. A random starting offset hides the steps.

### Tone mapping, fades and grain

**Tone mapping** squeezes unlimited brightness into the 0..1 range of a screen. The curve is a widely used approximation of the film industry's ACES look: it keeps mid-tones and rolls off highlights gently. The square root after it stands in for the screen's gamma curve.

`cutfade` dips to black around each scene change. The cut to Gloria is the exception: it has no dip, but a bright flash on the musical drop.

**Edge smoothing** finds pixels that stand out from their neighbours and mixes them with the most different one. It is a very small relative of FXAA.

**Grain** adds random noise of up to 2.5 levels either way. Besides looking like film, it hides the visible steps that 8-bit colour leaves in dark gradients.

### Text

Letters are pen strokes, not bitmaps ([font.c](../src/font.c)). Points are pairs of digits, for example `28` for x = 2, y = 8. Two points make a line, and more make a chain of quadratic curves:

```
"1:12 1252"    L: a stem from (1,10) down to (1,2), then a foot to (5,2)
```

Along each stroke, `stamp` prints a thin rectangle turned by 40 degrees, like a scribe's broad nib. That alone creates the thick and thin strokes of an uncial manuscript hand.

`pen` counts the letters written so far, nine per second, and the last letter is only partly drawn. This makes the text appear to be written live. The coverage goes into a separate buffer first, so overlapping stamps don't get brighter. It is then used twice: shifted, as a shadow, and in place, as gold with a moving sheen.

Only the letters A to Y exist, and J, K, Q and W are empty, because the Latin lines don't need them.

## 5. Music and synth

The whole soundtrack is [synth.c](../src/synth.c). It runs at 44.1 kHz and 120 BPM, which makes a bar exactly two seconds. That is why every scene starts on an even second: every cut lands on a bar line.

### The score

Notes are pairs of characters. The letter is the pitch in semitones, with `A` as middle C, and the digit is the length in eighth notes (`:` is 10):

```c
#define VENI1 "E2H2L2L2L2J1M1L1J1H:"     // Ve-ni, ve-ni Em-ma-nu-el ...
```

The carols are split into phrases, so that repeats are just the same macro again. Three tables describe the song:

- `melody`: the notes, for all melody instruments
- `chords`: one letter per half bar, which `cnote` expands to a bass note and three voices
- `mixer`: from which bar on which layers play

`tick` runs on every sixteenth note. It reads the tables, sets the pitch of each instrument and triggers drums and bells. Layers fade in and out over a fraction of a second, so changes in the `mixer` never click.

| Bars | Time | Scene | Tune | Texture |
|---|---|---|---|---|
| 0-17 | 0:00 | Advent | *Veni, veni Emmanuel* | drone and solo voice, then organ and choir |
| 18-27 | 0:36 | Annunciation | its refrain | organ, then arpeggio and a pulse |
| 28-37 | 0:56 | Bethlehem | no melody | arpeggio, building to a drum roll |
| 38-49 | 1:16 | Gloria | *Adeste Fideles* | full beat |
| 50-63 | 1:40 | Nativity | its refrain, then *Gaude* | choir and bells, no drums at first |
| 64-71 | 2:08 | Magi | second verse | lead synth |
| 72-83 | 2:24 | Cathedral | verse ending and refrain | everything |
| 84-91 | 2:48 | Finale | closing notes | pealing bells |

### The instruments

Each instrument starts from an oscillator: `osin` is a sine wave and `saw` a sawtooth, whose sharp edge is rounded to avoid harsh digital artefacts. `svf` is a filter that keeps the low frequencies or a narrow band.

| Instrument | How it is made |
|---|---|
| Choir | several slightly detuned saws through band filters at the **formants**, the resonances that make a voice sound like "aah" or "ooh"; the two lower ones drift slowly |
| Organ | sines at 1, 2, 3, 4, 6 and 8 times the note, like organ pipes of different lengths |
| Bells | sines at uneven ratios such as 0.5, 1.2 and 2.74; the high ones die away faster, and the 1.2 gives the minor-third sound of church bells |
| Pad, lead, bass | detuned saws through a low-pass filter; the bass filter closes after each note, giving a pluck |
| Arpeggio | **FM synthesis**: one sine bends the phase of another, for a bright attack that mellows |
| Kick | a sine that drops quickly in pitch |
| Snare, hi-hat, crash | noise with different decay times; the snare adds a low tone |

### The mix

Every instrument is sent to a dry and a wet pair of channels (left and right). The wet pair feeds the **reverb**, the classic Schroeder design: four parallel delay loops with slightly different lengths make a dense tail, and two all-pass filters smear it further. High frequencies fade faster in each loop, as they do in a stone building. The left and right lengths differ, which makes the space sound wide.

The arpeggio also goes through an echo that is three sixteenths long and bounces between left and right. On each kick the pad and bass get quieter for a moment (**ducking**), which gives the pumping feel of dance music. A soft limiter at the end rounds off peaks instead of clipping them.

## 6. Fitting into 64K

The limit is 65,536 bytes for the plain `.wasm`, and the build fails above it ([size.cmake](../cmake/size.cmake)). The current size is 62,563 bytes, of which 59,367 are code and only 2,697 are data. The first complete version was about 100 KB. These steps brought it down:

**The shrink pass.** SIMD code is full of constants like "0.5 in all four lanes", and LLVM writes each one out as an 18-byte `v128.const`. [shrink.mjs](../tools/shrink.mjs) rewrites it as a single number plus a "copy to all lanes" instruction, which takes 4 to 7 bytes. This works without fixing any addresses, because WASM jumps refer to blocks and not byte positions. The result is an ordinary WASM file, not a packed one. In the current build it replaces 1,238 constants and saves 13,796 bytes.

**Compiler settings** ([CMakeLists.txt](../CMakeLists.txt)). The code is built with `-Os`, link-time optimisation and `-ffast-math`. Automatic vectorising and loop unrolling are off, because both make code bigger and the hot code is already SIMD.

**Controlled inlining.** Tiny helpers are always inlined (`S`), since a call would be larger. Anything substantial that is used repeatedly is marked `NI`, never inlined. Marking `noise`, `figure`, `beast` and similar functions this way makes a big difference.

**Sharing and tables.** One `figure` and one `beast` populate four scenes. The window, the font, the animals and the score are data for small loops.

The largest functions at the moment are `audio_render` (7,063 bytes), `composite` (4,044) and `map_nativity` (2,763). Run `node tools/sizes.mjs` for the current list.

## 7. The player

**Workers.** [worker.js](../web/worker.js) is a single script for all three jobs: rendering bands, compositing and making the music. Each worker instantiates the module for itself. Its message handler starts with `await ready`, because messages can arrive before the module is instantiated. Safari does this, and the demo didn't start there without the wait.

**Frame pipeline** ([demo.js](../web/demo.js)). `request(t)` splits a frame into bands of 16 rows. `pump` gives each one to the least busy worker, at most two at a time, so a worker always has the next band waiting. When all bands of a frame are back, they go to the compositor. Buffers are *transferred*, not copied. At most three frames are in progress at once.

Bands must start at a multiple of 8 rows, because the cone march works in 8x8 blocks. Otherwise pixels could differ slightly between bands.

**Sound leads, picture follows.** The whole song is synthesised while the start screen is up. After that, the audio clock is the only clock. For each screen refresh the player asks for the frame at *current audio time plus the average time a frame takes*, so that it matches the sound when it appears. A slow machine shows fewer frames, but never drifts.

**Adaptive resolution.** The frame rate is measured every two seconds. Below 24 fps the picture drops from 640x360 to 480x270 and then to 320x180. It doesn't go back up. `?res=` turns this off.

**Seeking** restarts the audio at the new position and raises `epoch`, so that frames still being drawn for the old position are thrown away.

## 8. Tools and the preview image

All tools run in Node with no packages to install. They load the same `demo.wasm` as the page.

| Command | Use it to |
|---|---|
| `node tools/frame.mjs out.png 46 90` | look at single moments; several times make a contact sheet |
| `node tools/bench.mjs` | see the time per frame of each scene, on one thread |
| `node tools/bands.mjs` | check that a frame made of bands is identical to a whole one |
| `node tools/sizes.mjs` | see which functions take the most bytes |
| `node tools/wav.mjs song.wav` | export the music and see its loudness over time |
| `node tools/pitch.mjs song.wav` | compare the opening chant with the score |
| `node tools/browser.mjs 90 16` | play 16 seconds from 1:30 in headless Chrome; reports frame rate, sync and errors |
| `node tools/stills.mjs` | make the pictures in this guide again (needs `cjpeg`) |

`bands.mjs` is the one to run after changing a scene. It catches code that depends on an earlier frame, which looks fine in `frame.mjs` but shows up as horizontal stripes in the browser.

**The preview image** for link previews comes from the same sources, compiled with `PREVIEW` defined:

```sh
cmake --build build --target preview
```

That switch raises the maximum size to 2400x1260, takes more samples for bloom and god rays, turns the grain down and replaces all text with the title. [preview.mjs](../tools/preview.mjs) renders one frame of the finale, averages every 2x2 pixels into one for smooth edges, and saves `web/preview.jpg`.

## 9. Changing things

**After any change:** build with `./build.sh`, which also checks the size, then run `node tools/bands.mjs`. There are 2,973 bytes to spare at the moment.

**Text.** Edit `lines` in [font.c](../src/font.c). The numbers are start, end, height on screen and size. A line that is too wide shrinks to fit. For J, K, Q or W, first fill in the letter's empty slot in `glyphs`. Z has no slot, so add one at the end of both `glyphs` and `adv`.

**Colours.** `pal` in [main.c](../src/main.c) is shared by all scenes, so a change there shows up everywhere. All 16 entries are used up, because `palette` only looks at the lowest four bits.

**Timing.** Scene times are stored in three places, which must agree:

| Where | Unit |
|---|---|
| `scenes` in [scenes.c](../src/scenes.c) | seconds |
| `mixer`, `melody` and `chords` in [synth.c](../src/synth.c) | bars of 2 seconds, eighth notes, half bars |
| `lines` in [font.c](../src/font.c) | seconds |

`END` in [rt.h](../src/rt.h) is the total length. There are also a few fixed times in the code: the bars that trigger crashes and low bells in `tick`, the two risers in `audio_render`, and scene number 3 (Gloria), which gets the flash in [post.c](../src/post.c).

**A new scene** needs `setup_`, `map_` and `shade_` functions, a `DECL` and a row in [scenes.c](../src/scenes.c), and a higher `NSCENES` in [rt.h](../src/rt.h). For a 2D scene, use 0 as the map. Watch out for these:

- Use only `T` and `L` for animation. Never keep state from one frame to the next.
- Copy `M` immediately after calling `map`.
- Give `NEAR` spheres some room. If one is too tight, parts of the object get cut off.
- If surfaces show holes or speckles, multiply the distance by a smaller safety factor.
