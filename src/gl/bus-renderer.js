import { buildBus } from './bus-mesh.js';
import { createProgram, createVertexArray, loadTexture } from './context.js';
import { chain, multiply, rotationX, rotationY, rotationZ, translation } from '../math.js';

const VERTEX = `
#version 300 es
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in vec4 colour;
uniform mat4 viewProjection;
uniform mat4 model;
out vec3 vNormal;
out vec2 vUv;
out vec4 vColour;
void main() {
  vNormal = mat3(model) * normal;
  vUv = uv;
  vColour = colour;
  gl_Position = viewProjection * model * vec4(position, 1.0);
}`;

const FRAGMENT = `
#version 300 es
precision highp float;
uniform sampler2D picture;
uniform vec3 sunDirection;
in vec3 vNormal;
in vec2 vUv;
in vec4 vColour;
out vec4 outColour;
void main() {
  vec3 base = mix(vColour.rgb, texture(picture, vUv).rgb, vColour.a);
  vec3 n = normalize(vNormal);
  vec3 ambient = mix(vec3(0.52, 0.50, 0.48), vec3(0.58, 0.64, 0.72), n.y * 0.5 + 0.5);
  vec3 sun = vec3(0.62, 0.58, 0.50) * max(dot(n, sunDirection), 0.0);
  outColour = vec4(pow(base * (ambient + sun), vec3(1.0 / 2.2)), 1.0);
}`;

export async function createBusRenderer(gl) {
  const mesh = buildBus();
  const { vao } = createVertexArray(gl, mesh.vertices, [3, 3, 2, 4]);
  const { program, uniforms } = createProgram(gl, VERTEX, FRAGMENT);
  const texture = await loadTexture(gl, 'assets/ikarus.webp');

  return {
    wheelRadius: mesh.wheelRadius,

    /**
     * pose.model: bus to world. pose.steer: front wheel angle, positive = left.
     * pose.spin: distance rolled in radians. pose.roll, pose.pitch: body lean.
     * pose.heave: how far the body is pushed up from its rest position.
     */
    draw(viewProjection, sunDirection, pose) {
      gl.useProgram(program);
      gl.bindVertexArray(vao);
      gl.bindTexture(gl.TEXTURE_2D, texture);
      gl.uniformMatrix4fv(uniforms.viewProjection, false, viewProjection);
      gl.uniform3fv(uniforms.sunDirection, sunDirection);

      const part = ({ first, count }, model) => {
        gl.uniformMatrix4fv(uniforms.model, false, model);
        gl.drawArrays(gl.TRIANGLES, first, count);
      };
      // The body leans around axle height; the wheels stay on the ground.
      const axle = mesh.wheelRadius;
      part(mesh.body, chain(pose.model, translation(0, axle + (pose.heave ?? 0), 0),
        rotationZ(pose.roll), rotationX(pose.pitch), translation(0, -axle, 0)));
      for (const wheel of mesh.wheels) {
        const place = multiply(pose.model, translation(...wheel.position));
        part(wheel, chain(place, rotationY(wheel.steers ? pose.steer : 0), rotationX(-pose.spin)));
      }
    },
  };
}
