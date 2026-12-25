// Loader, clock and scheduler. Every pixel and every sample comes out of demo.wasm.
const $ = id => document.getElementById(id);
const canvas = $('screen'), ctx = canvas.getContext('2d', { alpha: false });
const panel = $('panel'), msg = $('msg'), bar = document.querySelector('#bar i'), stats = $('stats');
const query = new URLSearchParams(location.search);
const STRIP = 8, IN_FLIGHT = 2;
const HEIGHTS = [180, 360, 540, 720];
const forced = +query.get('h'); // ?h=720 pins the resolution
let level = 1, levelSince = 0;
const height = () => forced ? Math.min(720, Math.max(90, forced & ~3)) : HEIGHTS[level];

const fail = e => { console.error(e); msg.textContent = 'error: ' + (e.message || e); panel.hidden = false; };
addEventListener('error', fail);
addEventListener('unhandledrejection', e => fail(e.reason));

// ---- load once, share the compiled module with every worker
const response = await fetch('demo.wasm', { cache: 'no-cache' });
if (!response.ok) throw new Error('demo.wasm: HTTP ' + response.status);
const bytes = await response.arrayBuffer();
const module = await WebAssembly.compile(bytes);
const compositor = (await WebAssembly.instantiate(module)).exports;
const duration = compositor.duration();

const spawn = (audio, onmessage) => {
  const w = new Worker('worker.js');
  w.onerror = fail; w.onmessage = onmessage; w.postMessage({ module, audio });
  return w;
};

// ---- soundtrack
msg.textContent = 'computing the soundtrack';
const pcm = await new Promise(done => {
  const w = spawn(true, ({ data }) => {
    if (data.progress !== undefined) bar.style.width = data.progress * 100 + '%';
    else { bar.style.width = '100%'; w.terminate(); done(data); }
  });
});

// ---- clock: the audio hardware decides what time it is
let audio, buffer, source, origin = 0, playing = false;
let offset = Math.min(duration - 1, Math.max(0, +query.get('t') || 0));
function now() {
  if (!playing) return offset;
  const lag = audio.outputLatency || audio.baseLatency || 0;
  return Math.max(offset, audio.currentTime - origin - lag);
}
function stop() { if (source) { source.onended = null; source.stop(); source = null; } }
async function play(at) {
  if (!audio) {
    audio = new AudioContext({ latencyHint: 'playback' });
    buffer = audio.createBuffer(2, pcm.left.length, 44100);
    buffer.copyToChannel(pcm.left, 0); buffer.copyToChannel(pcm.right, 1);
  }
  await audio.resume();
  stop();
  source = audio.createBufferSource();
  source.buffer = buffer; source.connect(audio.destination);
  const start = audio.currentTime + .05;
  offset = at; origin = start - at;
  source.start(start, at);
  source.onended = finish;
  playing = true; panel.hidden = true; document.body.classList.add('playing');
}
function pause() { offset = Math.min(now(), duration); playing = false; stop(); document.body.classList.remove('playing'); }
function finish() {
  pause(); offset = 0;
  msg.textContent = 'click to run it again'; panel.hidden = false; panel.focus();
}

// ---- strip scheduler
const pool = [];
const workers = Math.min(12, Math.max(1, (navigator.hardwareConcurrency || 4) - 2));
let frames = [], nextId = 0, done = [], lastShown = -1; // done: finished frames, oldest first
let costPerPixel = 0, latency = 1 / 60, shown = 0, shownT = -1, dropped = 0, postMs = 0;

await Promise.all(Array.from({ length: workers }, () => new Promise(ready => {
  const slot = { busy: 0 };
  slot.worker = spawn(false, ({ data }) => {
    if (data.ready) { pool.push(slot); return ready(); }
    slot.busy--;
    const f = frames.find(f => f.id === data.frame);
    f.pixels.set(data.pixels, data.y0 * f.w * 4);
    f.ms += data.ms;
    if (--f.left === 0) complete(f);
    pump();
  });
})));

function begin(t) {
  const h = height(), w = Math.round(h * 16 / 9 / 4) * 4;
  frames.push({ id: nextId++, t, w, h, y: 0, left: Math.ceil(h / STRIP), ms: 0, born: performance.now(),
    pixels: new Uint8Array(w * h * 4) });
  pump();
}
function pump() {
  // two strips per worker, so none of them waits for the message round trip
  for (let depth = 0; depth < 2; depth++)
    for (const slot of pool) {
      if (slot.busy > depth) continue;
      const f = frames.find(f => f.y < f.h);
      if (!f) return;
      slot.busy++;
      slot.worker.postMessage({ frame: f.id, t: f.t, w: f.w, h: f.h, y0: f.y, y1: Math.min(f.h, f.y + STRIP) });
      f.y += STRIP;
    }
}
function complete(f) {
  frames = frames.filter(g => g !== f);
  latency += ((performance.now() - f.born) / 1000 - latency) * .1;
  const cost = f.ms / (f.w * f.h);
  costPerPixel += (cost - costPerPixel) * (cost > costPerPixel * 1.5 ? 1 : .1); // react at once to a heavier scene
  if (f.id < lastShown) { dropped++; return; }
  done.push(f);
  done.sort((a, b) => a.id - b.id);
  // two may finish between screen refreshes: keep both, but never build up a backlog
  if (done.length > 2) { done.shift(); dropped++; }
}
// Highest resolution that should hold about 60 fps, with a gap between the limits against flip-flopping.
// 360 lines is worth dropping to 30 fps for; only slower machines go below it.
function pickLevel(time) {
  const est = l => costPerPixel * HEIGHTS[l] ** 2 * 16 / 9 / workers;
  if (level > 0 && est(level) > (level > 1 ? 22 : 34) && time - levelSince > 250) { level--; levelSince = time; }
  else if (level < HEIGHTS.length - 1 && est(level + 1) < (level > 0 ? 16 : 26) && time - levelSince > 2000) { level++; levelSince = time; }
}

function present(f) {
  if (canvas.width !== f.w || canvas.height !== f.h) { canvas.width = f.w; canvas.height = f.h; }
  const start = performance.now();
  compositor.init(f.w, f.h);
  const view = new Uint8ClampedArray(compositor.memory.buffer, compositor.frame_ptr(), f.w * f.h * 4);
  view.set(f.pixels);
  compositor.post(f.t);
  ctx.putImageData(new ImageData(view, f.w, f.h), 0, 0);
  postMs = performance.now() - start;
  shown++; shownT = f.t; lastShown = f.id;
}
let fpsAt = performance.now(), fps = 0, wantStill = false;
stats.hidden = !query.has('stats');
function tick(time) {
  requestAnimationFrame(tick);
  if (done.length) present(done.shift());
  // aim at the moment the frame will be visible
  if (playing && frames.length < IN_FLIGHT) begin(Math.min(duration - .001, now() + Math.min(latency, .1)));
  else if (!playing && wantStill && !frames.length) { wantStill = false; begin(offset); }
  if (playing && !forced) pickLevel(time);
  if (time - fpsAt > 500) {
    fps = shown * 1000 / (time - fpsAt); shown = 0; fpsAt = time;
    stats.textContent = `${fps.toFixed(0)} fps  ${canvas.width}x${canvas.height}  t=${shownT.toFixed(1)}  ` +
      `latency ${(latency * 1000).toFixed(0)} ms  post ${postMs.toFixed(1)} ms  ${workers} workers  wasm ${bytes.byteLength} bytes`;
  }
}
requestAnimationFrame(tick);

// ---- controls
msg.textContent = `${bytes.byteLength} bytes - click to start`;
panel.disabled = false; panel.focus();
panel.onclick = () => play(offset);
const fullscreen = () => document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen();
const seek = t => { t = Math.min(duration - .5, Math.max(0, t)); if (playing) play(t); else { offset = t; wantStill = true; } };
addEventListener('keydown', e => {
  if (e.metaKey || e.ctrlKey || e.altKey) return;
  if (e.key === 'f' || e.key === 'F') return fullscreen();
  if (!panel.hidden) return; // the start button handles its own keys
  if (e.key === ' ') { e.preventDefault(); if (playing) { pause(); wantStill = true; } else play(offset); }
  else if (e.key === 'ArrowLeft') seek(now() - 4);
  else if (e.key === 'ArrowRight') seek(now() + 4);
  else if (e.key === 'r' || e.key === 'R') play(0);
});
window.demo = { now, play, pause, seek,
  get state() { return { t: shownT, clock: now(), playing, fps, dropped, w: canvas.width, h: canvas.height }; } };
