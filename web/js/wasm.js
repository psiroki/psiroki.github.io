// Loads the WASM module and wraps the generator's output buffers.
export async function loadWasm(source) {
  const env = { sin: Math.sin, cos: Math.cos, atan2: Math.atan2, exp: Math.exp, pow: Math.pow };
  const bytes = source ?? await (await fetch(new URL('../nocturnia.wasm', import.meta.url))).arrayBuffer();
  return (await WebAssembly.instantiate(bytes, { env })).instance.exports;
}
export async function loadCity(source) {
  const x = await loadWasm(source);
  const copy = (ptr, n) => new Float32Array(x.memory.buffer, ptr, n).slice();
  return { x, city: {
    chunk(i, j) { x.gen_chunk(i, j); return this.current(i, j); },
    // Chunk (i, j) if it is the last one generated.
    current(i, j) {
      return {
        i, j, maxH: x.max_height(),
        inst: copy(x.inst_ptr(), x.inst_count() * 12),
        lights: copy(x.light_ptr(), x.light_count() * 8),
        roads: copy(x.road_ptr(), x.road_count() * 5),
        blocks: copy(x.block_ptr(), x.block_count() * 5),
        cols: copy(x.col_ptr(), x.col_count() * 4),
      };
    } } };
}

// A Latin cross centred on (x, y).
export function drawCross(g, x, y, s) { g.fillRect(x - s * .12, y - s * .5, s * .24, s); g.fillRect(x - s * .34, y - s * .26, s * .68, s * .24); }
