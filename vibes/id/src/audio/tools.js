// Small Web Audio building blocks. Everything takes the audio context as its first
// argument, so that sounds can also be rendered to a file for checking.

export const frequency = (midi) => 440 * 2 ** ((midi - 69) / 12);

const noiseBuffers = new WeakMap();

/** Two seconds of white noise, shared. */
export function noiseBuffer(ctx) {
  let buffer = noiseBuffers.get(ctx);
  if (!buffer) {
    buffer = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate);
    const data = buffer.getChannelData(0);
    for (let i = 0; i < data.length; i++) data[i] = Math.random() * 2 - 1;
    noiseBuffers.set(ctx, buffer);
  }
  return buffer;
}

export function gain(ctx, value, destination) {
  const node = ctx.createGain();
  node.gain.value = value;
  if (destination) node.connect(destination);
  return node;
}

export function filter(ctx, type, hertz, q, destination) {
  const node = ctx.createBiquadFilter();
  node.type = type;
  node.frequency.value = hertz;
  node.Q.value = q;
  node.connect(destination);
  return node;
}

/** An oscillator that is already running. */
export function drone(ctx, type, hertz, destination) {
  const node = ctx.createOscillator();
  node.type = type;
  node.frequency.value = hertz;
  node.connect(destination);
  node.start();
  return node;
}

/** Endless noise that is already running. */
export function hiss(ctx, destination) {
  const node = ctx.createBufferSource();
  node.buffer = noiseBuffer(ctx);
  node.loop = true;
  node.connect(destination);
  node.start();
  return node;
}

/** Volume shape of a single sound: up fast, then down to nothing. */
function envelope(ctx, at, attack, hold, release, volume, destination) {
  const node = gain(ctx, 0, destination);
  node.gain.setValueAtTime(0, at);
  node.gain.linearRampToValueAtTime(volume, at + attack);
  node.gain.setValueAtTime(volume, at + attack + hold);
  node.gain.exponentialRampToValueAtTime(0.0001, at + attack + hold + release);
  node.gain.setValueAtTime(0, at + attack + hold + release);
  return node;
}

/**
 * One tone. from, to: hertz. Times are in seconds.
 */
export function tone(ctx, destination, {
  at, type = 'sine', from, to = from, attack = 0.005, hold = 0, release = 0.2, volume = 0.2, detune = 0,
}) {
  const end = at + attack + hold + release;
  const osc = ctx.createOscillator();
  osc.type = type;
  osc.detune.value = detune;
  osc.frequency.setValueAtTime(from, at);
  if (to !== from) osc.frequency.exponentialRampToValueAtTime(to, end);
  osc.connect(envelope(ctx, at, attack, hold, release, volume, destination));
  osc.start(at);
  osc.stop(end + 0.01);
  return osc;
}

/** One burst of filtered noise. */
export function burst(ctx, destination, {
  at, type = 'bandpass', from, to = from, q = 1, attack = 0.003, hold = 0, release = 0.2, volume = 0.2,
}) {
  const end = at + attack + hold + release;
  const shape = envelope(ctx, at, attack, hold, release, volume, destination);
  const tint = filter(ctx, type, from, q, shape);
  tint.frequency.setValueAtTime(from, at);
  if (to !== from) tint.frequency.exponentialRampToValueAtTime(to, end);
  const source = ctx.createBufferSource();
  source.buffer = noiseBuffer(ctx);
  source.loop = true;
  source.connect(tint);
  source.start(at, Math.random());
  source.stop(end + 0.01);
}
