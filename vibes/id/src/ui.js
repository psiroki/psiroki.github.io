// Everything on top of the picture, in HTML. Symbols first, words second.

import { texts } from './texts.js';

const byId = (id) => document.getElementById(id);

function button(symbol, text, action, look = '') {
  const element = document.createElement('button');
  element.innerHTML = `<b></b><span></span>`;
  element.firstChild.textContent = symbol;
  element.lastChild.textContent = text;
  element.title = text;
  element.className = look;
  element.addEventListener('click', action);
  return element;
}

function table({ heading, rows }) {
  const element = document.createElement('table');
  const addRow = (cells, isHeading) => {
    const row = element.insertRow();
    cells.forEach((text, i) => {
      const cell = document.createElement(isHeading || i === 0 ? 'th' : 'td');
      cell.textContent = text;
      row.append(cell);
    });
  };
  if (heading) addRow(heading, true);
  for (const row of rows) addRow(row, false);
  return element;
}

/** onMove is called when another menu item is chosen. */
export function createUi(onMove = () => {}) {
  const menu = byId('menu'), nitro = byId('nitro'), fill = byId('nitro-fill'), big = byId('pop');
  const help = byId('menu-help');
  let choices = [], chosen = 0;

  let helping = false;

  const highlight = () => choices.forEach(({ element }, i) => element.classList.toggle('chosen', i === chosen));

  function showMenu(symbol, items, choice) {
    byId('menu-symbol').textContent = symbol;
    byId('menu-symbol').hidden = helping;
    help.hidden = !helping;
    choices = items.map(([picture, text, action, look]) => ({ element: button(picture, text, action, look), action }));
    byId('menu-items').replaceChildren(...choices.map(({ element }) => element));
    chosen = choice;
    highlight();
    menu.hidden = false;
  }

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

    /** items: [[symbol, text, action, CSS class]], the class is optional, and the number of the one chosen at first. */
    openMenu(symbol, items, choice = 0) {
      helping = false;
      showMenu(symbol, items, choice);
    },

    /** Shows the controls in place of the menu, with a button back. content: from texts.js */
    openHelp(content, back) {
      const title = document.createElement('h1'), tip = document.createElement('p');
      title.textContent = texts.help;
      tip.textContent = content.tip;
      help.replaceChildren(title, table(content), tip);
      helping = true;
      showMenu('', [['↩️', texts.back, back]], 0);
      help.scrollTop = 0;
    },
    get helpOpen() { return helping; },

    closeMenu() {
      menu.hidden = true;
      helping = false;
      choices = [];
    },

    /** Lets the keyboard or controller use the open menu. */
    useMenu(pressed) {
      if (!choices.length) return;
      const from = chosen;
      if (pressed.left) chosen = Math.max(0, chosen - 1);
      if (pressed.right) chosen = Math.min(choices.length - 1, chosen + 1);
      if (chosen !== from) onMove();
      highlight();
      if (pressed.drift || pressed.nitro) choices[chosen].action();
    },

    menuItems: {
      resume: (action) => ['▶️', texts.resume, action],
      again: (action) => ['🔁', texts.again, action],
      setting: ({ current }, action) => [current.symbol, current.text, action],
      fullscreen: ({ on }, action) => (on ? ['🔳', texts.window, action] : ['🔲', texts.fullscreen, action]),
      newRoad: (action) => ['🎲', texts.newRoad, action],
      help: (action) => ['?', texts.help, action, 'corner'],
    },
  };
}
