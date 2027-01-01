// Puts the programs together from shaders.glsl, which the native version uses too. The format is
// described at the top of that file.
const sections = {};
export async function loadShaders() {
  const text = await (await fetch(new URL('../shaders.glsl', import.meta.url))).text();
  for (const part of text.split(/^\/\/#/m).slice(1)) { const end = part.indexOf('\n'); sections[part.slice(0, end).trim()] = part.slice(end + 1); }
}
// { name: [vertex source, fragment source] } for one quality level.
export function programs({ lights, taps, ripples }) {
  const numbers = { LIGHTS: lights, TAPS: taps, RIPPLES: Number(ripples), PLAIN: 0, RAW: 0 };
  const build = names => {
    const body = names.trim().split(/\s+/).map(n => sections[n]).join('\n');
    // Only the numbers it uses, so that quality levels can share the shaders that don't differ.
    return '#version 300 es\n' + Object.entries(numbers).filter(([k]) => body.includes(k)).map(([k, v]) => `#define ${k} ${v}\n`).join('') + body;
  };
  return Object.fromEntries(sections.PROGRAMS.trim().split('\n').map(line => { const [name, parts] = line.split(':'); return [name, parts.split('|').map(build)]; }));
}
