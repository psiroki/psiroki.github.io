// All GLSL, for both the web version (js/shaders.js) and the native one (native/shaders.c).
// Positions are relative to the camera in x and z; y is the true height.
//
// The file is cut into named sections at the "//#" lines. The last one, PROGRAMS, says which
// sections make up each program's vertex and fragment shader. The loaders put "#version 300 es"
// first, then the numbers of the chosen quality level: LIGHTS per pixel (up to 8), TAPS
// (reflection samples to each side), RIPPLES (0 or 1) and PLAIN, which asks for simpler shading:
// the sum of 1 for the final pass, 2 for the ground and 4 for walls. Being constants, they leave
// the graphics chip nothing to check while running. RAW 1 leaves out the guards against invalid
// numbers, for finding out which devices need them.

//#HEAD
precision highp float; precision highp int; precision highp usampler2D; precision highp sampler2D;
layout(std140) uniform Frame {
  mat4 uVP;
  vec4 uCam;      // x, z: camera modulo 512 m; y: camera height; w: time
  vec4 uGrid;     // xy: camera relative to the light grid origin
  vec4 uHead;    // headlight position, w: strength
  vec4 uHeadDir;  // xyz, w: lightning
  vec4 uFog;      // rgb, w: density
  vec4 uView;     // x: view distance, y: 1 or -1 when mirrored, zw: target size
  vec4 uTail;     // tail light position, w: strength
  vec4 uCar;      // xy: heading as a direction, z: shadow strength
};
// The built-in smoothstep is undefined for falling edges (a > b), which are used throughout.
float ss(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }
#define smoothstep ss
// Rounding can push a base like 1 - dot(n, v) just below 0, where pow is undefined. Bloom would
// then spread a single invalid pixel over the whole screen.
#if !RAW
float pw(float a, float b) { return pow(max(a, 1e-6), b); }
#define pow pw
#endif
//#HASH
uint sq(uint p, uint s) {
  p *= 0xd2a80a3fu; p += s; p ^= p >> 9; p += 0xa884f197u; p ^= p >> 11; p *= 0x6c736f4bu;
  p ^= p >> 13; p += 0xb79f3abbu; p ^= p >> 15; p *= 0x1b56c4f5u; return p ^ (p >> 17);
}
vec4 rnd4(uint h) { return vec4(h & 255u, (h >> 8) & 255u, (h >> 16) & 255u, h >> 24) / 255.; }
float u01(uint h) { return float(h >> 8) / 16777216.; }
// Value noise that repeats every (mask + 1) lattice cells.
float pn(vec2 p, uint mask, uint seed) {
  vec2 f = floor(p), t = p - f; uvec2 a = uvec2(ivec2(f)), b = (a + 1u) & mask; a &= mask;
  t = t * t * (3. - 2. * t);
  uint s0 = sq(a.y, seed), s1 = sq(b.y, seed);
  return mix(mix(u01(sq(a.x, s0)), u01(sq(b.x, s0)), t.x), mix(u01(sq(a.x, s1)), u01(sq(b.x, s1)), t.x), t.y);
}
//#LIGHT
uniform usampler2D uCells; uniform sampler2D uLights;
vec3 skyBase(vec3 d) {
  float h = max(d.y, 0.);
  vec3 c = mix(uFog.rgb, vec3(.010, .012, .030), 1. - exp(-h * 5.));
  return c + uHeadDir.w * vec3(.35, .4, .6) * (.25 + h);
}
vec3 fogged(vec3 c, vec3 p) {
  vec3 v = vec3(p.x, p.y - uCam.y, p.z); float d = length(v);
  float thin = exp(-max(p.y, 0.) * .006);
  float a = 1. - exp(-d * uFog.w * mix(.45, 1., thin));
  a = max(a, smoothstep(.78, .98, length(p.xz) / uView.x));
  return mix(c, skyBase(v / d), a);
}
float spot(vec3 p, out vec3 L) {
  vec3 l = p - uHead.xyz; float d = length(l); L = -l / d;
  vec3 dir = l / d; float side = length(dir.xz) > 0. ? dot(normalize(dir.xz), normalize(uHeadDir.xz)) : 0.;
  float beam = smoothstep(.80, .985, side) * smoothstep(.10, -.03, dir.y - .01) * smoothstep(-.6, -.12, dir.y);
  return uHead.w * beam * 1500. / (d * d + 90.) * smoothstep(110., 40., d);
}
// Diffuse light arriving at p; the specular part is added to spec.
vec3 lit(vec3 p, vec3 n, vec3 v, float gloss, inout vec3 spec) {
  vec3 sum = vec3(.012, .014, .026) * (1. + .6 * n.y) + uFog.rgb * .25 + uHeadDir.w * vec3(.5, .6, .9) * (.4 + .6 * max(n.y, 0.));
  vec2 g = (p.xz + uGrid.xy) / 8.;
  if (all(greaterThan(g, vec2(0))) && all(lessThan(g, vec2(128)))) {
    uvec4 c = texelFetch(uCells, ivec2(g), 0);
    for (int k = 0; k < LIGHTS; k++) {          // strongest first
      uint id = (c[k >> 1] >> (16 * (k & 1))) & 65535u;
      if (id == 65535u) break;
      ivec2 t = ivec2(int(id & 511u) * 2, int(id >> 9));
      vec4 a = texelFetch(uLights, t, 0), b = texelFetch(uLights, t + ivec2(1, 0), 0);
      vec3 l = a.xyz - vec3(p.x + uGrid.x, p.y, p.z + uGrid.y);
      float d2 = dot(l, l), q = d2 / (a.w * a.w);
      if (q >= 1.) continue;
      l *= inversesqrt(d2);
      float at = (1. - q) * (1. - q) * 42. / (d2 + 6.);
      if (b.w < .5) at *= smoothstep(-.25, .35, l.y);           // street lamps shine down
      sum += b.rgb * at * max(dot(n, l), 0.);
      if (gloss > 0.) spec += b.rgb * at * pow(max(dot(n, normalize(l + v)), 0.), gloss) * gloss * .02;
    }
  }
  vec3 L; float s = spot(p, L);
  sum += vec3(1., .96, .88) * s * max(dot(n, L), 0.);
  if (gloss > 0.) spec += vec3(1., .96, .88) * s * pow(max(dot(n, normalize(L + v)), 0.), gloss) * gloss * .02;
  vec3 t = uTail.xyz - p; float td = dot(t, t);
  sum += vec3(1., .03, .02) * uTail.w * max(dot(n, t) / sqrt(td), 0.) / (td + .6);
  return sum;
}
//#BOX_VS
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNor;
layout(location=2) in vec4 iA; layout(location=3) in vec4 iB; layout(location=4) in vec4 iC;
uniform vec3 uOff;
out vec3 vP; out vec3 vL; flat out vec3 vN; flat out vec3 vS; flat out vec4 vC; flat out ivec2 vK;
void main() {
  vK = ivec2(int(iA.w + .5), int(iB.w + .5)); vS = iB.xyz; vC = iC;
  vec3 a = aPos; vN = aNor;
  if (dot(aNor, aNor) > 2.) {                   // the half box: each of its three faces moves to the side the camera is on
    vN *= .5; vec3 cam = vec3(-uOff.x, uCam.y * uView.y, -uOff.z);
    if (dot(cam - iA.xyz - .5 * iB.xyz, vN) < 0.) { a = mix(a, 1. - a, vN + vN.zxy); vN = -vN; }   // mirrored along the face too, to keep the winding
  }
  if (vK.x == 12) {                            // roofs: the box narrows to a ridge along x (0) or z (1), or to a point (2)
    bvec2 t = bvec2(iC.w > .5, iC.w < .5 || iC.w > 1.5);
    if (t.x) { a.x = mix(a.x, .5, a.y); if (abs(aNor.x) > .5) vN = normalize(vec3(aNor.x * vS.y, vS.x * .5, 0)); }
    if (t.y) { a.z = mix(a.z, .5, a.y); if (abs(aNor.z) > .5) vN = normalize(vec3(0, vS.z * .5, aNor.z * vS.y)); }
  }
  vP = iA.xyz + a * iB.xyz + uOff; vL = a * iB.xyz;
  gl_Position = uVP * vec4(vP.x, vP.y * uView.y - uCam.y, vP.z, 1);
}

// Trees have holes, made with discard. Tablet chips can't skip hidden pixels in a shader that
// discards, so trees and road paint have their own shaders and everything solid stays fast.
//#TREE_FS
in vec3 vP; in vec3 vL; flat in vec3 vN; flat in vec3 vS; flat in vec4 vC; flat in ivec2 vK;
out vec4 o;
void main() {
  vec3 p = vP, v = normalize(vec3(-p.x, uCam.y - p.y, -p.z)), spec = vec3(0), q = vL * 2.2; uint s = uint(vK.y);
  float f = pn(q.xz + q.y * .7, 255u, s) * .6 + pn(q.xy * 2. - q.z, 255u, s + 1u) * .4;
  vec3 e = abs(vL / vS - .5) * 2.;
  if (f < .30 + .45 * smoothstep(.5, 1.5, dot(e, e) - .6)) discard;
  o = vec4(fogged(lit(p, normalize(vN + (f - .5)), v, 0., spec) * vec3(.05, .10, .05) * (.4 + f), p), 1);
}

// Buildings, signs, lamps and street furniture.
//#BOX_FS
in vec3 vP; in vec3 vL; flat in vec3 vN; flat in vec3 vS; flat in vec4 vC; flat in ivec2 vK;
out vec4 o;
float band(float x, float a, float b, float w) { return clamp((x - a) / w + .5, 0., 1.) * clamp((b - x) / w + .5, 0., 1.); }

vec3 facade(vec2 uv, float W, float face, vec3 view, uint seed, int style, out float glass) {
  vec4 b = rnd4(sq(3u, seed));
  float shop = step(uv.y, 4.3), isShop = shop * step(vP.y - vL.y, .5);
  float cw = isShop > .5 ? 5.5 : mix(1.7, 3.6, b.x), ch = isShop > .5 ? 4.3 : mix(3.1, 3.9, b.y);
  float n = max(1., floor(W / cw)); cw = W / n;
  vec2 g = vec2(uv.x / cw, (isShop > .5 ? uv.y : uv.y - 4.3) / ch), w = fwidth(uv) / vec2(cw, ch) + 1e-4;
  vec2 id = floor(g), f = g - id;
  int s = style & 3;
  vec4 m = isShop > .5 ? vec4(.05, .95, .08, .80) : s == 0 ? vec4(.18, .82, .25, .80) : s == 1 ? vec4(-.1, 1.1, .32, .80)
         : s == 2 ? vec4(.03, .97, .05, .95) : vec4(.24, .76, -.1, 1.1);
  float mask = band(f.x, m.x, m.y, w.x) * band(f.y, m.z, m.w, w.y);
  vec4 r = rnd4(sq(uint(int(id.x) + int(face) * 512), sq(uint(int(id.y) + 7), seed)));
  float floorR = u01(sq(uint(int(id.y) + 99), seed));
  float p = isShop > .5 ? .72 : mix(.10, .42, b.z) * (floorR > .88 ? 2.2 : floorR < .25 ? .35 : 1.);
  vec3 warm = vec3(1., .62, .30), cool = vec3(.62, .82, 1.);
  vec3 tint = b.w < .55 ? warm : cool;
  vec3 col = r.y < .75 ? tint : r.y < .93 ? mix(warm, cool, step(.55, b.w)) : vC.rgb * 1.5;
  if (isShop > .5) col = r.y < .5 ? mix(warm, vec3(1), .4) : vC.rgb * 1.6 + .08;

  // A box room behind each window.
  vec3 q = vec3((f - vec2(.5)) * 2., 0.), e = vec3(-view.x / cw * 2., -view.y / ch * 2., max(view.z, .05) / 2.4);
  vec3 t3 = vec3((sign(e.xy) - q.xy) / (e.xy + sign(e.xy) * 1e-4), 1. / e.z);
  float t = min(min(t3.x, t3.y), t3.z); vec3 h = q + e * t;
#if PLAIN & 4
  float room = .7;
#else
  float room = t == t3.y ? (e.y > 0. ? 1.5 : .35) : t == t3.x ? .55 + .2 * h.y : .75 + .25 * h.y;
  room *= 1. - .35 * h.z * step(.3, r.w);
  if (t == t3.z) room *= .55 + .45 * step(.42, fract(h.x * (1. + 2. * r.w) + r.x * 3.)) + .2 * step(h.y, -.4);
  if (r.w > .72 && isShop < .5) room = .62 + .05 * sin(f.y * 60.) * (1. - smoothstep(.02, .08, w.y));       // blinds
  if (isShop > .5) {                           // stocked shelves at the back, a counter, a strip light
    vec2 sg = vec2(h.x * 7. + r.x * 9., h.y * 4.), si = floor(sg), sf = fract(sg); vec4 it = rnd4(sq(uint(int(si.x) + 40), sq(uint(int(si.y) + 9), seed)));
    float item = band(sf.x, .1, .5 + .4 * it.x, .06) * band(sf.y, .12, .4 + .5 * it.y, .06);
    float shelf = mix(.10 + .9 * item * it.z, .32, smoothstep(.08, .3, max(w.x * 7., w.y * 4.)));
    if (t == t3.z) { room = .10 + shelf; col = mix(col, it.xyz * 1.2, .35 * item); }
    room *= mix(1., .25, step(h.y, -.35) * step(.45, h.z)) * (.55 + .45 * smoothstep(-1., 1., h.y));
    if (t == t3.x) room *= .5;
    if (t == t3.y && e.y > 0.) room = .5 + 2.5 * band(abs(h.x), -1., .12, .05);
    mask *= 1. - band(abs(f.x - .5), -1., .012, w.x);
  }
#endif
  float on = step(r.x, p), gain = isShop > .5 ? 1.35 : .35 + 1.1 * r.z * r.z;
  vec3 near = mask * on * col * room * gain;
  float cover = (min(m.y, 1.) - max(m.x, 0.)) * (min(m.w, 1.) - max(m.z, 0.));
  vec3 avg = cover * p * mix(tint, vC.rgb, .08) * (isShop > .5 ? 1.3 : .5);
  float far = smoothstep(.35, 1.1, max(w.x, w.y));
  glass = mix(mask * (1. - on * .7), cover * .7, far);
  return mix(near, avg, far);
}

// Church walls. what: 0 plain, 1 stained-glass windows, 3 belfry openings, 4 + side: the front with door and rose.
float arch(vec2 p, float w, float h, float aa) {   // pointed arch, foot at y = 0, half-width w
  float y = p.y - (h - 1.73 * w), d = y < 0. ? abs(p.x) - w : length(vec2(abs(p.x) + w, y)) - 2. * w;
  return clamp(.5 - max(d, -p.y) / aa, 0., 1.);
}
vec3 stained(vec2 p, float px, uint seed) {
  vec2 g = p / .42 + vec2(.5 * step(.5, fract(p.y / .84)), 0.), id = floor(g), f = abs(fract(g) - .5);
  vec4 r = rnd4(sq(uint(int(id.x) + 64), sq(uint(int(id.y) + 64), seed)));
  vec3 c = r.x < .3 ? vec3(1., .16, .10) : r.x < .6 ? vec3(.12, .30, 1.) : r.x < .85 ? vec3(1., .66, .16) : vec3(.16, .85, .40);
  float lead = smoothstep(.5, .5 - .08 - px * 1.5, max(f.x, f.y));
  return mix(c * (.5 + .8 * r.y) * lead, vec3(.55, .30, .20), smoothstep(.25, .9, px / .42)) * 1.5;
}
vec3 churchGlow(vec2 uv, vec2 S, int what, bool front, uint seed, out float hole) {
  float px = max(fwidth(uv.x), fwidth(uv.y)) + 1e-4; hole = 0.; vec3 c = vec3(0);
  if (what == 0 || S.x < 2.5 || (what >= 4 && !front)) return c;
  if (what == 3) {
    float cw = S.x / 2., x = (fract(uv.x / cw) - .5) * cw; hole = arch(vec2(x, uv.y - S.y * .14), cw * .27, S.y * .7, px);
    return hole * vec3(1., .55, .22) * .30 * (.5 + .5 * step(.4, fract(uv.y * 1.6)));
  }
  if (what >= 4) {
    float dh = min(6.5, S.y * .34), dw = min(dh * .30, S.x * .2), x = uv.x - S.x * .5;
    float door = arch(vec2(x, uv.y), dw, dh, px), rim = arch(vec2(x, uv.y), dw * 1.45, dh * 1.18, px);
    float R = min(S.x * .28, S.y * .13); vec2 q = vec2(x, uv.y - S.y * .66); float l = length(q), an = atan(q.y, q.x);
    float rose = clamp(.5 - (l - R) / px, 0., 1.), rib = min(abs(fract(an * 12. / 6.2832) - .5) * l * .52, abs(l - R * .42)) ;
    hole = max(rim, rose);
    c = door * vec3(1., .58, .24) * (.35 + .9 * exp(-uv.y * .5)) * (1. - .7 * smoothstep(.06 + px, .03, abs(x)));
    return c + rose * stained(q + 40., px, seed) * mix(smoothstep(.03, .07 + px, rib), .7, smoothstep(.05, .3, px)) * 1.3;
  }
  float n = max(1., floor(S.x / 4.6)), cw = S.x / n, id = floor(uv.x / cw), x = uv.x - (id + .5) * cw, h = S.y * .56;
  vec2 p = vec2(x, uv.y - S.y * .24); hole = arch(p, min(cw * .22, h * .3), h, px);
  float mull = smoothstep(.04, .07 + px, abs(x));
  return hole * mull * stained(p + 20., px, seed + uint(int(id))) * (.75 + .25 * sin(uv.y * 1.3 + id));
}

float stroke(float d, float w, float aa) { return 1. - smoothstep(w, w + aa, abs(d)); }
float glyph(vec2 p, uint h, float aa) {        // strokes on a 3 x 3 frame: looks like writing, says nothing
  float g = 0.;
  for (int k = 0; k < 3; k++) {
    float c = .2 + .3 * float(k); uint b = h >> (k * 6);
    if ((b & 3u) != 0u) g = max(g, stroke(p.y - c, .045, aa) * band(p.x, (b & 4u) != 0u ? .15 : .45, (b & 8u) != 0u ? .85 : .55, aa));
    if ((b & 48u) != 0u) g = max(g, stroke(p.x - c, .045, aa) * band(p.y, (b & 16u) != 0u ? .15 : .4, (b & 32u) != 0u ? .85 : .6, aa));
  }
  return g;
}

vec3 signFace(vec2 uv, vec2 S, uint seed) {
  vec4 r = rnd4(sq(11u, seed)); float t = uCam.w;
  float flick = r.x > .86 ? step(.3, fract(sin(floor(t * 11.) * 7.7 + r.y * 90.) * 43.7)) * .8 + .2 : 1.;
  vec3 col = vC.rgb, alt = mix(vec3(1), col.gbr, .6);
  float px = length(fwidth(uv)) + 1e-4;
  float edge = min(min(uv.x, S.x - uv.x), min(uv.y, S.y - uv.y));
  float frame = 1. - smoothstep(.06, .06 + max(px, .03), abs(edge - .1));
  if (S.x > 4.5 && r.y > .45) {                // an animated advert
    vec2 p = uv / S; float k = t * (.2 + r.z * .5) + r.w * 40., scene = floor(k * .35);
    vec4 q = rnd4(sq(uint(int(scene)), seed));
    vec2 c = p - vec2(.5 + .25 * sin(k), .5 + .1 * cos(k * 1.3)); c.x *= S.x / S.y;
    float ring = exp(-60. * pow(abs(length(c) - .24 - .06 * sin(k * 2.)), 2.) * 4.);
    float bars = smoothstep(.3, .7, sin((p.x + p.y * (q.x - .5) * 3.) * (6. + 14. * q.y) + k * 3.) * .5 + .5);
    vec3 a = mix(col * .5, alt * .8, bars * q.z) + ring * mix(vec3(1), alt, q.w) * 1.6;
    float cell = S.y * .26; vec2 gp = vec2(uv.x + t * 1.2 * (r.w + .3), uv.y - S.y * .08) / cell;
    if (gp.y > 0. && gp.y < 1.) a = a * .35 + 2.2 * glyph(fract(gp), sq(uint(int(floor(gp.x))), seed), px / cell + .02);
    float scan = 1. - .35 * smoothstep(.09, .02, px) * step(.5, fract(uv.y * 6.));
    return a * scan * 1.15 * flick;
  }
  float cell = S.y > S.x ? S.x : S.y / max(1., floor(S.y / 1.6 + .3));
  vec2 g = uv / cell, id = floor(g);
  float gl = glyph(fract(g), sq(uint(int(id.x) + 31 * int(id.y)), seed), px / cell + .02);
  gl = mix(gl, .30, smoothstep(.12, .5, px / cell));
  vec3 bg = r.z > .7 ? col * .9 : col * .10, ink = r.z > .7 ? vec3(.02) : mix(col, vec3(1), .35) * 3.6;
  return (mix(bg, ink, gl) + frame * col * 3.) * flick;
}

void main() {
  int kind = vK.x; uint seed = uint(vK.y);
  vec3 n = vN, p = vP, v = normalize(vec3(-p.x, uCam.y - p.y, -p.z)), c, spec = vec3(0);
  bool sideX = abs(n.x) > .5;
  vec2 uv = vec2(sideX ? vL.z : vL.x, vL.y); float W = sideX ? vS.z : vS.x;
#if !RAW
  // At the edge of a distant wall, a pixel can be evaluated metres outside it, where the neon's
  // falloff below would grow without limit.
  uv = clamp(uv, vec2(0), vec2(W, vS.y));
#endif
  if (kind == 4) c = vC.rgb * 13.;
  else if (kind == 6) c = vC.rgb * (vC.w > .5 ? 9. * pow(.5 + .5 * sin(uCam.w * 2.4 + float(vK.y)), 6.) + .2 : 4.5);
  else if (kind == 2) {
    if (W > .6 && abs(n.y) < .5) c = signFace(vec2(n.x + n.z * -1. > 0. ? W - uv.x : uv.x, uv.y), vec2(W, vS.y), seed);
    else c = abs(n.y) > .5 ? vC.rgb * .3 : vC.rgb * 1.6;
  } else if (kind == 0 && abs(n.y) < .5) {
    int style = int(vC.w + .5); float glass;
    vec3 view = sideX ? vec3(v.z, v.y, v.x * n.x) : vec3(v.x, v.y, v.z * n.z);
    vec3 e = facade(vec2(uv.x, p.y), W, n.x * 2. + n.z + 3., view, seed, style, glass);
    vec4 b = rnd4(sq(5u, seed));
    vec3 alb = mix(vec3(.10, .10, .115), vec3(.17, .13, .11), b.x) * (.5 + b.y);
    alb *= .8 + .2 * sin(uv.x * 1.7 + sin(p.y * .13) * 2.) * b.z;
    vec3 L = lit(p, n, v, 24., spec);
    float fr = pow(1. - max(dot(n, v), 0.), 4.);
    c = L * alb * (1. - glass * .8) + spec * (.15 + .6 * glass) + e + (uFog.rgb * .9 + .01) * (glass * .35 + .1 + fr * .8);
    if (style >= 4) {                          // neon trim along the corners and the crown
      float px = fwidth(uv.x) + fwidth(uv.y), d = min(uv.x, W - uv.x), top = vS.y - uv.y;
      float w = max(.10, px * .6), line = (1. - smoothstep(w, w * 1.6, d)) + (1. - smoothstep(w, w * 1.6, abs(top - .3)));
      c += vC.rgb * (line * 4.5 * (.10 / w) + .16 * exp(-d * .9) + .16 * exp(-top * .5));
    }
  } else if (kind == 11 || kind == 12) {        // churches: floodlit stone, tiled roofs
    bool slope = kind == 12 && n.y > .02, ends = abs(n.x) > abs(n.z);
    vec3 stone = kind == 11 ? vC.rgb : vec3[4](vec3(.33, .30, .25), vec3(.27, .13, .09), vec3(.35, .28, .18), vec3(.31, .32, .33))[vK.y & 3], alb = slope ? vC.rgb : stone, glow = vec3(0); float hole = 0., px = fwidth(p.y) + 1e-4;
    vec2 t = vec2(ends ? p.z + uCam.z : p.x + uCam.x, p.y);
    if (slope) alb *= .75 + .5 * pn(vec2(t.x * 1.5, floor(t.y * 2.2)), 255u, 31u) * exp(-px * 2.);
    else {
      float row = floor(t.y / .55); vec2 b = vec2(fract(t.x / 1.2 + .5 * mod(row, 2.)) * 1.2, fract(t.y / .55) * .55);
      float joint = 1. - smoothstep(.02, .05 + px, min(min(b.x, 1.2 - b.x), min(b.y, .55 - b.y)));
      alb *= (.8 + .4 * pn(t * .6, 255u, 33u)) * (1. - .45 * joint * exp(-px * 14.));
      if (abs(n.y) < .5 && kind == 11) {
        int what = int(vC.w + .5), side = n.x < -.5 ? 0 : n.z < -.5 ? 1 : n.x > .5 ? 2 : 3;
        glow = churchGlow(uv, vec2(W, vS.y), what, side == what - 4, seed, hole);
      }
    }
    // Floodlights from the ground up, too many to be real lights.
    float up = (slope ? .10 : .42) * exp(-p.y * .021) * (1. - max(n.y, 0.) * .6);
    c = (lit(p, n, v, 20., spec) + vec3(1., .80, .60) * up) * alb * (1. - hole * .85) + spec * (slope ? .35 : .08) + glow;
    if (slope) c += skyBase(reflect(-v, n)) * .5 * pow(1. - max(dot(n, v), 0.), 3.);
  } else {
    vec3 alb = kind == 3 ? vec3(.04) : vec3(.07);
    c = lit(p, n, v, 20., spec) * alb + spec * .2;
    if (n.y > .5) {                             // wet roofs hold a little of the sky
      vec2 w = p.xz + uCam.xz; float wet = smoothstep(.4, .65, pn(w * .5, 255u, 7u));
      c += skyBase(reflect(-v, n)) * mix(.25, 1.1, wet) * (.35 + pow(1. - max(dot(n, v), 0.), 2.));
    }
  }
  o = vec4(fogged(c, p), 1);
}

//#PAINT
#define PAINT

// Road and pavement, or (with PAINT) the markings, with the mirrored city lying on the water.
//#GROUND_FS
in vec3 vP; in vec3 vL; flat in vec3 vN; flat in vec3 vS; flat in vec4 vC; flat in ivec2 vK;
uniform sampler2D uMirror; uniform vec4 uAxes;   // camera right xz, forward xz
out vec4 o;
float puddle(vec2 w) {                          // must match puddle() in sim.c
  float n = .6 * pn(w / 16., 31u, 501u) + .3 * pn(w / 4., 127u, 502u) + .1 * pn(w, 511u, 503u);
  return smoothstep(.5, .62, n);
}
vec2 ripples(vec2 w, float t) {                 // rings where drops land
  vec2 sum = vec2(0);
  for (int k = 0; k < 3; k++) {
    float s = k == 0 ? .5 : k == 1 ? .25 : 1.; vec2 q = w / s + float(k) * vec2(.37, .71), id = floor(q);
    uint m = uint(512. / s) - 1u; uvec2 u = uvec2(ivec2(id)) & m;
    float ph = u01(sq(u.x, sq(u.y, uint(k)))), a = t * (1.1 + .3 * float(k)) + ph, life = fract(a);
    vec4 r = rnd4(sq(u.x, sq(u.y, uint(int(floor(a))) + 77u * uint(k))));
    vec2 d = q - id - (.3 + .4 * r.xy); float l = length(d) + 1e-4;
    float x = (l - life * .32) * 38.;
    sum += d / l * sin(x) * exp(-x * x * .12) * (1. - life) * step(r.z, .8);
  }
  return sum;
}
float dash(float x, float on, float len, float w) { float f = abs(fract(x / len) - .5) * len; return 1. - smoothstep(on * .5, on * .5 + w, f); }
float line(float d, float half_, float w) { return clamp((half_ - abs(d)) / w + .5, 0., 1.) * min(1., 2. * half_ / w + .3); }
void main() {
  int kind = vK.x; vec3 p = vP, n = vN;
  vec3 view = vec3(-p.x, uCam.y - p.y, -p.z); float dist = length(view); vec3 v = view / dist;
  vec2 w = p.xz + uCam.xz; float px = dist * .0016 / max(v.y, .03);
  float near = exp(-dist * .045), wet = puddle(w), paint = 0.;
#if PLAIN & 2
  float grain = .5;
#else
  float grain = pn(w * 8., 4095u, 9u) * .5 + pn(w * 2., 1023u, 8u) * .5; grain = mix(.5, grain, exp(-dist * .03));
#endif
  vec3 alb = vec3(.040, .042, .048) * (.6 + .8 * grain) * (1. - .4 * wet); float rough = mix(.62, .05, wet);
#ifdef PAINT
  if (kind == 7) {
    float W = abs(vC.w); bool alongX = vC.w > 0.;
    float a = alongX ? vL.x : vL.z, c = (alongX ? vL.z : vL.x) - W * .5, k = abs(c);
    if (W > 20.) paint = max(max(line(k - .2, .07, px), line(k - 13.4, .07, px)), line(k - 7., .07, px) * dash(a, 3., 9., .1 + px));
    else if (W > 11.) paint = max(line(c, .07, px) * dash(a, 2.5, 6., .1 + px), line(k - W * .5 + .5, .06, px));
  } else { float c = vC.w < .5 ? vL.z : vL.x; paint = dash(c, .5, 1.1, .05 + px); }
  if (paint < .01) discard;
  alb = mix(alb, vec3(.42, .42, .40), .8 * smoothstep(.25, .55, grain)); rough += .1;
#else
  if (kind == 5) {
    vec2 e = min(vL.xz, vS.xz - vL.xz); float d = min(e.x, e.y);
    vec2 t = abs(fract(w) - .5); float joint = smoothstep(.5 - .02 - px, .5, max(t.x, t.y)) * exp(-px * 6.);
    alb = vC.w > .5 && vC.w < 1.5 && d > 4. ? vec3(.022, .040, .020) * (.5 + grain) : vec3(.085, .083, .09) * (.65 + .6 * grain) * (1. - .5 * joint);
    if (d < .32) alb = vec3(.16);
    wet *= .55; rough = mix(.8, .25, wet);
  }
#endif
  vec3 spec = vec3(0), c;
  if (n.y < .5) c = lit(p, n, v, 0., spec) * .14;
  else {
#if RIPPLES
    vec2 rip = ripples(w, uCam.w) * near * mix(.35, 1., wet);
#else
    vec2 rip = vec2(0);
#endif
#if PLAIN & 2
    vec2 bump = vec2(0);
#else
    vec2 bump = vec2(pn(w * 3., 1535u & 1023u, 21u), pn(w * 3. + 40., 1023u, 22u)) - .5;
#endif
    vec2 nx = rip * .16 + bump * (1. - wet) * .10 * exp(-dist * .02);
    vec3 nn = normalize(vec3(nx.x, 1., nx.y));
    c = lit(p, nn, v, wet > .3 ? 160. : 40., spec) * alb + spec * mix(.10, .5, wet);
    // The mirror pass saw the scene upside down, so the same pixel holds the reflection.
    vec2 uv = gl_FragCoord.xy / uView.zw + vec2(dot(nx, uAxes.xy), dot(nx, uAxes.zw)) * vec2(.35, .55);
    float smear = rough * .24, lod = 1. + rough * 4., jit = fract(52.98 * fract(dot(gl_FragCoord.xy, vec2(.0671, .00584)))) - .5;
    vec3 r = vec3(0); float ws = 0.;
    for (int k = -TAPS; k <= TAPS; k++) {
      float t = (float(k) + jit) / (float(TAPS) + .5), g = exp(-2.2 * t * t);
      r += g * textureLod(uMirror, clamp(uv + vec2(t * rough * .012, t * smear), vec2(.002), vec2(.998)), lod).rgb; ws += g;
    }
    float f = mix(.10, 1., pow(1. - max(dot(nn, v), 0.), 3.2));
    c += r / ws * f * mix(kind == 5 ? .30 : .55, 1.05, wet);
    // Soft contact shadow under the car. It dims the reflections too: on a wet road, a shadow
    // that only blocked direct light would hardly show.
    vec2 q = p.xz - (uHead.xz + uTail.xz) * .5, d = uCar.xy;
    q = abs(vec2(dot(q, d), dot(q, vec2(-d.y, d.x)))) - vec2(1.85, .62);
    float gap = length(max(q, 0.)); c *= 1. - uCar.z * exp(-gap * gap * 5.);
  }
#ifdef PAINT
  o = vec4(fogged(c, p), paint);
#else
  o = vec4(fogged(c, p), 1);
#endif
}

//#CAR_VS
layout(location=0) in vec4 aPos; layout(location=1) in vec3 aNor;
uniform mat4 uModel; out vec3 vP; out vec3 vN; out vec3 vL; flat out int vM;
void main() {
  vec4 p = uModel * vec4(aPos.xyz, 1); vP = p.xyz; vN = mat3(uModel) * aNor; vL = aPos.xyz; vM = int(aPos.w + .5);
  gl_Position = uVP * vec4(p.x, p.y * uView.y - uCam.y, p.z, 1);
}
//#CAR_FS
in vec3 vP; in vec3 vN; in vec3 vL; flat in int vM;
uniform vec3 uColor; uniform vec4 uState;        // brake, left signal, right signal, headlights
out vec4 o;
void main() {
  vec3 n = normalize(vN), v = normalize(vec3(-vP.x, uCam.y - vP.y, -vP.z)), spec = vec3(0), c;
  float blink = step(.5, fract(uCam.w * 1.4));
  if (vM == 3) c = vec3(1., .95, .85) * 9. * uState.w;
  else if (vM == 4) {
    c = vec3(1., .025, .02) * (1.6 + 7. * uState.x);
    if (abs(vL.z) > .55 && (vL.z > 0. ? uState.z : uState.y) * blink > .5) c = vec3(1., .4, .02) * 7.;
  } else {
    vec3 alb = vM == 0 ? uColor : vM == 1 ? vec3(.006) : vM == 5 ? vec3(.30) : vec3(.018);
    float shine = vM == 0 ? 1. : vM == 1 ? .55 : vM == 5 ? .7 : .1;
    vec3 L = lit(vP, n, v, 70., spec), r = reflect(-v, n);
    // Stand-in reflection: the glow of the street with rows of lit windows in it.
    float win = smoothstep(.45, .8, pn(vec2(atan(r.z, r.x) * 14., r.y * 16.) + uCam.xz * .25, 127u, 4u));
    vec3 env = r.y > 0. ? skyBase(r) * 1.6 + win * vec3(.9, .65, .45) * .22 * smoothstep(.65, .1, r.y) * smoothstep(0., .06, r.y) : vec3(.012);
    float f = mix(.08, 1., pow(1. - max(dot(n, v), 0.), 4.));
    c = L * alb * 1.6 + spec * shine * .9 + env * f * shine * 2.2 + uFog.rgb * (.25 + .5 * f) * (vM == 0 ? 1. : .4);
  }
  o = vec4(fogged(c, vP), 1);
}

// Glows around lamps, signs and headlights; also pools of light on the road (type >= 10).
//#HALO_VS
layout(location=0) in vec2 aQ; layout(location=1) in vec4 iA; layout(location=2) in vec4 iB;
uniform vec3 uOff; uniform vec4 uAxes; out vec2 vQ; out vec3 vC;
void main() {
  vec3 p = iA.xyz + uOff; vec3 v = vec3(p.x, p.y - uCam.y, p.z); float d = length(v), r; vQ = aQ;
  vec3 q; float fog = exp(-d * uFog.w * 1.1) * smoothstep(uView.x * .9, uView.x * .5, d);
  if (iB.w >= 10.) {
    float h = iB.w - 20.; vec2 f = vec2(cos(h), sin(h)), s = vec2(-f.y, f.x);
    q = vec3(p.x, .04, p.z) + vec3(f.x, 0, f.y) * aQ.x * iA.w * 1.7 + vec3(s.x, 0, s.y) * aQ.y * iA.w; vC = iB.rgb * fog;
  } else {
    r = iB.w < .5 ? 4.2 : iB.w < 1.5 ? 6.5 : iA.w;
    vC = iB.rgb * fog * (iB.w < .5 ? .34 : iB.w < 1.5 ? .055 : 1.);
    vec3 right = vec3(uAxes.x, 0, uAxes.y), up = normalize(cross(right, v)); if (up.y < 0.) up = -up;
    q = p - v / d * min(1.2, d * .3) + (right * aQ.x + up * aQ.y) * r;
    vC *= smoothstep(1., 6., d);
  }
  if (uView.y < 0. && iB.w >= 10.) { gl_Position = vec4(2, 2, 2, 1); return; }
  gl_Position = uVP * vec4(q.x, q.y * uView.y - uCam.y, q.z, 1);
}
//#HALO_FS
in vec2 vQ; in vec3 vC; out vec4 o;
void main() { float r = length(vQ); if (r > 1.) discard; float a = 1. - r; o = vec4(vC * (a * a * .35 + pow(a, 7.) * 2.2), 0); }

// Contact shadows of traffic: quads that darken the road. The player's car has its shadow in
// the ground shader, where it follows the kerb. iA: position, half length; iB: heading, half width, strength.
//#SHADOW_VS
layout(location=0) in vec2 aQ; layout(location=1) in vec4 iA; layout(location=2) in vec4 iB;
out vec2 vQ; flat out vec3 vS;
void main() {
  vec2 half_ = vec2(iA.w, iB.z), d = iB.xy; vQ = aQ * (half_ + .8);
  vec3 p = vec3(iA.xyz) + vec3(d.x, 0, d.y) * vQ.x + vec3(-d.y, 0, d.x) * vQ.y;
  vS = vec3(half_ - vec2(.40, .36), iB.w * exp(-length(p.xz) * uFog.w));
  gl_Position = uVP * vec4(p.x, p.y - uCam.y, p.z, 1);
}
//#SHADOW_FS
in vec2 vQ; flat in vec3 vS; out vec4 o;
void main() { float gap = length(max(abs(vQ) - vS.xy, 0.)); o = vec4(0, 0, 0, vS.z * exp(-gap * gap * 5.)); }

//#HOLO_FS
in vec3 vP; in vec3 vL; flat in vec3 vN; flat in vec3 vS; flat in vec4 vC; flat in ivec2 vK; out vec4 o;
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
// Distance to the figure. p.y runs from -H to H, with the plinth's half width as the unit.
float map(vec3 p, float t, int shape, float H) {
  if (shape == 0) {                             // a double helix with rungs
    p.xz *= rot(p.y * 1.5 + t * .6); float s = length(vec2(abs(p.x) - .55, p.z)) - .06;
    float y = mod(p.y, .5) - .25; return min(s, max(length(vec2(y, p.z)) - .02, abs(p.x) - .55)) * .8;
  }
  if (shape == 1) {                             // a stack of tilting rings
    float k = floor(p.y / .55), y = p.y - (k + .5) * .55; p.y = y; p.xy *= rot(.35 * sin(t * .8 + k * .7));
    float r = .35 + .38 * abs(sin(k * .9 + t * .4)); return (length(vec2(length(p.xz) - r, p.y)) - .025) * .8;
  }
  p.xz *= rot(p.y * .5 + t * .5);               // a twisting spindle, hollow
  float w = .75 * cos(p.y / H * 1.45); vec2 q = abs(p.xz); return (abs(max(q.x, q.y) - w * .7) - .012) * .75;
}
void main() {
  vec3 ro = vec3(0, uCam.y, 0), rd = normalize(vP - ro), org = vP - vL, H = vS * .5; float sc = H.x, t = uCam.w;
  vec3 a = (ro - org - H) / sc, inv = 1. / rd, E = H / sc;
  vec3 t0 = (-E - a) * inv, t1 = (E - a) * inv, lo = min(t0, t1), hi = max(t0, t1);
  float s = max(max(lo.x, lo.y), max(lo.z, 0.)), e = min(hi.x, min(hi.y, hi.z)), glow = 0.; int shape = vK.y % 3;
  float step_ = max(e - s, 0.) / 48.; s += step_ * fract(sin(dot(gl_FragCoord.xy, vec2(12.98, 78.2))) * 43758.5);
  for (int k = 0; k < 48; k++) {
    vec3 p = a + rd * s; float edge = smoothstep(1., .85, abs(p.y) / E.y) * smoothstep(1., .85, max(abs(p.x), abs(p.z)));
    glow += exp(-max(map(p, t, shape, E.y), 0.) * 22.) * step_ * edge; s += step_;
  }
  float y = vP.y; glow *= .75 + .25 * sin(y * 24. - t * 6.); glow *= .85 + .15 * step(.06, fract(sin(floor(t * 9.)) * 91.7));
  vec3 c = mix(vC.rgb, vec3(1), .12) * glow * 5.;
  o = vec4(c * exp(-length(vP.xz) * uFog.w), 0);
}

// Rain streaks in a box that travels with the camera, lit by whatever they fall past.
//#RAIN_VS
uniform vec3 uRain, uVel; uniform vec4 uAxes; out vec2 vQ; out vec3 vC;
void main() {
  const vec3 B = vec3(40., 20., 40.);
  uint h = sq(uint(gl_InstanceID), 5u); vec4 r = rnd4(h), r2 = rnd4(sq(h, 6u));
  vec3 s = vec3(r.x + r2.z / 255., r.y + r2.w / 255., r.z + r2.x / 255.) * B; float speed = 13. + 5. * r.w;
  vec3 fall = vec3(1.6, -speed, .7); vec3 p = mod(s + fall * uCam.w - uRain, B) - B * .5; p.y += uCam.y;
  vec3 rel = fall - uVel, v = vec3(p.x, p.y - uCam.y, p.z); float d = length(v);
  vec3 side = normalize(cross(rel, v)); vQ = vec2(float(gl_VertexID & 1) * 2. - 1., float(gl_VertexID >> 1));
  vec3 spec = vec3(0), L = lit(p, normalize(-v), -v / d, 0., spec); vec3 hl; L += spot(p, hl) * vec3(1., .96, .88) * 1.4;
  L = L / (1. + .7 * max(L.r, max(L.g, L.b)));
  float w = max(.004, d * .0009);
  vC = (L * .30 + .012) * (.004 / w) * smoothstep(.6, 2.5, d) * smoothstep(20., 12., d) * 1.6;
  if (p.y < 0.) vC = vec3(0);
  vec3 q = p + side * vQ.x * w + rel * .022 * vQ.y;
  gl_Position = uVP * vec4(q.x, q.y - uCam.y, q.z, 1);
}
//#RAIN_FS
in vec2 vQ; in vec3 vC; out vec4 o; void main() { 
  // Multisampling can evaluate just outside the quad; unclamped, that would subtract light.
  o = vec4(vC * max(0., 1. - vQ.x * vQ.x) * max(0., vQ.y * (1. - vQ.y)) * 4., 0); }

// Splash crowns where drops hit the street.
//#SPLASH_VS
uniform vec3 uRain; uniform vec4 uAxes; out vec2 vQ; out vec3 vC;
void main() {
  float R = 36.; uint h = sq(uint(gl_InstanceID), 15u); float a = uCam.w * 3.2 + u01(h), life = fract(a);
  vec4 r = rnd4(sq(uint(int(floor(a))), h)), r2 = rnd4(sq(uint(int(floor(a))), h + 1u));
  vec2 p = mod((r.xy + r2.xy / 255.) * R - uRain.xz, R) - R * .5; float d = length(p); vec3 spec = vec3(0);
  vQ = vec2(float(gl_VertexID & 1) * 2. - 1., float(gl_VertexID >> 1));
  float s = (.03 + .05 * r.z) * (.4 + life);
  vec3 L = lit(vec3(p.x, .1, p.y), vec3(0, 1, 0), vec3(0, 1, 0), 0., spec); L /= 1. + 2. * max(L.r, max(L.g, L.b));
  vC = L * (1. - life) * smoothstep(18., 6., d) * smoothstep(1.5, 4., d) * .30;
  gl_Position = uVP * vec4(p.x + uAxes.x * vQ.x * s, vQ.y * s * 1.6 + .01 - uCam.y, p.y + uAxes.y * vQ.x * s, 1);
}
//#SPLASH_FS
in vec2 vQ; in vec3 vC; out vec4 o; void main() { float x = abs(vQ.x), y = vQ.y; o = vec4(vC * smoothstep(.35, 0., abs(x - .25 - .6 * y)) * clamp(1. - y, 0., 1.), 0); }

// Tyre spray and sparks. iA: position, size; iB: colour, opacity.
//#PUFF_VS
layout(location=0) in vec2 aQ; layout(location=1) in vec4 iA; layout(location=2) in vec4 iB; uniform vec4 uAxes; out vec2 vQ; out vec4 vC;
void main() {
  vQ = aQ; vec3 spec = vec3(0); vec3 L = iB.r > 1.5 ? iB.rgb : iB.rgb * lit(iA.xyz, vec3(0, 1, 0), vec3(0, 1, 0), 0., spec);
  vec3 tl = uTail.xyz - iA.xyz; if (iB.r <= 1.5) L += vec3(.5, .02, .015) * uTail.w / (dot(tl, tl) + 1.5);
  vC = vec4(L, iB.a);
  gl_Position = uVP * vec4(iA.xyz + vec3(uAxes.x, 0, uAxes.y) * aQ.x * iA.w + vec3(0, aQ.y * iA.w - uCam.y, 0), 1);
}
//#PUFF_FS
in vec2 vQ; in vec4 vC; out vec4 o; void main() { float a = max(0., 1. - dot(vQ, vQ)); o = vec4(vC.rgb * a * a * vC.a, a * a * vC.a * .35); }

//#FULL_VS
out vec2 vU; void main() { vU = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; gl_Position = vec4(vU * 2. - 1., .99999, 1); }
//#SKY_VS
uniform mat4 uInv; out vec3 vD;
void main() { vec2 u = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 4. - 1.; vec4 p = uInv * vec4(u, 1, 1); vD = p.xyz / p.w; gl_Position = vec4(u, .99999, 1); }
//#SKY_FS
in vec3 vD; out vec4 o;
void main() {
  vec3 d = normalize(vD); d.y *= uView.y; vec3 c = skyBase(d);
  if (d.y > .02) {                               // low cloud, lit from below by the city
    vec2 p = d.xz / (d.y + .12) * 1.6 + uCam.w * .012;
    float n = pn(p, 255u, 1u) * .5 + pn(p * 2.1 + 3., 255u, 2u) * .3 + pn(p * 4.3, 255u, 3u) * .2;
    c += (uFog.rgb * 1.1 + uHeadDir.w * vec3(1.2, 1.4, 2.)) * smoothstep(.35, .8, n) * smoothstep(.02, .3, d.y);
  }
  o = vec4(c, 1);
}

//#POST
precision highp float; in vec2 vU; out vec4 o; uniform sampler2D uTex, uTex2; uniform vec4 uP;
//#DOWN_FS
vec3 s(vec2 d) {
  vec3 c = textureLod(uTex, vU + d * uP.xy, 0.).rgb;
#if !RAW
  if (!(c.r + c.g + c.b < 1e5)) c = vec3(0);     // also true for invalid numbers
#endif
  return min(c, vec3(40));
}
float k(vec3 c) { return uP.z > .5 ? 1. / (1. + max(c.r, max(c.g, c.b))) : 1.; }   // tames single bright pixels
void main() {
  vec3 a = s(vec2(-1)), b = s(vec2(1, -1)), c = s(vec2(-1, 1)), d = s(vec2(1)), e = s(vec2(0));
  vec4 w = vec4(k(a), k(b), k(c), k(d)); float we = k(e) * 2.;
  o = vec4((a * w.x + b * w.y + c * w.z + d * w.w + e * we) / (dot(w, vec4(1)) + we), 1);
}
//#UP_FS
void main() {
  vec3 c = vec3(0); vec2 d = uP.xy;
  for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) c += textureLod(uTex, vU + vec2(x, y) * d, 0.).rgb * float((2 - abs(x)) * (2 - abs(y)));
  o = vec4(c / 16., uP.z);
}
//#FINAL_FS
uniform vec4 uQ;                                 // time, drops, aspect, fade
vec2 drops(vec2 u, float t) {                    // water on the lens: beads, and a few that run
  vec2 off = vec2(0);
  for (int k = 0; k < 2; k++) {
    float s = k == 0 ? 9. : 17.; vec2 q = vec2(u.x * uQ.z, u.y) * s; if (k == 0) q.y += t * .35;
    vec2 id = floor(q); uint h = sq(uint(int(id.x) + 64), sq(uint(int(id.y) + 4096), uint(k)));
    float a = t * .22 + u01(h), life = fract(a); vec4 r = rnd4(sq(uint(int(floor(a))), h));
    vec2 d = q - id - .25 - .5 * r.xy; d.y *= k == 0 ? .7 : 1.; float R = (.06 + .16 * r.z) * smoothstep(0., .06, life) * (1. - life);
    float l = length(d); if (r.w > .72 && l < R) off -= d * (1. - l / R) * 1.1 / s * 6.;
  }
  return off;
}
vec3 aces(vec3 x) { return clamp(x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14), 0., 1.); }
#if PLAIN & 1
void main() {                                    // no drops, colour fringes or grain
  vec2 c = vU - .5; vec3 col = mix(texture(uTex, vU).rgb, texture(uTex2, vU).rgb, .16) * uP.x * (1. - 1.1 * dot(c, c));
  col = col / (col + .155) * 1.019;              // close to aces() with the gamma curve included
  float l = dot(col, vec3(.3, .6, .1));
  o = vec4((mix(vec3(l), col, 1.12) + vec3(-.004, .002, .012) * (1. - l)) * uQ.w, 1);
}
#else
void main() {
  vec2 u = vU + drops(vU, uQ.x) * uQ.y * .35, c = u - .5; float r2 = dot(c, c);
  vec2 ca = c * r2 * .010;
  vec3 col = vec3(texture(uTex, u - ca).r, texture(uTex, u).g, texture(uTex, u + ca).b);
  col = mix(col, texture(uTex2, u).rgb, .16) * uP.x;
  col *= 1. - 1.1 * r2;
  col = aces(col); float l = dot(col, vec3(.3, .6, .1));
  col = mix(vec3(l), col, 1.12); col += vec3(-.004, .002, .012) * (1. - l);
  col = pow(max(col, 0.), vec3(1. / 2.2));
  col += (u01(sq(uint(gl_FragCoord.x) + uint(gl_FragCoord.y) * 4096u, uint(uQ.x * 60.))) - .5) * .022;
  o = vec4(col * uQ.w, 1);
}
#endif

//#PROGRAMS
box: HEAD BOX_VS | HEAD HASH LIGHT BOX_FS
tree: HEAD BOX_VS | HEAD HASH LIGHT TREE_FS
ground: HEAD BOX_VS | HEAD HASH LIGHT GROUND_FS
paint: HEAD BOX_VS | HEAD HASH LIGHT PAINT GROUND_FS
holo: HEAD BOX_VS | HEAD HOLO_FS
shadow: HEAD SHADOW_VS | HEAD SHADOW_FS
car: HEAD CAR_VS | HEAD HASH LIGHT CAR_FS
halo: HEAD HALO_VS | HEAD HALO_FS
rain: HEAD HASH LIGHT RAIN_VS | HEAD RAIN_FS
splash: HEAD HASH LIGHT SPLASH_VS | HEAD SPLASH_FS
puff: HEAD HASH LIGHT PUFF_VS | HEAD PUFF_FS
sky: HEAD SKY_VS | HEAD HASH LIGHT SKY_FS
down: FULL_VS | POST DOWN_FS
up: FULL_VS | POST UP_FS
final: FULL_VS | POST HASH FINAL_FS
