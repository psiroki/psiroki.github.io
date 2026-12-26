// The buttons on the screen of a phone or tablet. They show up with the first touch,
// and leave when a keyboard or controller is used.

import { clamp } from './math.js';

const DEAD_ZONE = 0.08, FULL = 0.5; // of the half width of the steering pad

/** position: -1 to 1 across the steering pad. Returns -1 to 1, left is positive. */
export const padToSteer = (position) =>
  -Math.sign(position) * clamp((Math.abs(position) - DEAD_ZONE) / (FULL - DEAD_ZONE), 0, 1);

/** Every element with data-action="..." becomes a button for that action. */
export function createTouch() {
  const root = document.documentElement, pad = document.getElementById('steer');
  const held = new Map(); // pointer number: action
  const tapped = new Set(); // touched since the last read, even if released already
  let steer = 0, steering = null; // the pointer on the steering pad
  let visible = false;

  function show(on) {
    if (visible === on) return;
    visible = on;
    root.classList.toggle('touch', on);
  }

  if (matchMedia('(pointer: coarse)').matches) show(true);
  addEventListener('pointerdown', (e) => { if (e.pointerType === 'touch') show(true); }, true);
  // A long press shouldn't open anything.
  addEventListener('contextmenu', (e) => { if (visible) e.preventDefault(); });

  for (const element of document.querySelectorAll('[data-action]')) {
    const { action } = element.dataset;
    const refresh = () => element.classList.toggle('held', [...held.values()].includes(action));
    element.addEventListener('pointerdown', (e) => {
      if (!visible) return; // a mouse on the nitro meter
      element.setPointerCapture(e.pointerId);
      held.set(e.pointerId, action);
      tapped.add(action);
      refresh();
    });
    // Comes after every kind of ending, also when the system takes the touch away.
    element.addEventListener('lostpointercapture', (e) => {
      held.delete(e.pointerId);
      refresh();
    });
  }

  function follow(e) {
    const { left, width } = pad.getBoundingClientRect();
    steer = padToSteer(((e.clientX - left) / width) * 2 - 1);
    pad.classList.toggle('left', steer > 0);
    pad.classList.toggle('right', steer < 0);
  }
  pad.addEventListener('pointerdown', (e) => {
    // A new finger takes over from the old one.
    steering = e.pointerId;
    pad.setPointerCapture(e.pointerId);
    follow(e);
  });
  pad.addEventListener('pointermove', (e) => { if (e.pointerId === steering) follow(e); });
  pad.addEventListener('lostpointercapture', (e) => {
    if (e.pointerId !== steering) return;
    steering = null;
    steer = 0;
    pad.classList.remove('left', 'right');
  });

  return {
    get visible() { return visible; },
    hide: () => show(false),
    steer: () => steer,
    /** The actions held now or tapped since the last call. */
    read() {
      const actions = new Set([...held.values(), ...tapped]);
      tapped.clear();
      return actions;
    },
    /** With tilting there's no steering pad. */
    setTilting: (on) => root.classList.toggle('tilt', on),
  };
}
