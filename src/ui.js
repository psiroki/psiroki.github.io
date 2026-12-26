// Everything on top of the picture, in HTML. Symbols first, words second.

import { texts } from './texts.js';

const byId = (id) => document.getElementById(id);

function button(symbol, text, action) {
  const element = document.createElement('button');
  element.innerHTML = `<b></b><span></span>`;
  element.firstChild.textContent = symbol;
  element.lastChild.textContent = text;
  element.addEventListener('click', action);
  return element;
}

export function createUi() {
  const menu = byId('menu'), nitro = byId('nitro'), fill = byId('nitro-fill'), big = byId('pop');
  let choices = [], chosen = 0;

  const highlight = () => choices.forEach(({ element }, i) => element.classList.toggle('chosen', i === chosen));

  return {
    message(text) {
      byId('message').textContent = text;
      byId('message').hidden = false;
    },

    setSeed(pictures) {
      byId('seed').textContent = pictures;
    },

    setNitro(level, burning) {
      fill.style.transform = `scaleY(${level.toFixed(3)})`;
      nitro.classList.toggle('full', level >= 1);
      nitro.classList.toggle('burning', burning);
    },

    /** A big picture jumps up for a moment, for example a big. */
    pop(symbol) {
      big.textContent = symbol;
      big.classList.remove('show');
      void big.offsetWidth; // restarts the animation
      big.classList.add('show');
    },

    /** items: [[symbol, text, action]], and the number of the one chosen at first. */
    openMenu(symbol, items, choice = 0) {
      byId('menu-symbol').textContent = symbol;
      choices = items.map(([picture, text, action]) => ({ element: button(picture, text, action), action }));
      byId('menu-items').replaceChildren(...choices.map(({ element }) => element));
      chosen = choice;
      highlight();
      menu.hidden = false;
    },

    closeMenu() {
      menu.hidden = true;
      choices = [];
    },

    /** Lets the keyboard or controller use the open menu. */
    useMenu(pressed) {
      if (!choices.length) return;
      if (pressed.left) chosen = Math.max(0, chosen - 1);
      if (pressed.right) chosen = Math.min(choices.length - 1, chosen + 1);
      highlight();
      if (pressed.drift || pressed.nitro) choices[chosen].action();
    },

    menuItems: {
      resume: (action) => ['▶️', texts.resume, action],
      again: (action) => ['🔁', texts.again, action],
      speed: (speed, action) => [speed.symbol, speed.text, action],
      newRoad: (action) => ['🎲', texts.newRoad, action],
    },
  };
}
