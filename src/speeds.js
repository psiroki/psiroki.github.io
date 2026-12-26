// The speed settings. They speed up the game's clock rather than change how the bus
// drives, so bends, jumps and loops work the same way at every setting. Only the
// steering is toned down to match (see bus.js).

import { texts } from './texts.js';

export const SPEEDS = [
  { name: 'slow', rate: 1, symbol: '🐌', text: texts.slow },
  { name: 'normal', rate: 2, symbol: '🚌', text: texts.normal },
  { name: 'fast', rate: 3, symbol: '🚀', text: texts.fast },
];
const DEFAULT = SPEEDS[1];
const STORAGE_KEY = 'ikarus-drift-speed';

export const nextSpeed = (speed) => SPEEDS[(SPEEDS.indexOf(speed) + 1) % SPEEDS.length];

/** The last one chosen in this browser. */
export function loadSpeed() {
  try {
    const name = localStorage.getItem(STORAGE_KEY);
    return SPEEDS.find((speed) => speed.name === name) ?? DEFAULT;
  } catch {
    return DEFAULT; // storage can be switched off
  }
}

export function saveSpeed(speed) {
  try {
    localStorage.setItem(STORAGE_KEY, speed.name);
  } catch { /* then it's only for this visit */ }
}
