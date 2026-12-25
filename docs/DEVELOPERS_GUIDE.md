# PHOSPHOR developer's guide

How each scene, effect and instrument in the demo works. It assumes you can read C++, but not that you
have written a demo before. For building and running, see the [README](../README.md).

- [Before you start](#before-you-start)
- [Timeline](#timeline)
- [Part 1: the oldschool half](#part-1-the-oldschool-half)
- [Part 2: the raymarched half](#part-2-the-raymarched-half)
- [Finishing touches on every frame](#finishing-touches-on-every-frame)
- [Soundtrack](#soundtrack)
- [Fitting into 64K](#fitting-into-64k)

Code excerpts are copied from the source. A line saying `// ...` marks left-out code.

## Before you start

**There is no drawing.** Nothing here plots lines or fills polygons. Each effect is a function that answers
one question: *what colour is the screen at this position, at this time?*

```
(u, v, t)  ->  colour
```

`v` runs from -1 (bottom) to 1 (top), `u` from about -1.78 to 1.78, and `t` is seconds since the start. An effect
never remembers the previous frame. That is why seeking works, and why Web Workers can each render different rows
of the same frame.

**Four pixels at a time.** `f4` holds four floats, one for each of four neighbouring pixels, and `v3` holds
three `f4`s: four 3D vectors or colours. Read `f4` as "a float" and the code makes sense. The one difference is `if`:
four pixels can disagree, so both sides are computed and `sel(mask, a, b)` picks per pixel.

These small helpers from [simd.h](../src/simd.h) appear everywhere:

| Helper | Meaning |
|---|---|
| `sat(x)` | limit to 0..1 |
| `mix(a, b, k)` | blend from `a` to `b` as `k` goes from 0 to 1 |
| `smooth(a, b, x)`, `step01(a, b, x)` | soft step: 0 at `a`, 1 at `b`. `smooth` takes one float, `step01` four |
| `vfract(x)` | the part after the decimal point, which makes anything repeat |
| `hash(x, y)` | a random-looking but fixed number for a grid cell |
| `noise(x, y)` | smooth random hills |
| `pal(x)` | a looping rainbow: three cosines, one each for red, green and blue |
| `kick_env(t)` | 1 when a kick drum hits, then fades. This makes pictures pulse with the music |

In the code, `l` is usually the local time: seconds since the scene began.

## Timeline

Scene times are constants in [timeline.h](../src/timeline.h). The music runs at 120 beats per minute, so a beat is
0.5 s and a bar is 2 s.

| Time | Scene | Function |
|---|---|---|
| 0–8 s | [Power-on, boot text, starfield](#power-on-and-power-off) | `boot`, `stars` |
| 8–24 s | [Copper bars, plasma, logo, scroller](#copper-bars) | `copper`, `plasma` |
| 24–32 s | [Rotozoomer](#rotozoomer) | `roto` |
| 32–40 s | [Tunnel](#tunnel) | `tunnel` |
| 40–48 s | [Metaballs](#metaballs) | `meta` |
| 48–56 s | [Glenz object](#glenz-object) | `glenz` |
| 56–64 s | [The room](#the-room) | `room` |
| 64–88 s | [Neon city](#neon-city) | `city` |
| 88–108 s | [Temple](#temple) | `temple` |
| 108–120 s | [Core](#core) | `core` |
| 120–128 s | [Greetings and power-off](#greetings) | `greets` |

# Part 1: the oldschool half

All of this is in [oldschool.cpp](../src/oldschool.cpp). The function `oldschool()` selects the effect by time and
wraps it in a "1990s home computer" look:

- **Big pixels.** `u` and `v` are rounded to a 320x180 grid before the effect sees them.
- **Few colours.** Each channel is cut to 32 levels. *Ordered dithering* hides the bands: a small repeating pattern
  is added before rounding, so neighbouring pixels round in different directions.
- **Scanlines.** Every virtual row is darker in one half.

```cpp
  u = (vfloor(u * 90.f) + .5f) * (1 / 90.f);
  v = (vfloor(v * 90.f) + .5f) * (1 / 90.f);
```

### Power-on and power-off

![Boot screen](images/boot.jpg)
![Power-off](images/power-off.jpg)

An old tube opens as a bright line that unfolds into a picture, and collapses to a line and then a dot. Two numbers
describe that: `open` (height) and `wide` (width), both 0 to 1. Dividing the coordinates by them squeezes the
picture, and everything outside is black:

```cpp
  v = v / minf(open, 1); u = u / maxf(wide, .004f);
  i4 off = (vabs(v) > 1.02f) | (vabs(u) > 1.8f);
```

While the picture is squeezed, a greenish-white glow is added.

**Boot text.** `boot()` has a budget of characters that grows with time, 42 per second. Each line shows as many
characters as the budget allows, then subtracts its length and passes the rest on. The cursor sits where the budget
runs out.

**Drawing text.** `text()` turns a position into a character number (`x / 8`) and a pixel inside that character, then
looks up one bit of the 8x8 font in [font.h](../src/font.h). To scale, bend or rotate text, change the coordinates
you pass in.

*Try changing:* the lines in [text.h](../src/text.h), or the typing speed `42`.

### Starfield

![Starfield](images/stars.jpg)

There is no list of stars. Fourteen transparent layers slide towards the viewer. Each layer is a grid, and `hash`
decides whether a cell has a star and where in the cell it sits.

```cpp
    float z = fract(i / 14.f - t * .22f), k = z * 9 + .4f;
    f4 x = u * k + i * 17.3f, y = v * k + i * 9.1f, fx = vfloor(x), fy = vfloor(y);
```

`z` is the layer's distance, falling from 1 to 0 and then starting again. A far layer has a large `k`, which shrinks its
grid. As `z` falls the grid grows, so its stars drift outwards. Layers fade in when far away, and fade out again just
before they reach the viewer, so the restart is not visible.

*Try changing:* speed `.22f`, or the share of filled cells through `h2 > .8f`.

### Copper bars

![Copper bars and scroller](images/copper.jpg)

On the Amiga, the "copper" chip could change colours while the screen was being drawn, which gave smooth horizontal
bars almost for free. Here each of nine bars is a curve across `v`:

```cpp
    f4 d = vabs(v - .1f - .62f * sinf_(t * 1.9f + i * .33f)) * 13.f;
    f4 k = sat(1.f - d * d);
```

`d` is the distance to the bar's centre and `1 - d*d` makes it look round. A white highlight is added where `k` is above
0.75. All bars follow the same sine wave with a small delay (`i * .33f`), which produces the snake-like motion.

**Logo.** The title in 4x letters. Each row is shifted sideways by a sine of its height, and the shift grows on every kick.
The metal look is two vertical colour gradients that meet at a hard horizontal line, plus a shadow: the same text
drawn darker with an offset.

**Sine scroller.** Moving text is only `x` plus time. Adding a sine of `u` to `y` makes it ride a wave:

```cpp
  f4 sx = (u - 1.8f) * k + l * 100.f, sy = 4.f - (v + .62f + vsin(u * 2.6f + t * 3) * .14f) * k;
```

*Try changing:* `* 100.f` is the speed in font pixels per second. If you lengthen the text, raise it, or the scene ends
before the text does.

### Plasma

![Plasma](images/plasma.jpg)

The plasma is dim behind the copper bars and takes over at 16 s. It adds four sine waves running in different directions
(across, up, diagonally, and in circles around a moving point) and uses the sum as a palette position:

```cpp
  f4 a = vsin(u * 2.3f + t) + vsin((v * 2.f + t) * 1.3f) + vsin((u + v) * 1.9f + t * .7f);
  // ...
  return pal(a * .17f + t * .06f, 0, .22f, .55f);
```

*Try changing:* `.17f` sets how many colour bands you see. The last three numbers shift red, green and blue, which
changes the whole palette.

### Rotozoomer

![Rotozoomer](images/rotozoomer.jpg)

An endless tiled image that rotates and zooms. The trick is to leave the image alone and transform the *question*: rotate and
scale the screen position, then ask which tile it landed in.

```cpp
  rot(x, y, a);
  x = x * z + l * .3f; y = y * z;
  f4 cx = vfloor(x), cy = vfloor(y), lx = x - cx, ly = y - cy;
```

`cx, cy` say which tile, and `lx, ly` where inside it. The pattern in the tiles is the classic *XOR texture*: the bitwise XOR of
the integer x and y coordinates, which gives nested squares for one instruction (`xortex()`).

*Try changing:* `z` is the zoom. It must stay above zero on every kick, or the image turns inside out.

### Tunnel

![Tunnel](images/tunnel.jpg)

This also remaps coordinates, and there is no 3D in it. Looking down a pipe, things near the centre of the screen are far away, so
depth is one divided by the distance from the centre. The angle says which side of the wall you see.

```cpp
  f4 r = vsqrt(u * u + v * v) + .02f, d = .6f / r;
  f4 a = vatan2(v, u) * (1 / TAU) + d * .06f * sinf_(l * .7f) + l * .05f, z = d + l * 2.2f;
```

The pair (`a`, `z`) is then a position on the unrolled wall, coloured with the XOR texture. Adding time to `z`
flies forward, and adding some depth to the angle twists the pipe. The centre is darkened, because there the pattern becomes
smaller than a pixel. A pink ring runs along the wall on every beat.

*Try changing:* the twist `.06f` or the speed `2.2f`.

### Metaballs

![Metaballs](images/metaballs.jpg)

Seven moving points each radiate a field that weakens with distance squared. The shape is wherever the sum exceeds about 1,
so blobs bulge towards each other and merge.

```cpp
    f4 q = (.055f + .012f * i + .03f * kick_env(t)) / (x * x + y * y + .008f);
    s = s + q; gx = gx + x * q * q; gy = gy + y * q * q;
```

`gx, gy` collect the *gradient*, the direction in which the field falls fastest. Near the edge it points outwards, just like the
surface direction of a solid ball there. `dome` flattens it towards the middle, and the result is lit as if it were 3D.
The stripes in the background are contour lines of the same field.

*Try changing:* `.055f + .012f * i`, the size of each ball.

### Glenz object

![Glenz object](images/glenz.jpg)

"Glenz" vectors were see-through objects in two alternating colours. This one is a *tetrakis hexahedron*, a cube with a low pyramid
on each side, 24 faces in all.

It is computed exactly, one ray per pixel. A convex solid is the space between pairs of parallel planes, 12 pairs here. For each
pair, find where the ray enters and leaves. The ray is inside the solid between the **last entry** and the **first exit**:

```cpp
    f4 mid = -no * inv, near = mid - h * ad, far = mid + h * ad;
    f4 lit = vabs(nd) * .22f;
    i4 m = near > tn; tn = sel(m, near, tn); cn = sel(m, F(odd), cn); ln = sel(m, lit, ln);
    m = far < tf; tf = sel(m, far, tf); cf = sel(m, F(odd), cf); lf = sel(m, lit, lf);
```

If `tn < tf`, the ray hit. Because the loop finds both the front and the back face, transparency costs nothing extra: add the two
colours. The face directions are the arrangements of (0, 1, 2) with either sign. Whether an arrangement is an even or odd permutation (`odd`)
gives neighbouring faces opposite colours.

Instead of rotating the object, the code rotates the ray, which looks the same and is cheaper.

*Try changing:* the `red` and `white` colours, or the three rotation speeds in the `rot` calls.

### Greetings

![Greetings](images/greetings.jpg)

The starfield again, with time running backwards so the stars recede, and the list from [text.h](../src/text.h) scrolling up. Text
fades at the top and bottom edges.

*Try changing:* the names. Lines hold up to 20 characters. If you add lines, increase the scroll speed `.74f`, so the last one
arrives before the power-off at 126.6 s (`T_OFF`).

# Part 2: the raymarched half

Everything here is in [scenes3d.cpp](../src/scenes3d.cpp), using helpers from [march.h](../src/march.h).

### Raymarching in one page

For each pixel, a ray leaves the camera. We need the first thing it hits. The scene is described by a **distance function**:
give it a point, and it returns the distance to the nearest surface. For a ball, that is
`length(p - centre) - radius`.

That distance is a safe step: nothing can be closer. So step that far, ask again, and repeat until the distance is almost zero.

```
camera o-----------(  )-----(   )---( )-()|  surface
        big steps in the open, small steps near things
```

```cpp
    f4 d = map(ro + rd * t);
    live &= d > t * .0012f + .0006f;
    t = sel(live, t + d * relax, t);
```

`ro` is the ray's origin, `rd` its direction and `t` the distance travelled. The accepted error grows with `t`, because far-away
pixels cover more space.

Distance functions are easy to combine:

| To get | Write |
|---|---|
| both objects | `vmin(a, b)` |
| `a` with `b` cut out | `vmax(a, -b)` |
| a soft blend, like wax | `smin(a, b, k)` |
| rounded corners | `d - radius` |
| endless copies | repeat the coordinates before measuring |

The same function also provides the lighting:

| Helper | How it works |
|---|---|
| `normal` | The surface direction. Measures at four points around the hit; the way the distance grows is the way the surface faces |
| `shadow` | Walks towards the light. A blocked path is dark; a near miss gives a soft edge |
| `occlusion` | Steps a little away from the surface. If the distance grows less than it should, we are in a corner, so it darkens |

Each scene has a `...Map` struct with its distance function, a function that colours the hit point, and a camera path in `setup3d()`.
Colours may go far above 1 here. `tone()` compresses them to the screen's range at the end, much as film does.

## The room

![The room](images/room.jpg)

This is the twist: the first half was running on a monitor. There is no recording and no texture. The monitor's glass calls `oldschool()`
for the point the ray hit, so the glenz object keeps playing without a cut.

**Hiding the join.** At 56 s, the full-screen effect has to be replaced by a 3D room without anyone noticing. The glass is 2 units
high and the lens has a focal length of 1.6. A camera exactly 1.6 units in front of it sees precisely the glass:

```cpp
    look(k * (2.1f + .8f * sinf_(l * .5f)), k * 1.0f, 1.6f + k * 5.4f - in * 1.2f, 0, -.35f * k, -10 * (1 - k), 0, 1.6f);
```

`k` is 0 at the start, 1 when pulled back, and 0 again for the dive. If you change the focal length, change the first `1.6f` with it, or the
picture will jump.

**Objects.** All are rounded boxes, except for the mug: a hollow cylinder with a ring for a handle. The monitor is a box with a smaller box cut out. The
keyboard has one key, repeated by snapping coordinates to the nearest key position:

```cpp
    f4 kx = p.x - clamp(vround(p.x * 5.f) * .2f, -1.4f, 1.4f), kz = p.z - 2.3f;
```

**Light.** One purple-pink light in front of the glass stands in for the glow of the picture. A blue-violet one behind the
monitor lights the wall.

**Reflection.** The glossy desk needs no second march. The mirrored ray is intersected with the flat glass by a division, and if it lands inside
the screen area, `oldschool()` is called again. Reflections get stronger at shallow angles, as on real surfaces (the *Fresnel effect*).

*Try changing:* the wood is `noise` stretched along x; see the `desk` line. Light colours are `lc` and the `V(.35f, .12f, 1)` of the LED strip.

## Neon city

![Street level](images/city-street.jpg)
![From above](images/city-above.jpg)

**An endless city from one building.** Space is divided into 4x4 cells with one building each. `hash` of the cell number
gives its width and height. Cubing the random number makes most buildings low and a few very tall:

```cpp
    f4 a = hash(ix, iz);
    w = .85f + .4f * hash(ix + 57.f, iz);
    h = 1.6f + 9.f * a * a * a + sel(vabs(ix + .5f) > 1.f, F(1.5f), F(0));
```

**The trap.** The function only knows the building in its own cell. A taller neighbour could be closer than the distance it returns, and the ray
would jump straight through it. So steps are limited to the nearest place where a neighbour's wall *could* be:

```cpp
    return vmin(d, CELL / 2 - vmax(ax, az) + (CELL / 2 - 1.25f));
```

`1.25f` is the widest a building can be (`.85 + .4`). If you make buildings wider, change it here too, or holes appear.

**Windows** are not geometry. `facade()` splits the wall into a grid and `hash` decides which windows are lit. Far away,
windows would be smaller than a pixel and flicker, so `lod` blends them to their average brightness.

**Wet street.** The ground is flat, so the ray's hit point is one division. From there a mirrored ray is marched through the city again. `noise`
tilts the mirror slightly for ripples, and a second `noise` makes puddles that reflect more strongly.

**Traffic** is painted on the road: two bright dots with a fading trail, moving through a repeating coordinate. Each lane has its own offset,
white coming towards you and red going away.

**Sky.** `dusk()` blends gradients by height, then adds the sun: a circle with stripes cut out that get thicker towards the bottom.
`haze()` blends distant things into the sky colour, which gives depth and hides where the city ends.

**Camera.** It flies along x = 0, a cell border, so it is always above a street and can't hit a building.

*Try changing:* `9.f` for the tallest towers (the marcher ignores everything above height 15), or `.015f` in `haze()` for thicker air.

## Temple

![Temple](images/temple.jpg)

The architecture is a *Menger sponge*, a fractal: take a block, drill square tunnels through it along all three axes, then do the same at a
third of the size, and again. Four rounds are enough at this resolution.

```cpp
      k *= 3;
      d = vmax(d, (vmin(vmax(x, y), vmin(vmax(y, z), vmax(z, x))) - 1.f) * (1 / k));
```

Coordinates repeat within each round, so one set of tunnels becomes endlessly many. A point is in a tunnel when at least two of its three
coordinates are near a cell edge; the `min` of `max` pairs says exactly that. `vmax(d, ...)` cuts the new tunnels out of what was left. The camera flies
down one of the largest tunnels, and space is twisted slowly along the way.

**Light.** A glowing orb flies ahead of the camera and is the only real light source, with soft shadows. A faint blue from above and purple from below
keep the dark sides readable.

**Light shafts.** Dusty air glows where light reaches it. Nine points along each ray are tested, with five samples from each towards the orb:

```cpp
    for (int j = 1; j < 6; j++) { v3 e = q + D * F(j * .155f); vis = vmin(vis, called<TempleMap>(e.x, e.y, e.z)); }
    sum = sum + sat(vis * 14.f) / (dot(D, D) + 1.2f);
```

Nine samples would show as stripes, so `dither` shifts them by a random amount per pixel. Stripes turn into fine grain, which the eye forgives.

**Blue bands** run down the tunnel. They only show in dark corners and holes, as found by `occlusion`, so they seem to glow from inside the holes.

This is one of the two most expensive scenes, along with the core. *Try changing:* 4 rounds to 3 for speed, or the twist `.22f`.

## Core

![Core](images/core.jpg)

**The blob** is a ball whose radius is disturbed by three multiplied sine waves, joined with five orbiting balls through `smin`:

```cpp
    f4 d = r - 1.05f - amp * hotsin(p.x * 4.f + T * 2.1f) * hotsin(p.y * 4.f + T * 1.7f) * hotsin(p.z * 4.f);
    for (auto &b : blob) d = smin(d, len(p - V(b[0], b[1], b[2])) - .34f, .7f);
```

`amp` jumps on every kick. Disturbing a distance function makes it inaccurate: it can claim more free space than there is. That is why the
map multiplies this value by `.7f` and takes shorter steps.

**Twelve pillars for the price of one.** Mirror the floor plane along both axes, then along the 45-degree and 15-degree lines. Any point ends up in the same
narrow wedge, so a single box appears twelve times. This trick is called *folding*.

**Mirrors.** `core()` marches a second time from the hit point in the mirrored direction and shades what it finds. A third bounce would be too slow,
so it only looks up the background colour, `core_sky()`. A bright patch overhead in that background is never seen
directly. It is there to give the metal its white highlights, like a softbox in a photo studio.

**Aliasing.** The pillars' lights reflected in the curved metal are smaller than a pixel and used to appear as white dots. The `lod` argument of `core_shade()`
replaces them with their average brightness in those reflections.

**Beat ring.** On the floor, `wave` is a circle that expands from the centre once per beat and lights up the grid.

*Try changing:* `.7f` in `smin` for more or less gooey joins, or the colours in the `pal` call.

# Finishing touches on every frame

`post()` in [post.cpp](../src/post.cpp) runs once on the complete picture:

1. **Captions**, such as the title over the city, each with a drop shadow.
2. **Bloom**, the glow around bright things. While rendering, each pixel stores how much it glows in the otherwise unused alpha channel. Those pixels are
   shrunk to a quarter of the size, blurred twice (narrow, then wide) and added back.
3. **Vignette** (darker corners) and **film grain**.
4. **Flashes and fades** at scene changes. The `CUT` list flashes white, `dips` fades through black.

# Soundtrack

[synth.cpp](../src/synth.cpp) contains the synthesizer and the music. There are no recordings. `audio_render()` works out one sample at
a time, 44,100 per second, and adds up all instruments that play at that moment. The whole track is computed before the demo starts, in about half a second
on the machine it was developed on.

```
position -> bar, beat, 16th note -> drums, bass, pads, arpeggio, lead --+--> output
                                                 |                      |
                                                 +-> echo -> reverb ----+
```

### Notes

The key is A minor, with four chords of one bar each: Am, F, C, G. The music is stored in small tables: roots, chord notes, one bass pattern, one
arpeggio pattern, and a 64-step melody (`LEAD`, in 8th notes, where 0 means "keep holding"). Numbers are MIDI notes: 69 is the A at 440 Hz, and +12 is one octave.

The melody appears twice: as a thin game-console sound in the first half, and as a big synth lead in the second. It costs its 64 bytes once.

### Instruments

| Instrument | How it is made |
|---|---|
| Kick | A sine that falls quickly from a high pitch to 47 Hz, with a click of noise at the start |
| Snare | A short 185 Hz tone plus filtered noise. In the second half the noise is held, then cut off abruptly: the 1980s "gated" snare |
| Hi-hats | Noise with only the high frequencies left. The length decides between closed and open |
| Chip chord | One voice that switches between three notes 50 times a second, as on machines with too few channels |
| Saw bass | Two slightly detuned sawtooths and a pulse wave, through a filter that closes on each note |
| Pads | Nine sawtooths per side, three for each chord note, tuned slightly apart |
| Arpeggio | Pulse and sawtooth through a snappy filter, moving between left and right |
| Lead | Detuned sawtooths that slide between notes, with vibrato that sets in on long ones |

The kick's falling pitch is the least obvious formula. The *phase* is written directly, and the exponential adds many extra turns at the beginning:

```cpp
      float ph = 47 * tb + (4 + 5 * big) * (1 - expf_(-tb * 38));
```

**Oscillators.** A sawtooth jumps once per cycle. Computed naively, that jump creates harsh false tones (*aliasing*). `blep()` rounds off the two samples
around the jump, which removes most of them.

**Filter.** `Svf` is a state variable filter. One update gives the low, middle and high frequencies at once, and it stays stable while its cutoff moves.

### Arrangement

Instruments are switched on by bar number, counted from 0, with `in(bar, from, to)`. The end is not included.

| Bars | Time | What plays |
|---|---|---|
| 0–4 | 0–8 s | Tube hum, typing clicks, soft pads |
| 4–28 | 8–56 s | Kick, snare, chip bass. Chip chord from bar 6, hats from 8, melody from 12, saw bass from 16, pads fading in from 26 |
| 28–32 | 56–64 s | Drums drop out. Pads and arpeggio open up, snare roll in bar 31 |
| 32–44 | 64–88 s | Full synthwave, big lead from bar 36 |
| 44–54 | 88–108 s | Darker, with a sub drone. Drums at half speed until bar 52 |
| 54–60 | 108–120 s | Everything, with the lead an octave thicker |
| 60–64 | 120–128 s | Fade out, tube power-off |

### Effects

- **Ducking:** the bass, and in places the pads and other voices, get quieter on each kick and swell back. This gives the pumping feel (`duck`).
- **Echo:** three 16th notes long. Each side feeds the other, so repeats bounce left and right.
- **Reverb:** four parallel echoes of different, unrelated lengths per side, followed by two *all-pass* stages that smear them into a dense tail.
- **Soft clip:** `clip()` rounds off peaks at the output instead of cutting them.

### Keeping sound and picture together

Two things make the picture hit the beat:

- **A shared rhythm.** `kick_on()` in [timeline.h](../src/timeline.h) decides which beats have a kick, for the synth *and* for `kick_env()`, which drives the
  visuals. Change the pattern there and both follow.
- **A shared clock.** The page asks the audio system for the playback position and renders the picture for that moment. If rendering is slow,
  the frame rate drops but sync is kept.

If you move a scene, also check what is written as plain numbers in `synth.cpp`: the bar ranges, the `RISE` list (rising noise and crashes), and the smoothing times.

# Fitting into 64K

The limit is 65,536 bytes. The file is 59,710 bytes at the time of writing. The build prints the size and the largest functions, and fails when
the limit is exceeded.

### What takes the space

Code does, nearly all of it. The font, the tables and every text together are roughly 1.3 KB.

| Function | Bytes | Contains |
|---|---|---|
| `render` | 14,710 | The main loop, with `room`, `city`, `temple`, `core` and `setup3d` merged into it |
| `audio_render` | 8,996 | The whole synth |
| `oldschool` | 7,187 | Most first-half effects |
| `core_shade` | 2,493 | Core materials |
| `facade` | 2,100 | Building walls |

### How it went from 102 KB to 59 KB

The first complete build was 101,912 bytes. The compiler was *inlining*: pasting a function's body into every place that calls it. That is fast, but each
distance function is used about 15 times per scene.

| Step | Size |
|---|---|
| First build, everything inlined | 101,912 |
| One shared copy of each distance function, except in the main ray loop; most files optimised for size | 67,574 |
| Shared copies of `vsin`, `step01`, sky and material functions; all files optimised for size | 58,832 |

Later visual fixes brought it to 59,710. No content was removed. What makes this affordable is that the main ray loop, which calls the distance function most often, keeps its own inlined copy. Everything else goes through this one:

```cpp
template <class Map> static NOINLINE f4 called(f4 x, f4 y, f4 z) { return Map{}({x, y, z}); }
```

That means `normal`, `shadow`, `occlusion` and the light shafts.

### Rules for keeping it small

- **Choose the right marker.** `I` always inlines: use it for one-liners and inner loops. `SHARED` and `NOINLINE` keep one copy: use them for everything else.
- **`hotsin` or `vsin`?** They compute the same. `hotsin` is inlined, for distance functions only.
- **Generate instead of storing.** `hash`, `noise`, `pal` and `xortex` replace images.
- **Reuse.** The melody plays in both halves, the starfield opens and closes the demo, and the glenz effect is also the monitor's picture.
- **No standard library.** The build is freestanding, so `sin`, `exp` and `atan2` are short approximations in [simd.h](../src/simd.h). They are accurate enough for pixels and
  this music, but not for general use.
- **Big buffers are free, if they start at zero.** The frame buffer takes 3.7 MB of memory and no space in the file. Giving it initial values would store them all.
- **Look at the list after each change.** If a function you did not touch grew, something got inlined into it.

If the limit gets close, share more code first (for example, one reflection routine for several scenes), and only then cut content.
