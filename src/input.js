// Keyboard, controller, touch and tilting, merged into one set of actions. All of
// them always work.

import { clamp } from './math.js';

// Physical key positions, so the keyboard layout doesn't matter.
const KEYS = {
  left: ['ArrowLeft', 'KeyA'],
  right: ['ArrowRight', 'KeyD'],
  up: ['ArrowUp', 'KeyW'],
  drift: ['Space'],
  nitro: ['Enter', 'NumpadEnter'],
  brake: ['ArrowDown', 'KeyS'],
  pause: ['Escape', 'KeyP'],
  newRoad: ['KeyR'],
  speed: ['KeyV'],
  sound: ['KeyM'],
  horn: ['KeyH'],
};
// Button numbers of the "standard" controller mapping.
const BUTTONS = {
  left: [14], right: [15], up: [],
  drift: [0, 5], nitro: [2, 7], brake: [1, 6], pause: [9], newRoad: [], // only in the pause menu
  speed: [8], sound: [], horn: [3],
};
const DEAD_ZONE = 0.18;

/**
 * touch, tilt: from touch.js and tilt.js
 * wantsTilt: tells whether the player has chosen to steer by tilting
 * onPress: called for every press of a key, a button, the mouse or the screen
 */
export function createInput({ touch, tilt, wantsTilt, onPress }) {
  const keys = new Set();
  const tapped = new Set(); // pressed since the last read, even if released already
  const known = new Set(Object.values(KEYS).flat());
  // Browsers count a touch as the player's doing only when the finger is lifted.
  addEventListener('pointerdown', (e) => { if (e.pointerType !== 'touch') onPress(); });
  addEventListener('touchend', onPress);
  addEventListener('keydown', (e) => {
    onPress();
    if (e.ctrlKey || e.metaKey || e.altKey || !known.has(e.code)) return;
    e.preventDefault();
    touch.hide();
    if (!e.repeat) tapped.add(e.code);
    keys.add(e.code);
  });
  addEventListener('keyup', (e) => keys.delete(e.code));
  addEventListener('blur', () => keys.clear());

  let before = {};

  const pads = () => [...(navigator.getGamepads?.() ?? [])].filter((pad) => pad?.connected);

  return {
    /**
     * steer: -1 to 1, left is positive. The other actions are true while held, and
     * pressed.<action> is true once per press.
     */
    read() {
      const now = {};
      let stick = 0;
      const connected = pads(), touched = touch.read();
      for (const name of Object.keys(KEYS)) {
        now[name] = KEYS[name].some((code) => keys.has(code) || tapped.has(code))
          || touched.has(name)
          || connected.some((pad) => BUTTONS[name].some((b) => pad.buttons[b]?.value > 0.35 || pad.buttons[b]?.pressed));
      }
      for (const pad of connected) {
        const x = pad.axes[0] ?? 0;
        const beyond = clamp((Math.abs(x) - DEAD_ZONE) / (0.95 - DEAD_ZONE), 0, 1);
        if (beyond > Math.abs(stick)) stick = -Math.sign(x) * beyond;
      }
      const pressed = {};
      for (const name of Object.keys(now)) pressed[name] = now[name] && !before[name];
      pressed.left ||= stick > 0.6 && !(before.stick > 0.6);
      pressed.right ||= stick < -0.6 && !(before.stick < -0.6);
      const buttons = connected.some((pad) => pad.buttons.some((b) => b.pressed));
      if (buttons && !before.buttons) {
        touch.hide();
        onPress();
      }
      const tilting = touch.visible && wantsTilt() && tilt.working;
      touch.setTilting(tilting);
      before = { ...now, stick, buttons };
      tapped.clear();
      return {
        ...now,
        steer: clamp(stick + now.left - now.right + (tilting ? tilt.steer() : touch.steer()), -1, 1),
        // With automatic acceleration there's nothing else for "up" to do.
        nitro: now.nitro || now.up,
        throttle: now.up,
        pressed,
      };
    },

    /** Strengths from 0 to 1. Does nothing where it isn't supported. */
    rumble(strong, weak, milliseconds) {
      for (const pad of pads()) {
        pad.vibrationActuator?.playEffect?.('dual-rumble', {
          duration: milliseconds, strongMagnitude: strong, weakMagnitude: weak,
        })?.catch?.(() => {});
      }
      // Phones only know on and off, so the weak ones would be too much.
      if (touch.visible && strong > 0.5) navigator.vibrate?.(milliseconds / 3);
    },
  };
}
