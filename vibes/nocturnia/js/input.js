// Keyboard, mouse, gamepad, touch and tilt. `device` is whichever was used last: 'keys',
// 'pad' or 'touch'. The page shows the matching controls and hides the rest.
const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), DEG = Math.PI / 180;

// A phone held upright gets the whole page turned a quarter clockwise (see index.html).
const upright = matchMedia('(orientation: portrait) and (pointer: coarse)');
// Pointer position in the page as the player sees it.
const seen = e => upright.matches ? { x: e.clientY, y: innerWidth - e.clientX } : { x: e.clientX, y: e.clientY };

// ------------------------------------------------------------------ tilt
export class Tilt {
  status = 'off'; up = null; zero = 0; lock = 25;       // lock: degrees of tilt for full steering
  onOrient = e => {
    if (e.beta === null || e.gamma === null) return;
    // Which way is up, in the device's own axes (x right, y top, z out of the screen).
    // Angles jump when a phone is held like a steering wheel; this direction does not.
    const b = e.beta * DEG, g = e.gamma * DEG;
    this.up = [-Math.cos(b) * Math.sin(g), Math.sin(b), Math.cos(b) * Math.cos(g)];
  };
  // iPhones ask for permission, and only from inside a tap, so call this straight from the handler.
  async enable() {
    if (this.status === 'on') return true;
    if (!isSecureContext) { this.status = 'insecure'; return false; }
    if (!('DeviceOrientationEvent' in window)) { this.status = 'missing'; return false; }
    try {
      const ask = DeviceOrientationEvent.requestPermission;
      if (ask && await ask.call(DeviceOrientationEvent) !== 'granted') { this.status = 'denied'; return false; }
    } catch { this.status = 'denied'; return false; }
    addEventListener('deviceorientation', this.onOrient);
    for (let k = 0; k < 15 && !this.up; k++) await new Promise(r => setTimeout(r, 100));
    this.status = this.up ? 'on' : 'missing';
    if (!this.up) removeEventListener('deviceorientation', this.onOrient);
    return !!this.up;
  }
  // Degrees the screen is turned, clockwise positive, whichever way round it is held.
  angle() {
    if (!this.up) return 0;
    const turn = ((screen.orientation?.angle ?? window.orientation ?? 0) + (upright.matches ? 90 : 0)) * DEG;
    const right = this.up[0] * Math.cos(turn) - this.up[1] * Math.sin(turn);
    return Math.asin(clamp(-right, -1, 1)) / DEG;
  }
  centre() { this.zero = clamp(this.angle(), -30, 30); }
  steer() {
    const v = (this.angle() - this.zero) / this.lock, a = Math.max(0, Math.abs(v) - .05) / .95;
    return Math.sign(v) * Math.min(1, a) ** 1.2;
  }
}

// ------------------------------------------------------------------ everything else
const KEY_ACTIONS = { KeyC: 'camera', KeyR: 'reset', KeyT: 'far', KeyL: 'lights', KeyM: 'mute', KeyF: 'fly', KeyP: 'pause', KeyH: 'pause', Escape: 'pause' };
const NAV = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right' };
const PAD_PLAY = { 9: 'pause', 3: 'camera', 8: 'reset', 2: 'lights' };
const PAD_MENU = { 0: 'select', 1: 'pause', 9: 'pause', 12: 'up', 13: 'down', 14: 'left', 15: 'right' };

export class Input {
  keys = new Set(); keySteer = 0; orbit = { x: 0, y: 0, idle: 9 };
  device = null; inMenu = true; steering = 'touch'; tilt = new Tilt();
  // Set by the game: onAction(name), onNav(name) while in the menu, onDevice(name), onGesture().
  onAction = () => {}; onNav = () => {}; onDevice = () => {}; onGesture = () => {};
  pad = { gas: 0, brake: 0, steer: 0, hand: 0 }; padId = null; padOdd = null; was = []; repeat = 0; ignoreA = false;
  touch = { steer: 0, to: 0, holds: new Map(), wheel: null };

  constructor({ view, touch, wheel }) {
    addEventListener('keydown', e => this.keyDown(e));
    addEventListener('keyup', e => this.keys.delete(e.code));
    addEventListener('blur', () => this.release());
    addEventListener('pointerdown', e => { this.use(e.pointerType === 'touch' ? 'touch' : 'keys'); this.onGesture(); }, true);
    addEventListener('contextmenu', e => { if (this.device === 'touch') e.preventDefault(); });
    addEventListener('gesturestart', e => e.preventDefault());

    // Dragging the scenery looks around.
    const last = new Map();
    view.addEventListener('pointerdown', e => { view.setPointerCapture(e.pointerId); last.set(e.pointerId, seen(e)); });
    view.addEventListener('pointermove', e => {
      const a = last.get(e.pointerId), b = seen(e); if (!a) return;
      last.set(e.pointerId, b); this.orbit.x += (b.x - a.x) * .005;
      this.orbit.y = clamp(this.orbit.y + (b.y - a.y) * .004, -1.2, 1.2); this.orbit.idle = 0;
    });
    for (const t of ['pointerup', 'pointercancel']) view.addEventListener(t, e => last.delete(e.pointerId));
    this.touchControls(touch, wheel);
  }
  use(d) { if (d !== this.device) { this.device = d; if (d !== 'touch') this.release(); this.onDevice(d); } }
  release() { this.keys.clear(); this.touch.holds.clear(); this.touch.wheel = null; this.touch.to = 0; this.showHolds?.(); this.showWheel?.(); }
  menu(open) { this.inMenu = open; this.release(); this.ignoreA = !open; }

  keyDown(e) {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    this.use('keys'); this.onGesture();
    if (this.inMenu) {
      const range = e.target.type === 'range' && /Left|Right/.test(e.code);
      if (NAV[e.code] && !range) { e.preventDefault(); this.onNav(NAV[e.code]); }
      else if (!e.repeat && (KEY_ACTIONS[e.code] === 'pause' || e.code === 'KeyW')) this.onNav('pause');
      if (e.code !== 'KeyW') return;
    }
    if (/^(Arrow|Space)/.test(e.code)) e.preventDefault();
    if (e.repeat) return;
    this.keys.add(e.code);
    if (KEY_ACTIONS[e.code]) this.onAction(KEY_ACTIONS[e.code]);
  }
  is(...k) { return k.some(c => this.keys.has(c)) ? 1 : 0; }

  // ---------------------------------------------------------------- touch
  touchControls(root, wheel) {
    const T = this.touch, knob = wheel.firstElementChild, REACH = 70;
    // Pedals follow the finger, so a thumb can slide from one to the next without lifting.
    const over = e => document.elementFromPoint(e.clientX, e.clientY)?.closest('[data-hold]')?.dataset.hold ?? null;
    this.showHolds = () => { const on = new Set(T.holds.values()); for (const b of root.querySelectorAll('[data-hold]')) b.classList.toggle('on', on.has(b.dataset.hold)); };
    this.showWheel = () => {
      const w = T.wheel; wheel.classList.toggle('on', !!w); if (!w) return;
      wheel.style.setProperty('--x', `${w.x}px`); wheel.style.setProperty('--y', `${w.y}px`); knob.style.setProperty('--d', `${T.to * REACH}px`);
    };
    root.addEventListener('pointerdown', e => {
      if (e.target.closest('[data-hold]')) { e.target.releasePointerCapture?.(e.pointerId); T.holds.set(e.pointerId, over(e)); this.showHolds(); navigator.vibrate?.(8); }
      else if (e.target === wheel && !T.wheel) {
        const p = seen(e); wheel.setPointerCapture(e.pointerId); T.wheel = { id: e.pointerId, from: p.x, x: p.x, y: p.y }; T.to = 0; this.showWheel();
      }
    });
    addEventListener('pointermove', e => {
      if (T.holds.has(e.pointerId)) { T.holds.set(e.pointerId, over(e)); this.showHolds(); }
      const w = T.wheel; if (w?.id !== e.pointerId) return;
      // Past full lock the centre is dragged along, so turning back responds at once.
      const x = seen(e).x; w.from = clamp(w.from, x - REACH, x + REACH); w.x = w.from; T.to = (x - w.from) / REACH; this.showWheel();
    });
    const up = e => { if (T.holds.delete(e.pointerId)) this.showHolds(); if (T.wheel?.id === e.pointerId) { T.wheel = null; T.to = 0; this.showWheel(); } };
    addEventListener('pointerup', up); addEventListener('pointercancel', up);
    for (const b of root.querySelectorAll('[data-act]')) b.addEventListener('click', () => this.onAction(b.dataset.act));
  }

  // ---------------------------------------------------------------- gamepad: call once per frame, paused or not
  poll(dt) {
    const all = [...(navigator.getGamepads?.() ?? [])].filter(p => p?.connected), p = all.find(p => p.mapping === 'standard'), P = this.pad;
    this.padOdd = p ? null : all[0]?.id ?? null;        // connected, but the browser doesn't know its layout
    if (!p) {
      const lost = this.padId && this.device === 'pad'; this.padId = null; this.was = []; P.gas = P.brake = P.steer = P.hand = 0;
      if (lost && !this.inMenu) this.onAction('pause');
      return;
    }
    const down = p.buttons.map(b => b.pressed || b.value > .5), hit = k => down[k] && !this.was[k];
    const dz = v => Math.abs(v) < .12 ? 0 : (v - Math.sign(v) * .12) / .88, [lx, ly, rx, ry] = [0, 1, 2, 3].map(k => dz(p.axes[k] ?? 0));
    if (this.padId !== p.id) { this.padId = p.id; this.was = down; }
    if (down.some(Boolean) || Math.max(Math.abs(lx), Math.abs(ly), Math.abs(rx), Math.abs(ry)) > .3) this.use('pad');
    if (!down[0]) this.ignoreA = false;                 // A chose "Drive": don't pull the handbrake with it
    const menu = this.inMenu;
    for (const [k, act] of Object.entries(menu ? PAD_MENU : PAD_PLAY)) if (hit(k)) (menu ? this.onNav : this.onAction)(act);
    if (menu) {                                         // the stick steps through the menu, repeating when held
      const dir = Math.abs(ly) > .5 ? (ly < 0 ? 'up' : 'down') : Math.abs(lx) > .5 ? (lx < 0 ? 'left' : 'right') : null;
      this.repeat = dir ? this.repeat - dt : 0;
      if (dir && this.repeat <= 0) { this.onNav(dir); this.repeat = this.held ? .13 : .4; }
      this.held = !!dir;
    }
    this.was = down; this.actuator = p.vibrationActuator;
    P.gas = p.buttons[7]?.value ?? 0; P.brake = p.buttons[6]?.value ?? 0; P.hand = down[0] && !this.ignoreA ? 1 : 0;
    P.steer = Math.sign(lx) * Math.abs(lx) ** 1.5 || (down[15] ? 1 : 0) - (down[14] ? 1 : 0);
    if (!menu && (rx || ry)) { this.orbit.x += rx * 2.5 * dt; this.orbit.y = clamp(this.orbit.y + ry * 1.5 * dt, -1.2, 1.2); this.orbit.idle = 0; }
  }
  rumble(strength, ms = 180) {
    const v = clamp(strength, 0, 1);
    if (this.device === 'pad') this.actuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: v, weakMagnitude: v * .6 })?.catch?.(() => {});
    else if (this.device === 'touch') navigator.vibrate?.(Math.round(ms * .4 * v));
  }

  // ---------------------------------------------------------------- what the car is told
  read(dt, speed) {
    const P = this.pad, T = this.touch, holds = new Set(T.holds.values()), touch = this.device === 'touch';
    const want = this.is('KeyD', 'ArrowRight') - this.is('KeyA', 'ArrowLeft');
    // Keys are on or off, so ease them: gently when fast, quicker back to the centre.
    const rate = want === 0 ? 5.5 : Math.sign(want) !== Math.sign(this.keySteer) ? 7 : 3.4 / (1 + Math.abs(speed) / 45);
    this.keySteer += clamp(want - this.keySteer, -rate * dt, rate * dt);
    const goal = !touch ? 0 : this.steering === 'tilt' && this.tilt.up ? this.tilt.steer() : Math.sign(T.to) * Math.abs(T.to) ** 1.3;
    T.steer += (goal - T.steer) * (1 - Math.exp(-16 * dt));
    return {
      gas: Math.max(this.is('KeyW', 'ArrowUp'), P.gas, holds.has('gas') ? 1 : 0),
      brake: Math.max(this.is('KeyS', 'ArrowDown'), P.brake, holds.has('brake') ? 1 : 0),
      hand: Math.max(this.is('Space'), P.hand, holds.has('hand') ? 1 : 0),
      steer: touch ? T.steer : P.steer || this.keySteer,
    };
  }
}
