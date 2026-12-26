// Short sounds for things that happen. Each takes the time to start at.

import { burst, frequency, tone } from './tools.js';

export function createEffectSounds(ctx, destination) {
  const now = () => ctx.currentTime + 0.005;
  const melody = (at, notes, gap, options) => notes.forEach((midi, i) =>
    tone(ctx, destination, { at: at + i * gap, from: frequency(midi), type: 'triangle', ...options }));

  return {
    /** Wheee! Lasts about as long as the flight. */
    jump(rate = 1, at = now()) {
      const length = 1.1 / Math.sqrt(rate);
      const up = tone(ctx, destination, { at, type: 'triangle', from: 440, to: 1050, attack: 0.05, hold: length * 0.5, release: length * 0.5, volume: 0.15 });
      const wobble = ctx.createOscillator(), depth = ctx.createGain();
      wobble.frequency.value = 9;
      depth.gain.value = 18;
      wobble.connect(depth).connect(up.frequency);
      wobble.start(at);
      wobble.stop(at + length + 0.1);
    },

    land(at = now()) {
      tone(ctx, destination, { at, from: 130, to: 45, release: 0.28, volume: 0.7 });
      burst(ctx, destination, { at, type: 'lowpass', from: 900, to: 150, release: 0.22, volume: 0.35 });
      // The springs.
      tone(ctx, destination, { at: at + 0.09, type: 'triangle', from: 210, to: 330, release: 0.12, volume: 0.1 });
    },

    straight(at = now()) {
      melody(at + 0.08, [79, 84, 88, 91], 0.07, { release: 0.35, volume: 0.15 });
    },

    canisterFull(at = now()) {
      melody(at, [84, 91], 0.1, { type: 'sine', release: 0.5, volume: 0.17 });
    },

    ignite(at = now()) {
      burst(ctx, destination, { at, from: 300, to: 2400, q: 0.8, attack: 0.05, release: 0.35, volume: 1.2 });
      tone(ctx, destination, { at, type: 'sawtooth', from: 90, to: 260, release: 0.3, volume: 0.2 });
    },

    finish(at = now()) {
      melody(at, [67, 72, 76], 0.13, { type: 'square', release: 0.2, volume: 0.09 });
      for (const midi of [72, 76, 79, 84]) {
        tone(ctx, destination, { at: at + 0.42, type: 'square', from: frequency(midi), hold: 0.35, release: 0.5, volume: 0.06 });
      }
    },

    click(at = now()) {
      tone(ctx, destination, { at, type: 'triangle', from: 660, to: 880, hold: 0.02, release: 0.1, volume: 0.3 });
    },
  };
}
