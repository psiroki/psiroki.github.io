// Keyboard, gamepad and mouse. Keys are read by position, so WASD works on any layout.
export class Input {
  keys = new Set(); steer = 0; orbit = { x: 0, y: 0, idle: 9 }; onKey = () => {}; onFirst = () => {}; pad = {};
  constructor(el) {
    addEventListener('keydown', e => {
      if (e.ctrlKey || e.metaKey || e.altKey || /^(INPUT|SELECT)$/.test(e.target.tagName)) return;
      this.onFirst(); if (!e.repeat) this.onKey(e.code); this.keys.add(e.code);
      if (/^(Arrow|Space)/.test(e.code)) e.preventDefault();
    });
    addEventListener('keyup', e => this.keys.delete(e.code));
    addEventListener('blur', () => this.keys.clear());
    el.addEventListener('pointerdown', e => { this.onFirst(); el.setPointerCapture(e.pointerId); });
    el.addEventListener('pointermove', e => { if (!e.buttons) return; this.orbit.x += e.movementX * .005; this.orbit.y = Math.max(-1.2, Math.min(1.2, this.orbit.y + e.movementY * .004)); this.orbit.idle = 0; });
  }
  is(...k) { return k.some(c => this.keys.has(c)) ? 1 : 0; }
  read(dt, speed) {
    let gas = this.is('KeyW', 'ArrowUp'), brake = this.is('KeyS', 'ArrowDown'), hand = this.is('Space');
    const want = this.is('KeyD', 'ArrowRight') - this.is('KeyA', 'ArrowLeft');
    // Keys are on or off, so ease them: gently when fast, quicker back to the centre.
    const rate = want === 0 ? 5.5 : Math.sign(want) !== Math.sign(this.steer) ? 7 : 3.4 / (1 + Math.abs(speed) / 45);
    this.steer += Math.max(-rate * dt, Math.min(rate * dt, want - this.steer));
    let steer = this.steer;
    const p = [...(navigator.getGamepads?.() ?? [])].find(p => p?.connected && p.mapping === 'standard');
    if (p) {
      const dz = v => Math.abs(v) < .12 ? 0 : (v - Math.sign(v) * .12) / .88, x = dz(p.axes[0]);
      if (x) steer = Math.sign(x) * Math.abs(x) ** 1.5;
      gas = Math.max(gas, p.buttons[7].value); brake = Math.max(brake, p.buttons[6].value); hand = Math.max(hand, p.buttons[0].value);
      const rx = dz(p.axes[2]), ry = dz(p.axes[3]); if (rx || ry) { this.orbit.x += rx * 2.5 * dt; this.orbit.y += ry * 1.5 * dt; this.orbit.idle = 0; }
      for (const [b, code] of [[3, 'KeyC'], [8, 'KeyR'], [2, 'KeyL']]) { if (p.buttons[b].pressed && !this.pad[b]) this.onKey(code); this.pad[b] = p.buttons[b].pressed; }
    }
    return { gas, brake, steer, hand };
  }
}
