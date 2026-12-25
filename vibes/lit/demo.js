// Player: hands bands of each frame to workers, keeps the picture locked to the audio clock.
const $ = id => document.getElementById(id), q = new URLSearchParams(location.search);
const canvas = $('screen'), g = canvas.getContext('2d', { alpha: false });
const SIZES = [[640, 360], [480, 270], [320, 180]], BAND = 16;
let level = Math.max(0, SIZES.findIndex(s => s[1] === +q.get('res')));
const adaptive = !q.has('res');
const stats = window.demoStats = { frames: 0, fps: 0, latency: 0.03, t: 0, state: 'loading', audioError: 0 };

function fail(msg) { stats.state = 'error'; $('start').disabled = true; $('msg').textContent = msg; }

async function boot() {
  let module, bytes;
  try {
    const r = await fetch('demo.wasm');
    if (!r.ok) throw new Error(`HTTP ${r.status}`);
    bytes = await r.arrayBuffer();
  } catch (e) { return fail(`demo.wasm onerari non potuit (${e.message}). Haec pagina per HTTP ministranda est; recta e disco aperta non valet.`); }
  try { module = await WebAssembly.compile(bytes); }
  catch { return fail('Hoc navigatrum WebAssembly SIMD non sustinet.'); }

  const make = onmessage => {
    const k = new Worker('worker.js'); k.onmessage = onmessage; k.postMessage({ module });
    k.onerror = e => fail(`Operarius defecit: ${e.message}`);
    return k;
  };
  const count = +q.get('workers') || Math.min(10, Math.max(1, (navigator.hardwareConcurrency || 4) - 2));
  const pool = Array.from({ length: count }, () => { const k = make(e => gotBand(k, e.data)); k.load = 0; return k; });
  const comp = make(e => show(e.data));
  let w, h;
  const resize = () => {
    [w, h] = SIZES[level]; canvas.width = w; canvas.height = h;
    for (const k of [...pool, comp]) k.postMessage({ w, h });
  };

  // --- frame pipeline ---
  const frames = new Map(), queue = []; let id = 0, shown = -1, epoch = 0, lastT = -1;
  const pump = () => {
    while (queue.length) {
      const k = pool.reduce((a, b) => (b.load < a.load ? b : a));
      if (k.load >= 2) return;
      k.load++; k.postMessage(queue.shift());
    }
  };
  function request(t) {
    const f = { id: id++, t, bands: [], n: Math.ceil(h / BAND), at: performance.now(), epoch };
    frames.set(f.id, f);
    for (let y = 0; y < h; y += BAND) queue.push({ do: 'band', id: f.id, t, y0: y, y1: Math.min(h, y + BAND) });
    pump();
  }
  function gotBand(k, m) {
    k.load--; pump();
    const f = frames.get(m.id); if (!f) return;
    f.bands.push({ y0: m.y0, px: m.px });
    if (f.bands.length === f.n) comp.postMessage({ do: 'composite', id: f.id, t: f.t, bands: f.bands }, f.bands.map(b => b.px.buffer));
  }
  function show(m) {
    const f = frames.get(m.id); frames.delete(m.id);
    if (!f || f.epoch !== epoch || m.id < shown) return;
    shown = m.id;
    g.putImageData(new ImageData(m.px, m.w, m.h), 0, 0);
    stats.frames++; stats.t = f.t;
    stats.latency += ((performance.now() - f.at) / 1000 - stats.latency) * 0.1;
    stats.audioError = f.t - now();
  }

  // --- audio clock ---
  const song = await new Promise(ok => {
    const k = make(e => { k.terminate(); ok(e.data); }); k.postMessage({ do: 'audio' });
  });
  let ctx, buffer, src, base = 0, playing = false;
  const now = () => ctx.currentTime - base - (ctx.outputLatency || ctx.baseLatency || 0);
  function play(from) {
    if (src) { src.onended = null; src.stop(); }
    from = Math.max(0, Math.min(song.duration - 0.5, from));
    src = ctx.createBufferSource(); src.buffer = buffer; src.connect(ctx.destination);
    const when = ctx.currentTime + 0.05; src.start(when, from); base = when - from;
    src.onended = finish; epoch++; lastT = -1; playing = true; stats.state = 'playing';
  }
  function finish() {
    playing = false; epoch++; src = null; stats.state = 'ended';
    g.fillRect(0, 0, w, h); $('start').textContent = 'Iterum'; document.body.classList.remove('on');
  }
  let mark = 0, markFrames = 0;
  function tick(ms) {
    requestAnimationFrame(tick);
    if (!playing || ctx.state !== 'running') { mark = 0; return; }
    const t = Math.max(0, now() + stats.latency); // aim at the moment it will be visible
    if (t < song.duration && t > lastT && frames.size < 3) { lastT = t; request(t); }
    if (!mark || ms - mark > 4000) { mark = ms; markFrames = stats.frames; }   // also resets after a hidden tab
    else if (ms - mark > 2000) {
      stats.fps = (stats.frames - markFrames) * 1000 / (ms - mark); mark = ms; markFrames = stats.frames;
      if (adaptive && stats.fps < 24 && level < SIZES.length - 1) { level++; epoch++; frames.clear(); queue.length = 0; resize(); }
    }
  }
  resize();
  requestAnimationFrame(tick);
  $('start').disabled = false; $('start').textContent = 'Incipe'; $('msg').textContent = `${bytes.byteLength} octeti`; stats.state = 'ready';
  $('start').onclick = async () => {
    if (!ctx) {
      ctx = new AudioContext({ sampleRate: 44100 });
      buffer = ctx.createBuffer(2, song.l.length, 44100);
      buffer.copyToChannel(song.l, 0); buffer.copyToChannel(song.r, 1);
    }
    await ctx.resume();
    document.body.classList.add('on'); $('start').blur();
    play(stats.state === 'ended' ? 0 : +q.get('t') || 0);
  };
  const full = () => (document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen());
  addEventListener('dblclick', full);
  addEventListener('keydown', e => {
    if (e.key === 'f') return void full();
    if (!playing) return;
    if (e.key === ' ') { e.preventDefault(); ctx.state === 'running' ? ctx.suspend() : ctx.resume(); }
    if (e.key === 'ArrowRight') play(now() + 10);
    if (e.key === 'ArrowLeft') play(now() - 10);
  });
}
boot();
