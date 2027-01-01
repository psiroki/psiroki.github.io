// The benchmark behind ?bench=1. It drives the same stretch of avenue again and again, changing
// one thing at a time, to show what holds a device back. ?bench=0.3 runs shorter.
//
// Each test reports two numbers. fps is what you would see, but it never exceeds the screen's
// refresh rate. ms is the time to finish one frame with nothing waiting for the screen, so it
// also compares devices that are fast enough. A frame must take under 16.7 ms for 60 fps.
const TESTS = [
  ['Low at 50%', {}],
  ['Low at 35%', { res: .35 }],                 // where the automatic resolution stops
  // The settings of Low in the first version of this benchmark, to compare with its "Low at 50%".
  ['old Low at 50%', { q: { dpr: 1.5, lights: 8, taps: 4, ripples: true, view: 480 } }],
  ['resolution 25%', { res: .25 }],
  ['half-size canvas, same 3D', { q: { dpr: .5 }, res: 1 }],
  ['no reflection pass', { tune: { mirror: false } }],
  ['8 lights instead of 3', { q: { lights: 8 } }],
  ['half view distance', { q: { view: 190 } }],
  ['no rain', { q: { rain: 0, splash: 0 } }],
  ['all savings together', { tune: { mirror: false }, res: .5, q: { dpr: .5, view: 190, rain: 0, splash: 0 } }],
  ['Medium at 50%', { quality: 'medium' }],
  ['Low at 50%, again', {}],                    // slower than the first time: the device is heating up
];
const median = a => [...a].sort((x, y) => x - y)[a.length >> 1] ?? NaN;

export async function runBench({ R, x, car, goTo, step, draw, setFly, seed, length }) {
  const ui = document.createElement('div'); ui.id = 'bench'; document.getElementById('game').append(ui);
  const say = s => { ui.textContent = s; }, frame = () => new Promise(r => requestAnimationFrame(r));
  const gl = R.gl, normal = { ...R.tune }, px = new Uint8Array(4), still = { gas: 0, brake: 0, steer: 0, hand: 1 }, lines = [];
  const wake = await navigator.wakeLock?.request('screen').catch(() => null);

  for (const [n, [name, { tune = {}, res = .5, q = {}, quality = 'low' }]] of TESTS.entries()) {
    say(`Benchmark ${n + 1} of ${TESTS.length}: ${name}`); await frame();
    R.setQuality(quality, q); R.tune = { ...normal, ...tune }; R.scale = res / R.q.scale;
    x.traffic_want(R.q.traffic); goTo(5000, -3000);
    const from = { x: car.x, z: car.z, h: car.h }, t0 = performance.now(), warm = 700 * length, seen = 1700 * length, end = warm + seen + 900 * length;
    const gaps = [], costs = []; let last = t0;
    for (;;) {
      await frame(); const now = performance.now(), t = now - t0, dt = Math.min(.1, (now - last) / 1000); if (t > end) break;
      const along = t / 1000 * 18; setFly({ x: from.x + Math.cos(from.h) * along, y: 2.4, z: from.z + Math.sin(from.h) * along, yaw: from.h, pitch: -.03 });
      const timed = t > warm + seen, begin = performance.now();
      step(dt, still); draw(dt);
      // Reading a pixel back makes the browser wait until the frame is really finished.
      if (timed) { gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, px); costs.push(performance.now() - begin); }
      else if (t > warm) gaps.push(now - last);
      last = now;
    }
    const ms = costs.slice(1).reduce((a, b) => a + b, 0) / Math.max(1, costs.length - 1);
    lines.push(`${name.padEnd(28)}${(1000 / median(gaps)).toFixed(0).padStart(5)} fps${ms.toFixed(1).padStart(8)} ms   3D ${R.hdr.w}x${R.hdr.h}`);
  }
  wake?.release().catch(() => {});

  const info = gl.getExtension('WEBGL_debug_renderer_info'), gpu = gl.getParameter(info ? info.UNMASKED_RENDERER_WEBGL : gl.RENDERER);
  const model = (await navigator.userAgentData?.getHighEntropyValues?.(['model', 'platformVersion']).catch(() => null)) ?? {};
  const text = [`Nocturnia benchmark, seed ${seed}${length === 1 ? '' : `, length ${length}`}`, `Device: ${[model.model, model.platformVersion].filter(Boolean).join(', ') || 'unknown'}`, `GPU: ${gpu}`,
    `Page: ${innerWidth}x${innerHeight}, pixel ratio ${devicePixelRatio}, canvas ${R.canvas.width}x${R.canvas.height}`, `Browser: ${navigator.userAgent}`, '', ...lines].join('\n');

  ui.className = 'done'; ui.innerHTML = '<div><textarea readonly spellcheck="false" aria-label="Benchmark results"></textarea><p><button data-b="copy">Copy</button><button data-b="share">Share</button><button data-b="again">Run again</button><a href="index.html">Play</a></p></div>';
  const area = ui.querySelector('textarea'), by = b => ui.querySelector(`[data-b=${b}]`); area.value = text;
  by('copy').onclick = async () => {
    let ok = false;
    try { await navigator.clipboard.writeText(text); ok = true; } catch { area.select(); ok = document.execCommand('copy'); }   // the clipboard needs https
    by('copy').textContent = ok ? 'Copied' : 'Select the text and copy it';
  };
  if (navigator.share) by('share').onclick = () => navigator.share({ title: 'Nocturnia benchmark', text }).catch(() => {}); else by('share').remove();
  by('again').onclick = () => location.reload();
  return text;
}
