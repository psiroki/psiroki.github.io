// Plays the pieces of composer.js on a small rack of synthesizers. The arpeggio
// always plays along, but it can only be heard while the bus is sliding.

import { filter, frequency, gain, noiseBuffer } from './tools.js';

const LOOK_AHEAD = 0.3; // seconds of notes kept scheduled in advance

/** The echo of a room, as fading stereo noise. */
function roomEcho(ctx, seconds) {
  const length = Math.floor(seconds * ctx.sampleRate);
  const buffer = ctx.createBuffer(2, length, ctx.sampleRate);
  for (let c = 0; c < 2; c++) {
    const data = buffer.getChannelData(c);
    let last = 0;
    for (let i = 0; i < length; i++) {
      // Duller and quieter as it fades.
      const t = i / length;
      last += (Math.random() * 2 - 1 - last) * (0.75 - 0.6 * t);
      data[i] = last * (1 - t) ** 2.5;
    }
  }
  return buffer;
}

/** Everything one piece is played through, so that it can be faded out as a whole. */
function createRack(ctx, destination, bpm) {
  const out = gain(ctx, 1, destination);

  const room = ctx.createConvolver();
  room.buffer = roomEcho(ctx, 1.9);
  room.connect(gain(ctx, 0.55, out));

  // Echoes on every dotted eighth, each one duller.
  const delay = ctx.createDelay(1.5), feedback = gain(ctx, 0.38, delay);
  delay.delayTime.value = (60 / bpm) * 0.75;
  const dull = filter(ctx, 'lowpass', 2400, 0.3, feedback);
  delay.connect(dull);
  dull.connect(gain(ctx, 0.5, out));
  dull.connect(gain(ctx, 0.15, room));

  /** A channel of the mixer: volume, position from left to right, and effects. */
  function channel(volume, { pan = 0, reverb = 0, echo = 0, into = out } = {}) {
    const input = gain(ctx, volume);
    const panner = ctx.createStereoPanner();
    panner.pan.value = pan;
    input.connect(panner).connect(into);
    if (reverb) input.connect(gain(ctx, reverb, room));
    if (echo) input.connect(gain(ctx, echo, delay));
    return input;
  }

  // The kick makes room for itself by pushing these down for a moment.
  const pumped = gain(ctx, 1, out);
  const slide = gain(ctx, 0, out);
  return {
    out, pumped, slide,
    drums: channel(1, { reverb: 0.05 }),
    snare: channel(1, { reverb: 0.28 }),
    hats: channel(1, { pan: 0.2 }),
    bass: channel(1, { into: pumped }),
    keysLeft: channel(1, { pan: -0.45, reverb: 0.25, into: pumped }),
    keysRight: channel(1, { pan: 0.45, reverb: 0.25, into: pumped }),
    lead: channel(1, { reverb: 0.25, echo: 0.4 }),
    pluck: channel(1, { pan: -0.25, reverb: 0.2, echo: 0.35, into: pumped }),
    arpeggio: channel(1, { pan: 0.25, reverb: 0.15, into: slide }),
  };
}

export function createMusicPlayer(ctx, destination) {
  let rack = null;

  /** Attack, decay to a level, hold, release. Returns the gain and when it ends. */
  function shape(at, length, { attack, decay = 0.1, level = 1, release, volume }, into) {
    const node = gain(ctx, 0, into);
    const g = node.gain, off = Math.max(at + attack + 0.005, at + length);
    g.setValueAtTime(0, at);
    g.linearRampToValueAtTime(volume, at + attack);
    g.setTargetAtTime(volume * level, at + attack, decay / 3);
    g.setTargetAtTime(0, off, release / 4);
    return { node, end: off + release * 1.4 };
  }

  function oscillator(type, hertz, detune, at, end, into) {
    const osc = ctx.createOscillator();
    osc.type = type;
    osc.frequency.value = hertz;
    osc.detune.value = detune;
    osc.connect(into);
    osc.start(at);
    osc.stop(end);
    osc.onended = () => release(into);
    return osc;
  }

  /** A filter for one note. Updating it a few hundred times a second is plenty, and
   *  far cheaper than the default of once per sample. */
  function sweep(type, hertz, q, into) {
    const node = filter(ctx, type, hertz, q, into);
    node.frequency.automationRate = 'k-rate';
    node.following = into;
    return node;
  }

  /** Unplugs the nodes of a finished note, or they would keep costing time. */
  function release(node) {
    for (; node; node = node.following) node.disconnect();
  }

  function noise(at, length, type, hertz, q, volume, into) {
    const { node, end } = shape(at, 0, { attack: 0.001, release: length, volume }, into);
    const source = ctx.createBufferSource();
    source.buffer = noiseBuffer(ctx);
    source.loop = true;
    const tint = sweep(type, hertz, q, node);
    source.connect(tint);
    source.start(at, Math.random());
    source.stop(end);
    source.onended = () => release(tint);
  }

  /** A short bright note whose filter snaps shut. */
  function plucked(at, length, pitch, volume, into) {
    const hertz = frequency(pitch);
    const { node, end } = shape(at, length, { attack: 0.003, decay: 0.12, level: 0.2, release: 0.12, volume }, into);
    const tint = sweep('lowpass', 600, 5, node);
    tint.frequency.setValueAtTime(Math.min(9000, hertz * 7), at);
    tint.frequency.setTargetAtTime(hertz * 1.3, at, 0.05);
    oscillator('sawtooth', hertz, -5, at, end, tint);
    oscillator('square', hertz, 6, at, end, tint);
  }

  const voices = {
    bass(at, length, pitch, volume) {
      const hertz = frequency(pitch);
      const { node, end } = shape(at, length, { attack: 0.004, decay: 0.25, level: 0.65, release: 0.07, volume: 0.11 * volume }, rack.bass);
      const tint = sweep('lowpass', 300, 6, node);
      tint.frequency.setValueAtTime(500 + 1100 * volume, at);
      tint.frequency.setTargetAtTime(260, at, 0.07);
      oscillator('sawtooth', hertz, 0, at, end, tint);
      oscillator('sawtooth', hertz, 9, at, end, tint);
      oscillator('triangle', hertz, 0, at, end, node);
    },

    pad(at, length, pitch, volume) {
      const hertz = frequency(pitch);
      [[rack.keysLeft, -11], [rack.keysRight, 10]].forEach(([into, detune]) => {
        const { node, end } = shape(at, length, { attack: 0.12, decay: 1, level: 0.8, release: 0.5, volume: 0.052 * volume }, into);
        const tint = sweep('lowpass', 700, 1.2, node);
        // Opens slowly and closes again.
        tint.frequency.setValueAtTime(650, at);
        tint.frequency.linearRampToValueAtTime(2300, at + length * 0.6);
        tint.frequency.linearRampToValueAtTime(900, end);
        oscillator('sawtooth', hertz, detune, at, end, tint);
        oscillator('sawtooth', hertz, detune * -0.4, at, end, tint);
      });
    },

    piano(at, length, pitch, volume) {
      // An electric piano: one sine wave shaking another, harder when struck harder.
      const hertz = frequency(pitch);
      const into = pitch % 2 ? rack.keysLeft : rack.keysRight;
      const { node, end } = shape(at, length, { attack: 0.003, decay: 0.9, level: 0.3, release: 0.2, volume: 0.1 * volume }, into);
      const carrier = oscillator('sine', hertz, 0, at, end, node);
      for (const [ratio, depth, fade] of [[1, 1.3, 0.35], [14, 0.35, 0.04]]) {
        const amount = gain(ctx, 0, carrier.frequency);
        amount.gain.setValueAtTime(hertz * depth * volume, at);
        amount.gain.setTargetAtTime(hertz * depth * 0.15, at, fade);
        oscillator('sine', Math.min(hertz * ratio, 9000), 0, at, end, amount);
      }
    },

    organ(at, length, pitch, volume) {
      const hertz = frequency(pitch);
      [[rack.keysLeft, -6], [rack.keysRight, 6]].forEach(([into, detune]) => {
        const { node, end } = shape(at, length, { attack: 0.015, level: 0.85, release: 0.12, volume: 0.036 * volume }, into);
        const tint = sweep('lowpass', 1900, 0.8, node);
        oscillator('square', hertz, detune, at, end, tint);
        oscillator('sine', hertz * 2, detune, at, end, node);
      });
    },

    lead(at, length, pitch, volume) {
      const hertz = frequency(pitch);
      const { node, end } = shape(at, length, { attack: 0.02, decay: 0.3, level: 0.75, release: 0.16, volume: 0.15 * volume }, rack.lead);
      const tint = sweep('lowpass', 2600, 2, node);
      tint.frequency.setValueAtTime(1300, at);
      tint.frequency.linearRampToValueAtTime(3100, at + 0.07);
      tint.frequency.setTargetAtTime(1900, at + 0.07, 0.3);
      const tones = [oscillator('sawtooth', hertz, -7, at, end, tint), oscillator('sawtooth', hertz, 7, at, end, tint),
        oscillator('square', hertz / 2, 0, at, end, gain(ctx, 0.35, tint))];
      // Slides up into the note, and long notes start to sing after a while.
      const vibrato = gain(ctx, 0);
      vibrato.gain.setValueAtTime(0, at + 0.25);
      vibrato.gain.linearRampToValueAtTime(length > 0.5 ? 14 : 0, at + 0.6);
      oscillator('sine', 5.3, 0, at, end, vibrato);
      for (const osc of tones) {
        vibrato.connect(osc.detune);
        const target = osc.frequency.value;
        osc.frequency.setValueAtTime(target * 0.965, at);
        osc.frequency.exponentialRampToValueAtTime(target, at + 0.05);
      }
    },

    pluck: (at, length, pitch, volume) => plucked(at, length, pitch, 0.06 * volume, rack.pluck),
    arpeggio: (at, length, pitch, volume) => plucked(at, length, pitch, 0.15 * volume, rack.arpeggio),

    kick(at, length, pitch, volume) {
      const { node, end } = shape(at, 0.06, { attack: 0.001, decay: 0.3, level: 0.6, release: 0.22, volume: 0.4 * volume }, rack.drums);
      const osc = oscillator('sine', 50, 0, at, end, node);
      osc.frequency.setValueAtTime(190, at);
      osc.frequency.exponentialRampToValueAtTime(49, at + 0.09);
      noise(at, 0.02, 'highpass', 2500, 0.7, 0.12 * volume, rack.drums);
      const pump = rack.pumped.gain;
      pump.setTargetAtTime(1 - 0.4 * volume, at, 0.006);
      pump.setTargetAtTime(1, at + 0.07, 0.07);
    },

    snare(at, length, pitch, volume) {
      noise(at, 0.26, 'bandpass', 2100, 0.5, 0.3 * volume, rack.snare);
      noise(at, 0.1, 'highpass', 5000, 0.5, 0.13 * volume, rack.snare);
      const { node, end } = shape(at, 0.02, { attack: 0.001, release: 0.14, volume: 0.2 * volume }, rack.snare);
      oscillator('triangle', 190, 0, at, end, node).frequency.exponentialRampToValueAtTime(150, end);
    },

    hat: (at, length, pitch, volume) => noise(at, 0.05, 'highpass', 8500, 0.8, 0.24 * volume, rack.hats),
    openHat: (at, length, pitch, volume) => noise(at, 0.3, 'highpass', 7500, 0.8, 0.2 * volume, rack.hats),
    crash: (at, length, pitch, volume) => noise(at, 1.8, 'highpass', 4800, 0.4, 0.15 * volume, rack.snare),

    tom(at, length, pitch, volume) {
      const hertz = frequency(pitch);
      const { node, end } = shape(at, 0.05, { attack: 0.002, release: 0.3, volume: 0.26 * volume }, rack.snare);
      const osc = oscillator('sine', hertz, 0, at, end, node);
      osc.frequency.setValueAtTime(hertz * 1.6, at);
      osc.frequency.exponentialRampToValueAtTime(hertz * 0.8, at + 0.2);
    },
  };

  let piece = null, next = 0;
  let beat = 0, clock = 0; // the piece is at this beat at this time

  return {
    /** Starts a piece from its beginning. */
    play(newPiece) {
      if (rack) {
        const old = rack.out;
        old.gain.setTargetAtTime(0, ctx.currentTime, 0.05);
        // An offline context can't wait in real time, but it never changes pieces.
        setTimeout(() => old.disconnect(), 800);
      }
      piece = newPiece;
      rack = createRack(ctx, destination, piece.bpm);
      next = 0;
      beat = 0;
      clock = ctx.currentTime + 0.1;
    },

    /** Call often. tempo: 1 is the piece's own. */
    update({ sliding = false, tempo = 1 } = {}) {
      if (!piece) return;
      const now = ctx.currentTime;
      rack.slide.gain.setTargetAtTime(sliding ? 1 : 0, now, sliding ? 0.05 : 0.3);

      const beatsPerSecond = (piece.bpm * tempo) / 60;
      if (now > clock) {
        beat += (now - clock) * beatsPerSecond;
        clock = now;
      }
      const until = beat + (now + LOOK_AHEAD - clock) * beatsPerSecond;
      for (;;) {
        const round = Math.floor(next / piece.notes.length);
        const note = piece.notes[next % piece.notes.length];
        const noteBeat = note.beat + round * piece.beats;
        if (noteBeat > until) break;
        next++;
        const at = clock + (noteBeat - beat) / beatsPerSecond;
        // After a hiccup, leave out what's late instead of playing it all at once.
        if (at >= now) voices[note.voice](at, note.length / beatsPerSecond, note.pitch, note.volume);
      }
    },
  };
}
