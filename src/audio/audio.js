// All the sound of the game. Browsers only allow sound after the player has pressed
// something, so nothing exists until unlock() has been called from such a moment.

import { compose } from './composer.js';
import { createEffectSounds } from './effects.js';
import { createEngineSound } from './engine.js';
import { createMusicPlayer } from './music.js';
import { gain } from './tools.js';
import { channelSeed } from '../noise.js';

const MUSIC_VOLUME = 0.95, EFFECTS_VOLUME = 0.7, OVERALL_VOLUME = 0.8;
const PAUSED_MUSIC = 0.35;

/** Volume controls and a limiter in front of the speakers. */
export function createMixer(ctx) {
  const limiter = ctx.createDynamicsCompressor();
  limiter.threshold.value = -10;
  limiter.knee.value = 6;
  limiter.ratio.value = 14;
  limiter.attack.value = 0.003;
  limiter.release.value = 0.2;
  limiter.connect(gain(ctx, OVERALL_VOLUME, ctx.destination));
  return { music: gain(ctx, MUSIC_VOLUME, limiter), effects: gain(ctx, EFFECTS_VOLUME, limiter) };
}

export function createAudio() {
  let ctx = null, mixer, engine, effects, player;
  let seed = null;
  let wasBurning = false;

  function build() {
    const Context = globalThis.AudioContext;
    if (!Context) return;
    ctx = new Context({ latencyHint: 'interactive' });
    mixer = createMixer(ctx);
    engine = createEngineSound(ctx, mixer.effects);
    effects = createEffectSounds(ctx, mixer.effects);
    player = createMusicPlayer(ctx, mixer.music);
    if (seed !== null) player.play(compose(channelSeed(seed, 'music')));
  }

  const running = () => ctx?.state === 'running';

  return {
    get state() { return ctx?.state ?? 'none'; },

    /** Call whenever the player presses something. Cheap once the sound is on. */
    unlock() {
      if (running() || document.hidden) return;
      if (!ctx) build();
      ctx?.resume().catch(() => {}); // not allowed yet: the next press tries again
    },

    /** Silence while the page is hidden, because nothing updates the sounds then. */
    setHidden(hidden) {
      if (!ctx) return;
      if (hidden) ctx.suspend();
      else ctx.resume().catch(() => {});
    },

    /** The tune of a road, from its beginning. */
    playTune(newSeed) {
      seed = newSeed;
      if (ctx) player.play(compose(channelSeed(seed, 'music')));
    },

    /** A short sound: a function name of effects.js. */
    play(name, ...args) {
      if (running()) effects[name](...args);
    },

    /** Call every frame. sound: { music, effects } switches. */
    update(bus, { rate, hornOn, paused, sound }) {
      if (!running()) return;
      const now = ctx.currentTime;
      mixer.music.gain.setTargetAtTime(sound.music ? MUSIC_VOLUME * (paused ? PAUSED_MUSIC : 1) : 0, now, 0.08);
      mixer.effects.gain.setTargetAtTime(sound.effects ? EFFECTS_VOLUME : 0, now, 0.03);
      if (bus.burning && !wasBurning && !paused) effects.ignite();
      wasBurning = bus.burning;
      engine.update(bus, { rate, hornOn, silent: paused });
      player.update({ sliding: bus.drifting && !paused, tempo: 1 + 0.07 * (rate - 1) });
    },
  };
}
