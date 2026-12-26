// Every text the player can see. Hungarian only.
export const texts = {
  noWebGL: 'Ehhez a játékhoz WebGL 2-t tudó böngésző kell.',
  loadFailed: 'Nem sikerült betölteni a játékot.',
  newRoad: 'Új út',
  again: 'Újra',
  pause: 'Szünet',
  resume: 'Folytatás',
  slow: 'Lassú',
  normal: 'Normál',
  fast: 'Gyors',
  allSound: 'Zene',
  noMusic: 'Zene nélkül',
  noSound: 'Némítva',
  touchSteering: 'Érintés',
  tiltSteering: 'Döntögetés',
  fullscreen: 'Teljes kép',
  window: 'Kis kép',
  help: 'Irányítás',
  back: 'Vissza',
};

// The help is for the parents, so it's in words. A table has a row for each action, and
// may have a heading.
const nitroTip = 'A nitró driftelésre és egyenes érkezésre töltődik. Gázt adni nem kell, a busz magától megy.';

export const keyboardHelp = {
  heading: ['', 'Billentyűzet', 'Kontroller (Xbox)'],
  rows: [
    ['Kormányzás', '← →, A D', 'Bal kar, iránygombok'],
    ['Drift', 'Szóköz', 'A, RB'],
    ['Nitró', '↑, W, Enter', 'X, RT'],
    ['Fék', '↓, S', 'B, LT'],
    ['Duda', 'H', 'Y'],
    ['Szünet', 'Esc, P', 'Start'],
    ['Sebesség', 'V', 'Back'],
    ['Hang', 'M', 'a szünet menüben'],
    ['Új út', 'R', 'a szünet menüben'],
  ],
  tip: nitroTip,
};

export const touchHelp = (tilting) => ({
  rows: [
    ['Kormányzás', tilting ? 'A készüléket kormányként döntve' : 'Nyilak a bal alsó sarokban'],
    ['Drift', tilting ? '💨 a bal alsó sarokban' : '💨 a jobb oldalon'],
    ['Nitró', 'A kanna a jobb alsó sarokban'],
    ['Duda', '📯 a jobb felső sarokban'],
    ['Szünet', '⏸️ a jobb felső sarokban'],
  ],
  tip: nitroTip,
});
