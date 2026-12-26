// The road as a slab along the track samples. Lines and other markings are drawn
// by the shader from road coordinates (metres across, metres along).

import { createProgram, createVertexArray } from './context.js';
import { ATMOSPHERE } from './atmosphere.js';
import { BUS_SIZE } from './bus-mesh.js';
import { ROAD_HALF_WIDTH, STEP } from '../track.js';
import { addScaled, clamp, scale } from '../math.js';

const THICKNESS = 0.9;
const EDGE_LINE = 6.45; // metres from the centre
const BODY = -1; // the sides and the underside, as opposed to PAINT values

/** position 3, normal 3, road coordinates 2, paint 1 */
const LAYOUT = [3, 3, 2, 1];

export function buildRoad(track) {
  const data = [];
  const get = (array, i) => [array[i * 3], array[i * 3 + 1], array[i * 3 + 2]];

  const sections = Array.from({ length: track.count }, (_, i) => {
    const position = get(track.positions, i), up = get(track.ups, i), right = get(track.rights, i);
    const edge = ROAD_HALF_WIDTH + track.shoulder[i];
    const low = addScaled(position, up, -THICKNESS);
    return {
      s: i * STEP, position, edge, up, right, forward: get(track.forwards, i),
      topLeft: addScaled(position, right, -edge), topRight: addScaled(position, right, edge),
      lowLeft: addScaled(low, right, 1.5 - edge), lowRight: addScaled(low, right, edge - 1.5),
    };
  });

  const vertex = (position, normal, across, along, paint) =>
    data.push(...position, ...normal, across, along, paint);

  /** Corners a, b on one section and c, d on the next, counter-clockwise from outside. */
  function strip(p, q, [from, to], normal) {
    const corner = (section, name) => vertex(section[name], normal(section), 0, section.s, BODY);
    corner(p, from); corner(p, to); corner(q, to);
    corner(p, from); corner(q, to); corner(q, from);
  }

  function cap(section, direction) {
    const normal = scale(section.forward, direction);
    const order = ['topLeft', 'lowLeft', 'lowRight', 'topRight'];
    if (direction > 0) order.reverse();
    for (const i of [0, 1, 2, 0, 2, 3]) vertex(section[order[i]], normal, 0, section.s, BODY);
  }

  for (let i = 0; i + 1 < track.count; i++) {
    if (!track.solid[i]) continue;
    const p = sections[i], q = sections[i + 1];
    // Split at the painted lines, so that they stay smooth in tight bends.
    for (const [a, b] of [[-Infinity, -EDGE_LINE], [-EDGE_LINE, 0], [0, EDGE_LINE], [EDGE_LINE, Infinity]]) {
      const corner = (section, x) => {
        const across = clamp(x, -section.edge, section.edge);
        vertex(addScaled(section.position, section.right, across), section.up, across, section.s, track.paint[i]);
      };
      corner(p, a); corner(p, b); corner(q, b);
      corner(p, a); corner(q, b); corner(q, a);
    }
    strip(p, q, ['lowRight', 'lowLeft'], ({ up }) => scale(up, -1));
    strip(p, q, ['topRight', 'lowRight'], ({ right }) => right);
    strip(p, q, ['lowLeft', 'topLeft'], ({ right }) => scale(right, -1));
    if (i === 0 || !track.solid[i - 1]) cap(p, -1);
    if (i + 2 === track.count || !track.solid[i + 1]) cap(q, 1);
  }
  return new Float32Array(data);
}

const VERTEX = `
#version 300 es
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 road;
layout(location = 3) in float paint;
uniform mat4 viewProjection;
uniform vec3 eye;
out vec3 vNormal;
out vec3 vFromEye;
out vec2 vRoad;
flat out float vPaint;
void main() {
  vNormal = normal;
  vFromEye = position - eye;
  vRoad = road;
  vPaint = paint;
  gl_Position = viewProjection * vec4(position, 1.0);
}`;

const FRAGMENT = `
#version 300 es
precision highp float;
uniform vec4 shadow; // across, along, yaw, strength
uniform vec3 footprint; // centre behind the origin, half width, half length
in vec3 vNormal;
in vec3 vFromEye;
in vec2 vRoad;
flat in float vPaint;
out vec4 outColour;
${ATMOSPHERE}
float hash(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}
// 1 where |x| < half, with a soft edge as wide as a pixel.
float line(float x, float halfWidth, float pixel) {
  float w = max(pixel, 0.001);
  return clamp((halfWidth - abs(x)) / w + 0.5, 0.0, 1.0) * min(1.0, 2.0 * halfWidth / w);
}
// Repeating stripes: the filled share of every period.
float stripes(float x, float period, float share, float pixel) {
  float inside = line((fract(x / period) - 0.5) * period, 0.5 * share * period, pixel);
  return mix(inside, share, smoothstep(0.3, 1.0, pixel / period));
}
void main() {
  vec3 n = normalize(vNormal);
  vec3 base;
  float shade = 1.0;
  if (vPaint < -0.5) {
    base = vec3(0.20, 0.17, 0.15);
  } else {
    float x = vRoad.x, s = vRoad.y;
    float px = fwidth(x), ps = fwidth(s);
    float close = 1.0 - smoothstep(0.05, 0.3, max(px, ps));
    float grain = hash(floor(vRoad * 9.0)) - 0.5;
    vec3 asphalt = vec3(0.085, 0.088, 0.095) * (1.0 + 0.14 * grain * close);
    // Patchy stretches, so that speed shows even on a plain road.
    asphalt *= 1.0 + 0.10 * (hash(vec2(floor(s / 14.0), 3.0)) - 0.5);
    vec3 sand = vec3(0.52, 0.41, 0.24) * (1.0 + 0.16 * grain * close);
    base = mix(sand, asphalt, clamp((${ROAD_HALF_WIDTH.toFixed(1)} - abs(x)) / max(px, 0.001) + 0.5, 0.0, 1.0));

    vec3 white = vec3(0.85), yellow = vec3(0.95, 0.62, 0.05);
    float edgeLine = line(abs(x) - ${EDGE_LINE.toFixed(2)}, 0.16, px);
    float centreLine = line(x, 0.13, px) * stripes(s, 9.0, 0.45, ps);
    if (vPaint < 0.5) {
      base = mix(base, white, max(edgeLine, centreLine));
    } else if (vPaint < 1.5) { // arrows up the ramp
      float arrows = stripes(s + abs(x) * 0.8, 5.0, 0.42, ps + 0.8 * px) * line(x, 4.6, px);
      base = mix(mix(base, white, edgeLine), yellow, arrows);
    } else if (vPaint < 2.5) { // bus stop on the right
      float box = line(x - 4.6, 1.5, px);
      float inner = line(x - 4.6, 1.3, px) * (1.0 - stripes(s + x, 4.0, 0.3, ps + px));
      base = mix(mix(base, white, max(edgeLine, centreLine)), yellow, box - inner);
    } else {
      float squares = mod(floor(x) + floor(s), 2.0);
      base = mix(base, mix(vec3(0.04), white, squares), line(x, 6.0, px));
    }

    // Turn the road coordinates into the bus's own: across, and towards the front.
    vec2 p = vRoad - shadow.xy;
    float c = cos(shadow.z), t = sin(shadow.z);
    p = vec2(p.x * c + p.y * t, p.y * c - p.x * t);
    vec2 q = abs(p + vec2(0.0, footprint.x)) - footprint.yz + 0.5;
    float outside = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.5;
    shade = 1.0 - 0.65 * shadow.w * (1.0 - smoothstep(-0.7, 0.9, outside));
  }
  vec3 ambient = mix(vec3(0.42, 0.44, 0.48), vec3(0.58, 0.64, 0.72), n.y * 0.5 + 0.5);
  vec3 light = ambient + vec3(0.80, 0.74, 0.62) * max(dot(n, SUN), 0.0);
  outColour = toScreen(withFog(base * light * shade, vFromEye));
}`;

export function createRoadRenderer(gl) {
  const { program, uniforms } = createProgram(gl, VERTEX, FRAGMENT);
  const size = LAYOUT.reduce((a, b) => a + b);
  let mesh = null, count = 0;

  return {
    setTrack(track) {
      if (mesh) mesh.delete();
      const vertices = buildRoad(track);
      mesh = createVertexArray(gl, vertices, LAYOUT);
      count = vertices.length / size;
    },

    /** shadow: { across, along, yaw, strength } of the bus, in road coordinates. */
    draw(viewProjection, eye, shadow) {
      gl.useProgram(program);
      gl.bindVertexArray(mesh.vao);
      gl.uniformMatrix4fv(uniforms.viewProjection, false, viewProjection);
      gl.uniform3fv(uniforms.eye, eye);
      const { halfWidth, frontZ, backZ } = BUS_SIZE;
      gl.uniform4f(uniforms.shadow, shadow.across, shadow.along, shadow.yaw, shadow.strength);
      gl.uniform3f(uniforms.footprint, (frontZ + backZ) / 2, halfWidth, (backZ - frontZ) / 2);
      gl.drawArrays(gl.TRIANGLES, 0, count);
    },
  };
}
