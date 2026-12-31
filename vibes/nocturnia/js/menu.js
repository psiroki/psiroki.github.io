// The start and pause menu. Mouse and touch click it directly; keys and gamepad step through
// its rows. Rows hold buttons (data-do), choices (data-set with data-v buttons) or a slider.
export class Menu {
  onDo = () => {}; onSet = () => {};
  constructor(root) {
    this.root = root;
    root.addEventListener('click', e => {
      const b = e.target.closest('button'); if (!b) return;
      if (b.dataset.do) this.onDo(b.dataset.do);
      else if (b.dataset.v) this.onSet(b.closest('[data-set]').dataset.set, b.dataset.v);
    });
    root.addEventListener('input', e => { if (e.target.type === 'range') this.onSet(e.target.closest('[data-set]').dataset.set, e.target.value); });
  }
  // Show which value a setting has.
  show(name, value) {
    const row = this.root.querySelector(`[data-set="${name}"]`), range = row.querySelector('input');
    if (range) range.value = value;
    for (const b of row.querySelectorAll('[data-v]')) b.setAttribute('aria-pressed', b.dataset.v === String(value));
  }
  open(focus) { this.root.scrollTop = 0; if (focus) this.items(this.rows()[0])[0]?.focus(); else document.activeElement?.blur(); }
  rows() { return [...this.root.querySelectorAll('.row')].filter(r => r.offsetParent); }
  items(row) { return [...row.querySelectorAll('button, input, a')].filter(e => e.offsetParent); }
  nav(dir) {
    const rows = this.rows(), now = document.activeElement, at = rows.findIndex(r => r.contains(now));
    if (dir === 'select') { if (at >= 0) now.click(); else this.items(rows[0])[0].focus(); return; }
    if (at < 0) { this.items(rows[0])[0].focus(); return; }
    if (dir === 'up' || dir === 'down') {
      const items = this.items(rows[(at + (dir === 'up' ? rows.length - 1 : 1)) % rows.length]);
      const to = items.find(i => i.getAttribute('aria-pressed') === 'true') ?? items[0]; to.focus(); to.scrollIntoView({ block: 'nearest' }); return;
    }
    const step = dir === 'left' ? -1 : 1;
    if (now.type === 'range') { step < 0 ? now.stepDown() : now.stepUp(); now.dispatchEvent(new Event('input', { bubbles: true })); return; }
    const items = this.items(rows[at]); items[Math.max(0, Math.min(items.length - 1, items.indexOf(now) + step))].focus();
  }
}
