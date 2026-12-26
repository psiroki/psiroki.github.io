import { createProgram } from './context.js';

const SIZES = [3, 1, 3, 1, 1]; // position, size in metres, colour, alpha, glow

const VERTEX = `
#version 300 es
layout(location = 0) in vec3 position;
layout(location = 1) in float size;
layout(location = 2) in vec3 colour;
layout(location = 3) in float alpha;
layout(location = 4) in float glow;
uniform mat4 viewProjection;
uniform float pixelsPerMetre; // at a distance of one metre
out vec4 vColour;
void main() {
  gl_Position = viewProjection * vec4(position, 1.0);
  gl_PointSize = min(size * pixelsPerMetre / gl_Position.w, 400.0);
  // Premultiplied. With less alpha than colour, it adds light instead of covering.
  vColour = vec4(pow(colour, vec3(1.0 / 2.2)), 1.0 - glow) * alpha;
}`;

const FRAGMENT = `
#version 300 es
precision highp float;
in vec4 vColour;
out vec4 outColour;
void main() {
  float r = length(gl_PointCoord - 0.5) * 2.0;
  outColour = vColour * (1.0 - smoothstep(0.45, 1.0, r));
}`;

export function createParticleRenderer(gl) {
  const { program, uniforms } = createProgram(gl, VERTEX, FRAGMENT);
  const vao = gl.createVertexArray(), buffer = gl.createBuffer();
  const stride = SIZES.reduce((a, b) => a + b);
  gl.bindVertexArray(vao);
  gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
  let offset = 0;
  SIZES.forEach((size, location) => {
    gl.enableVertexAttribArray(location);
    gl.vertexAttribPointer(location, size, gl.FLOAT, false, stride * 4, offset * 4);
    offset += size;
  });

  return {
    /** Draw last. */
    draw(viewProjection, fovY, vertices) {
      if (!vertices.length) return;
      gl.useProgram(program);
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
      gl.bufferData(gl.ARRAY_BUFFER, vertices, gl.DYNAMIC_DRAW);
      gl.uniformMatrix4fv(uniforms.viewProjection, false, viewProjection);
      gl.uniform1f(uniforms.pixelsPerMetre, gl.drawingBufferHeight / (2 * Math.tan(fovY / 2)));
      gl.enable(gl.BLEND);
      gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      gl.depthMask(false);
      gl.drawArrays(gl.POINTS, 0, vertices.length / stride);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
    },
  };
}
