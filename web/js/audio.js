// All sound is synthesised: rain, engine, tyres, crashes, thunder. Browsers only allow
// audio after a key press or click, so start() is called from the first one.
export class Sound {
  ctx = null; muted = false; paused = false;
  start() {
    if (this.ctx) return;
    const c = this.ctx = new AudioContext(), t = c.currentTime;
    this.out = c.createGain(); this.out.gain.value = 0; this.out.gain.linearRampToValueAtTime(this.muted ? 0 : .7, t + 2);
    const comp = c.createDynamicsCompressor(); this.out.connect(comp).connect(c.destination);
    const len = c.sampleRate * 4; this.noise = c.createBuffer(2, len, c.sampleRate);
    for (let ch = 0; ch < 2; ch++) { const d = this.noise.getChannelData(ch); for (let k = 0; k < len; k++) d[k] = Math.random() * 2 - 1; }
    const loop = (type, freq, q, gain) => {
      const s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(); s.buffer = this.noise; s.loop = true;
      f.type = type; f.frequency.value = freq; f.Q.value = q; g.gain.value = gain; s.connect(f).connect(g).connect(this.out); s.start(0, Math.random() * 3); return { f, g }; };
    loop('highpass', 3800, .3, .026); loop('bandpass', 900, .4, .034); loop('lowpass', 140, .3, .16);     // hiss, patter, city rumble
    this.road = loop('bandpass', 1500, .5, 0); this.tyre = loop('bandpass', 950, 5, 0);
    this.eng = c.createGain(); this.eng.gain.value = 0; this.engF = c.createBiquadFilter(); this.engF.type = 'lowpass'; this.engF.Q.value = 2;
    // The engine's notes are too low for a phone speaker, so its upper harmonics get a path of their own.
    const raspIn = c.createBiquadFilter(), raspTop = c.createBiquadFilter(); raspIn.type = 'highpass'; raspIn.frequency.value = 480; raspTop.type = 'lowpass'; raspTop.frequency.value = 2600;
    this.rasp = c.createGain(); this.rasp.gain.value = 0; this.small = matchMedia('(pointer: coarse)').matches;
    this.osc = [[1, 'sawtooth', .5], [.5, 'square', .35], [1.503, 'sawtooth', .22]].map(([k, type, g]) => {
      const o = c.createOscillator(), a = c.createGain(); o.type = type; a.gain.value = g; o.connect(a).connect(this.engF); a.connect(raspIn); o.start(); return [o, k]; });
    this.engF.connect(this.eng).connect(this.out); raspIn.connect(raspTop).connect(this.rasp).connect(this.out);
    // Walls throw the car's bright sounds back: one echo per side, panned, delayed by the trip there and back.
    const send = c.createBiquadFilter(); send.type = 'highpass'; send.frequency.value = 1400;
    for (const n of [this.road.g, this.tyre.g, this.rasp]) n.connect(send);
    this.echo = [-.85, .85].map(side => {
      const delay = c.createDelay(.3), gain = c.createGain(), pan = c.createStereoPanner(); gain.gain.value = 0; pan.pan.value = side;
      send.connect(delay).connect(gain).connect(pan).connect(this.out); return { delay, gain }; });
  }
  pause(p) { this.paused = p; if (p) this.ctx?.suspend(); else this.ctx?.resume(); }
  // Browsers may start audio suspended (after a gamepad press) or interrupt it (phone calls).
  wake() { if (this.ctx && !this.paused && this.ctx.state !== 'running') this.ctx.resume(); }
  setMuted(m) { this.muted = m; if (this.ctx) this.out.gain.setTargetAtTime(m ? 0 : .7, this.ctx.currentTime, .1); }
  burst(freq, gain, decay, delay = 0) {
    if (!this.ctx) return; const c = this.ctx, t = c.currentTime + delay, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain();
    s.buffer = this.noise; s.loop = true; f.type = 'lowpass'; f.frequency.setValueAtTime(freq, t); f.frequency.exponentialRampToValueAtTime(freq * .25, t + decay);
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(gain, t + .015); g.gain.exponentialRampToValueAtTime(.0005, t + decay);
    s.connect(f).connect(g).connect(this.out); s.start(t, Math.random() * 3); s.stop(t + decay);
  }
  thunder(delay) { this.burst(300, .9, 4.5, delay); this.burst(120, .8, 6, delay + .3); }
  crash(v) { this.burst(1800, Math.min(1, v / 12), .35); this.burst(220, Math.min(1, v / 8), .3); }
  // walls: for the left and right side, how much wall there is (0 to 1) and how far away (metres).
  update(car, gas, walls = []) {
    if (!this.ctx) return;
    const t = this.ctx.currentTime, sp = Math.abs(car.speed), tops = [11, 20, 31, 44, 70];
    const g = tops.findIndex(v => sp < v), lo = g > 0 ? tops[g - 1] * .62 : 0, rpm = .2 + .8 * Math.min(1, Math.max(0, (sp - lo) / (tops[g] - lo)));
    for (const [o, k] of this.osc) o.frequency.setTargetAtTime((38 + 125 * rpm) * k, t, .05);
    this.engF.frequency.setTargetAtTime(220 + rpm * 700 + gas * 1300, t, .06); this.eng.gain.setTargetAtTime(.05 + gas * .10 + rpm * .03, t, .06);
    this.rasp.gain.setTargetAtTime((.05 + gas * .11 + rpm * .05) * (this.small ? 2 : 1), t, .06);
    this.echo.forEach((e, k) => { const w = walls[k] ?? { near: 0, dist: 20 }; e.gain.gain.setTargetAtTime(w.near * 2.2, t, .05); e.delay.delayTime.setTargetAtTime(2 * w.dist / 343, t, .12); });
    this.road.g.gain.setTargetAtTime(Math.min(.13, sp * .0036) * (1 + car.wet), t, .1); this.road.f.frequency.setTargetAtTime(700 + sp * 45, t, .1);
    this.tyre.g.gain.setTargetAtTime(car.slip * .30, t, .05); this.tyre.f.frequency.setTargetAtTime(800 + sp * 9, t, .1);
  }
}
