// A seed is three pictures out of 16, which makes 4096 roads.

export const PICTURES = [
  ['macska', '🐱'], ['kutya', '🐶'], ['lo', '🐴'], ['tehen', '🐮'],
  ['malac', '🐷'], ['beka', '🐸'], ['csiga', '🐌'], ['hal', '🐟'],
  ['traktor', '🚜'], ['vonat', '🚂'], ['hajo', '⛵'], ['alma', '🍎'],
  ['fagyi', '🍦'], ['torta', '🎂'], ['labda', '⚽'], ['csillag', '⭐'],
];
export const SEED_COUNT = PICTURES.length ** 3;

const parts = (seed) => [seed >> 8, (seed >> 4) & 15, seed & 15].map((i) => PICTURES[i]);

export const seedToName = (seed) => parts(seed).map(([name]) => name).join('-');
export const seedToPictures = (seed) => parts(seed).map(([, picture]) => picture).join('');

/** Accents and capitals don't matter. Returns null if it isn't a valid name. */
export function nameToSeed(name) {
  const words = name.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase().split('-');
  const indices = words.map((word) => PICTURES.findIndex(([known]) => known === word));
  if (indices.length !== 3 || indices.includes(-1)) return null;
  return indices.reduce((seed, i) => seed * 16 + i, 0);
}
