// Dust, tyre smoke, nitro flames and stars: simple particles in world space.

import { add, addScaled, scale, sub, transformPoint } from './math.js';

const MAX = 600;

// glow 1 adds light (flames), glow 0 covers what's behind (smoke).
const KINDS = {
  dust: { life: 0.9, from: 0.5, to: 2.6, colour: [0.62, 0.50, 0.32], alpha: 0.5, glow: 0, rise: 1.6, spread: 1.6 },
  smoke: { life: 0.8, from: 0.4, to: 2.4, colour: [0.80, 0.80, 0.82], alpha: 0.4, glow: 0, rise: 1.0, spread: 1.0 },
  flame: { life: 0.3, from: 1.15, to: 0.25, colour: [1.0, 0.30, 0.03], alpha: 0.8, glow: 0.55, rise: 0.5, spread: 1.6 },
  star: { life: 0.9, from: 0.7, to: 0.1, colour: [1.0, 0.80, 0.15], alpha: 1, glow: 0.4, rise: 4.0, spread: 5.0 },
};

/** Where things come out of the bus, in its own coordinates. */
const REAR_WHEELS = [[-1.1, 0.15, 3.0], [1.1, 0.15, 3.0]];
const EXHAUSTS = [[-0.75, 0.55, 5.4], [0.75, 0.55, 5.4]];

export function createEffects() {
  let particles = [];
  const due = {};

  function emit(kind, position, velocity, up) {
    if (particles.length >= MAX) return;
    const { spread, rise } = KINDS[kind];
    const jitter = () => (Math.random() - 0.5) * spread;
    particles.push({
      kind, position, age: 0, turn: Math.random(),
      velocity: addScaled(add(velocity, [jitter(), jitter(), jitter()]), up, rise * (0.5 + Math.random())),
    });
  }

  /** How many to emit now to reach a rate per second. */
  function amount(kind, rate, dt) {
    due[kind] = rate > 0 ? (due[kind] ?? 0) + rate * dt : 0;
    const n = Math.floor(due[kind]);
    due[kind] -= n;
    return n;
  }

  return {
    clear() {
      particles = [];
    },

    /** model: the bus's matrix, velocity: its movement in m/s, up: the road's up. */
    update(bus, model, velocity, up, dt) {
      const slip = Math.abs(bus.yaw - bus.course);
      const moving = Math.min(1, bus.speed / 12);
      const trail = scale(velocity, 0.35);
      const from = (places) => transformPoint(model, places[Math.random() < 0.5 ? 0 : 1]);

      for (let n = amount('dust', 70 * bus.shoulder * moving, dt); n > 0; n--) emit('dust', from(REAR_WHEELS), trail, up);
      const sliding = bus.drifting && slip > 0.12 ? 80 * Math.min(1, slip * 2) : 0;
      for (let n = amount('smoke', sliding, dt); n > 0; n--) emit('smoke', from(REAR_WHEELS), trail, up);
      for (let n = amount('flame', bus.burning ? 240 : 0, dt); n > 0; n--) {
        // Spread over the time since the last frame, for an unbroken jet.
        emit('flame', addScaled(from(EXHAUSTS), velocity, -0.5 * dt * Math.random()), scale(velocity, 0.5), up);
      }

      for (const p of particles) {
        p.age += dt;
        p.position = addScaled(p.position, p.velocity, dt);
        p.velocity = scale(p.velocity, Math.exp(-2.2 * dt));
      }
      particles = particles.filter((p) => p.age < KINDS[p.kind].life);
    },

    /** A burst when a jump lands: stars for a straight one, dust otherwise. */
    landing(straight, model, velocity, up) {
      for (let n = 0; n < 24; n++) emit('dust', transformPoint(model, REAR_WHEELS[n % 2]), scale(velocity, 0.7), up);
      if (!straight) return;
      for (let n = 0; n < 40; n++) {
        emit('star', transformPoint(model, [(Math.random() - 0.5) * 3, 2.5, (Math.random() - 0.5) * 9]), scale(velocity, 0.95), up);
      }
    },

    /** Position 3, size, colour 3, alpha, glow; farthest first. */
    vertices(eye) {
      const distance = (p) => Math.hypot(...sub(p.position, eye));
      return new Float32Array(particles
        .map((p) => ({ p, d: distance(p) }))
        .sort((a, b) => b.d - a.d)
        .flatMap(({ p }) => {
          const k = KINDS[p.kind], t = p.age / k.life;
          return [...p.position, k.from + (k.to - k.from) * t, ...k.colour, k.alpha * (1 - t), k.glow];
        }));
    },
  };
}
