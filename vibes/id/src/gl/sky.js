// Sky with two layers of clouds: one high above, and a sea of clouds below the road.

import { createProgram } from './context.js';
import { ATMOSPHERE } from './atmosphere.js';
import { cross, normalize, scale } from '../math.js';

const VERTEX = `
#version 300 es
uniform vec3 forward, right, up; // right and up are scaled to the view size
out vec3 direction;
void main() {
  vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
  direction = forward + right * p.x + up * p.y;
  gl_Position = vec4(p, 0.0, 1.0);
}`;

const FRAGMENT = `
#version 300 es
precision highp float;
uniform vec3 eye;
in vec3 direction;
out vec4 outColour;
${ATMOSPHERE}
float hash(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
             mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float clouds(vec2 p) {
  float sum = 0.0, size = 0.5;
  for (int i = 0; i < 4; i++) {
    sum += size * noise(p);
    p = mat2(1.6, 1.2, -1.2, 1.6) * p + 7.3;
    size *= 0.5;
  }
  return sum;
}
void main() {
  vec3 dir = normalize(direction);
  vec3 colour = skyColour(dir);
  colour += vec3(1.0, 0.9, 0.7) * smoothstep(0.9990, 0.9994, dot(dir, SUN));

  float layer = dir.y > 0.0 ? 420.0 : -130.0;
  float distance = (layer - eye.y) / dir.y;
  if (distance > 0.0 && distance < 6000.0) {
    vec2 at = (eye.xz + dir.xz * distance) / (dir.y > 0.0 ? 330.0 : 120.0);
    float density = clouds(at);
    float cover = dir.y > 0.0 ? smoothstep(0.50, 0.66, density) * 0.9 : smoothstep(0.42, 0.58, density);
    // Compare with the density towards the sun for a hint of volume.
    float lit = clamp(0.5 + 3.0 * (density - clouds(at + SUN.xz * 0.25)), 0.0, 1.0);
    vec3 cloud = mix(vec3(0.62, 0.74, 0.90), vec3(1.0, 0.99, 0.97), lit);
    float haze = exp(-distance * (dir.y > 0.0 ? 0.0006 : 0.0016));
    colour = mix(colour, cloud, cover * haze);
  }
  outColour = toScreen(colour);
}`;

export function createSky(gl) {
  const { program, uniforms } = createProgram(gl, VERTEX, FRAGMENT);
  const vao = gl.createVertexArray();

  return {
    /** Draw first: it fills the screen and leaves the depth buffer alone. */
    draw({ eye, forward, up, fovY, aspect }) {
      const right = normalize(cross(forward, up));
      const half = Math.tan(fovY / 2);
      gl.useProgram(program);
      gl.bindVertexArray(vao);
      gl.uniform3fv(uniforms.eye, eye);
      gl.uniform3fv(uniforms.forward, forward);
      gl.uniform3fv(uniforms.right, scale(right, half * aspect));
      gl.uniform3fv(uniforms.up, scale(cross(right, forward), half));
      gl.disable(gl.DEPTH_TEST);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.enable(gl.DEPTH_TEST);
    },
  };
}
