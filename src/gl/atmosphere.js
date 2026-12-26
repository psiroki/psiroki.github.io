// Sky colours and fog, shared by every shader so that distant things blend into
// exactly the sky behind them.

import { normalize } from '../math.js';

export const SUN = normalize([0.45, 0.62, -0.65]);

export const ATMOSPHERE = `
const vec3 SUN = vec3(${SUN.map((v) => v.toFixed(5)).join(', ')});

// Linear colour of the sky without clouds.
vec3 skyColour(vec3 dir) {
  vec3 horizon = vec3(0.50, 0.72, 0.92);
  vec3 zenith = vec3(0.05, 0.22, 0.62);
  vec3 below = vec3(0.16, 0.40, 0.74);
  vec3 colour = dir.y > 0.0
    ? mix(horizon, zenith, 1.0 - exp(-2.6 * dir.y))
    : mix(horizon, below, 1.0 - exp(3.0 * dir.y));
  float glow = max(dot(dir, SUN), 0.0);
  return colour + vec3(1.0, 0.82, 0.5) * (0.22 * pow(glow, 12.0));
}

vec3 withFog(vec3 colour, vec3 fromEye) {
  float d = length(fromEye) * 0.0019;
  return mix(colour, skyColour(fromEye / max(length(fromEye), 0.001)), 1.0 - exp(-d * d));
}

vec4 toScreen(vec3 colour) {
  return vec4(pow(min(colour, 1.0), vec3(1.0 / 2.2)), 1.0);
}`;
