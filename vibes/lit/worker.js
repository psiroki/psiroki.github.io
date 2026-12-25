// One script, three jobs. Each worker owns a private instance of the same module.
let x, w, h, ready;
onmessage = async ({ data: m }) => {
  if (m.module) ready = WebAssembly.instantiate(m.module, {}).then(i => { x = i.exports; });
  await ready; // messages can arrive while the module is still instantiating (they do in Safari)
  if (m.w) { w = m.w; h = m.h; x.init(w, h); }
  switch (m.do) {
    case 'band': { // render rows y0..y1 as 16-bit HDR
      x.render(m.t, m.y0, m.y1);
      const px = new Uint16Array(x.memory.buffer, x.hdr_ptr() + m.y0 * w * 8, (m.y1 - m.y0) * w * 4).slice();
      postMessage({ id: m.id, y0: m.y0, px }, [px.buffer]);
      break;
    }
    case 'composite': { // all bands of a frame -> final RGBA
      for (const { y0, px } of m.bands) new Uint16Array(x.memory.buffer, x.hdr_ptr() + y0 * w * 8, px.length).set(px);
      x.composite(m.t);
      const px = new Uint8ClampedArray(x.memory.buffer, x.out_ptr(), w * h * 4).slice();
      postMessage({ id: m.id, w, h, px }, [px.buffer]);
      break;
    }
    case 'audio': { // the whole soundtrack, in chunks
      const total = Math.round(x.duration() * 44100), l = new Float32Array(total), r = new Float32Array(total);
      x.audio_init();
      for (let at = 0; at < total;) {
        const n = Math.min(8192, total - at);
        x.audio_render(n);
        const f = new Float32Array(x.memory.buffer, x.audio_ptr(), n * 2);
        for (let i = 0; i < n; i++, at++) { l[at] = f[i * 2]; r[at] = f[i * 2 + 1]; }
      }
      postMessage({ l, r, duration: x.duration() }, [l.buffer, r.buffer]);
    }
  }
};
