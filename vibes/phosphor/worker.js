// Runs its own instance of demo.wasm. Either renders strips of pixels or the whole soundtrack.
let x, w = 0, h = 0;
onmessage = async ({ data: m }) => {
  if (m.module) {
    x = (await WebAssembly.instantiate(m.module)).exports;
    if (m.audio) renderAudio();
    else postMessage({ ready: true });
    return;
  }
  if (m.w !== w || m.h !== h) x.init(w = m.w, h = m.h);
  const start = performance.now();
  x.render(m.t, m.y0, m.y1);
  const pixels = new Uint8Array(x.memory.buffer, x.strip_ptr(m.y0), w * 4 * (m.y1 - m.y0)).slice();
  postMessage({ frame: m.frame, y0: m.y0, pixels, ms: performance.now() - start }, [pixels.buffer]);
};

function renderAudio() {
  const total = Math.round(x.duration() * 44100), block = 4096;
  const left = new Float32Array(total), right = new Float32Array(total);
  x.audio_init();
  for (let i = 0; i < total; i += block) {
    const n = Math.min(block, total - i);
    x.audio_render(n);
    const pcm = new Float32Array(x.memory.buffer, x.audio_ptr(), n * 2);
    for (let k = 0; k < n; k++) { left[i + k] = pcm[k * 2]; right[i + k] = pcm[k * 2 + 1]; }
    if (i % (block * 64) === 0) postMessage({ progress: i / total });
  }
  postMessage({ left, right }, [left.buffer, right.buffer]);
}
