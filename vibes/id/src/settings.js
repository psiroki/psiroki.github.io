// Settings that step through a few choices and are remembered in this browser.

import { texts } from './texts.js';

function createSetting(key, choices, initial) {
  const storageKey = `ikarus-drift-${key}`;
  let current = choices.find(({ name }) => name === initial);
  try {
    const saved = localStorage.getItem(storageKey);
    current = choices.find(({ name }) => name === saved) ?? current;
  } catch { /* storage can be switched off */ }

  return {
    get current() { return current; },
    next() {
      current = choices[(choices.indexOf(current) + 1) % choices.length];
      try {
        localStorage.setItem(storageKey, current.name);
      } catch { /* then it's only for this visit */ }
    },
  };
}

/**
 * The speeds make the game's clock run faster rather than change how the bus drives,
 * so bends, jumps and loops work the same way at every setting. Only the steering is
 * toned down to match (see bus.js).
 */
export const createSpeedSetting = () => createSetting('speed', [
  { name: 'slow', rate: 1, symbol: '🐌', text: texts.slow },
  { name: 'normal', rate: 2, symbol: '🚌', text: texts.normal },
  { name: 'fast', rate: 3, symbol: '🚀', text: texts.fast },
], 'normal');

/** Only for phones and tablets. */
export const createSteeringSetting = () => createSetting('steering', [
  { name: 'touch', symbol: '👆', text: texts.touchSteering },
  { name: 'tilt', symbol: '📱', text: texts.tiltSteering },
], 'touch');

export const createSoundSetting = () => createSetting('sound', [
  { name: 'all', music: true, effects: true, symbol: '🎵', text: texts.allSound },
  { name: 'effects', music: false, effects: true, symbol: '🔊', text: texts.noMusic },
  { name: 'none', music: false, effects: false, symbol: '🔇', text: texts.noSound },
], 'all');
