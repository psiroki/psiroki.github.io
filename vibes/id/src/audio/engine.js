// The sounds that last as long as something goes on: the diesel engine, sliding
// tyres, the shoulder, the nitro and the horn.

import { drone, filter, gain, hiss } from './tools.js';

const IDLE = 34, REVVED = 88; // hertz
// Speeds (m/s, slow setting) where the next gear comes in.
const GEARS = [0, 5, 10.5, 17, 27];
const SHIFT_BACK = 1.5; // slower than this below a gear's start before shifting down

const HORN = [311, 392]; // hertz: a friendly major third

export function createEngineSound(ctx, destination) {
  // Engine: detuned saws, plus a clatter of noise in the same rhythm.
  const engineOut = gain(ctx, 0, destination);
  const muffler = filter(ctx, 'lowpass', 300, 1.5, engineOut);
  const mix = gain(ctx, 0.3, muffler);
  const saws = [[1, 'sawtooth', 0], [1, 'sawtooth', 14], [0.5, 'square', 0], [2, 'sawtooth', -9]]
    .map(([ratio, type, detune]) => {
      const osc = drone(ctx, type, IDLE * ratio, mix);
      osc.detune.value = detune;
      return { osc, ratio };
    });
  const clatter = gain(ctx, 0.02, filter(ctx, 'bandpass', 950, 0.8, engineOut));
  hiss(ctx, clatter);
  const beat = gain(ctx, 0.05, clatter.gain);
  saws.push({ osc: drone(ctx, 'sawtooth', IDLE / 2, beat), ratio: 0.5 });

  // Tyres: mostly breath, with only a hint of a squeal.
  const tyres = gain(ctx, 0, destination);
  hiss(ctx, filter(ctx, 'bandpass', 1050, 5, gain(ctx, 1.1, tyres)));
  const squeal = drone(ctx, 'triangle', 830, gain(ctx, 0.13, tyres));
  drone(ctx, 'sine', 7, gain(ctx, 25, squeal.frequency));

  const shoulder = gain(ctx, 0, destination);
  const gravel = gain(ctx, 0.6, shoulder);
  hiss(ctx, filter(ctx, 'lowpass', 420, 0.7, gravel));
  const bumps = drone(ctx, 'sine', 11, gain(ctx, 0.4, gravel.gain));

  const nitro = gain(ctx, 0, destination);
  const jet = filter(ctx, 'bandpass', 700, 0.7, nitro);
  hiss(ctx, jet);

  const horn = gain(ctx, 0, filter(ctx, 'lowpass', 1900, 0.8, destination));
  for (const hertz of HORN) {
    drone(ctx, 'sawtooth', hertz, gain(ctx, 0.5, horn));
    drone(ctx, 'square', hertz * 1.004, gain(ctx, 0.25, horn));
  }

  let gear = 0;

  return {
    /** Call every frame. bus: see bus.js. rate: the speed setting. */
    update(bus, { rate = 1, hornOn = false, silent = false } = {}) {
      const now = ctx.currentTime;
      const glide = (param, value, time) => param.setTargetAtTime(value, now, time);

      while (gear < GEARS.length - 1 && bus.speed > GEARS[gear + 1]) gear++;
      while (gear > 0 && bus.speed < GEARS[gear] - SHIFT_BACK) gear--;
      const top = GEARS[gear + 1] ?? 42;
      let revs = (bus.speed - GEARS[gear] * 0.55) / (top - GEARS[gear] * 0.55);
      revs = Math.min(1, Math.max(0, revs));
      if (bus.airborne) revs = Math.min(1.25, revs + 0.35); // nothing to push against

      const hertz = (IDLE + (REVVED - IDLE) * revs) * (1 + 0.1 * (rate - 1));
      for (const { osc, ratio } of saws) glide(osc.frequency, hertz * ratio, 0.07);
      glide(muffler.frequency, 260 + 650 * revs + (bus.burning ? 500 : 0), 0.1);
      glide(engineOut.gain, silent ? 0 : 0.10 + 0.05 * revs, 0.08);

      const slip = Math.abs(bus.yaw - bus.course);
      const sliding = bus.drifting && !silent ? Math.min(1, Math.max(0, slip - 0.1) / 0.4) : 0;
      glide(tyres.gain, sliding * 0.12, 0.06);
      glide(squeal.frequency, 780 + 160 * sliding, 0.1);

      glide(shoulder.gain, silent ? 0 : bus.shoulder * Math.min(1, bus.speed / 10) * 0.3, 0.05);
      glide(bumps.frequency, 5 + bus.speed * 0.5, 0.1);

      glide(nitro.gain, bus.burning && !silent ? 0.2 : 0, bus.burning ? 0.05 : 0.2);
      glide(jet.frequency, bus.burning ? 1300 : 500, 0.35);

      glide(horn.gain, hornOn && !silent ? 0.14 : 0, 0.02);
    },
  };
}
