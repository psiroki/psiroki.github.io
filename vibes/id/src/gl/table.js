// The surface the bus stands on in the model viewer, with a soft shadow. It fades
// into the background colour, so it has no visible edge.

import { BUS_SIZE } from './bus-mesh.js';
import { createProgram, createVertexArray } from './context.js';

const RADIUS = 22;

const VERTEX = `
#version 300 es
layout(location = 0) in vec2 position;
uniform mat4 viewProjection;
out vec2 vPosition;
void main() {
  vPosition = position;
  gl_Position = viewProjection * vec4(position.x, 0.0, position.y, 1.0);
}`;

const FRAGMENT = `
#version 300 es
precision highp float;
uniform vec3 background;
uniform vec4 footprint; // centre z, half width, half length, fade radius
in vec2 vPosition;
out vec4 outColour;
void main() {
  vec2 q = abs(vPosition - vec2(0.0, footprint.x)) - footprint.yz + 0.5;
  float outside = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.5;
  float shadow = 0.6 * (1.0 - smoothstep(-0.7, 0.9, outside));
  vec3 surface = vec3(0.80, 0.83, 0.84) * (1.0 - shadow);
  float fade = smoothstep(0.3, 1.0, length(vPosition) / footprint.w);
  outColour = vec4(mix(surface, background, fade), 1.0);
}`;

export function createTable(gl) {
  const { program, uniforms } = createProgram(gl, VERTEX, FRAGMENT);
  const r = RADIUS;
  const { vao } = createVertexArray(gl, new Float32Array([-r, -r, -r, r, r, -r, r, r]), [2]);
  const { halfWidth, frontZ, backZ } = BUS_SIZE;

  return {
    draw(viewProjection, background) {
      gl.useProgram(program);
      gl.bindVertexArray(vao);
      gl.uniformMatrix4fv(uniforms.viewProjection, false, viewProjection);
      gl.uniform3fv(uniforms.background, background);
      gl.uniform4f(uniforms.footprint, (frontZ + backZ) / 2, halfWidth, (backZ - frontZ) / 2, RADIUS);
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    },
  };
}
