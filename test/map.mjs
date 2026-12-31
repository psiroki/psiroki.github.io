// Street plan tests: random seeds, picking a spot, touch. Usage:
//   node test/shot.mjs <output folder> map.html test/map.mjs
export default async ({ ev, shot, sleep, S }) => {
  let failed = 0;
  const check = (name, ok, info = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`); if (!ok) failed++; };
  const until = async e => { for (let k = 0; k < 60; k++) { try { if (await ev(e)) return true; } catch { /* navigating */ } await sleep(150); } return false; };
  const ready = () => until(`document.getElementById('menu') && document.getElementById('seed').value > 0`), seed = () => ev(`document.getElementById('seed').value`);
  const open = () => ev(`!document.getElementById('menu').hidden`), href = () => ev(`document.getElementById('drive').getAttribute('href')`);
  const menuAt = () => ev(`(()=>{const r=document.getElementById('menu').getBoundingClientRect();return[r.left,r.top,r.right,r.bottom]})()`);

  await ready(); const a = await seed(); await S('Page.reload'); await sleep(400); await ready(); const b = await seed();
  check('starts with a random city', a !== b, `${a}, ${b}`);
  await ev(`document.getElementById('random').click()`); check('the button picks another', await seed() !== b);
  await ev(`location.search='?seed=7'`); await sleep(400); await ready(); check('?seed= is kept', await seed() === '7');

  // ---- mouse
  const mouse = (type, x, y) => S('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mouseReleased' ? 0 : 1, clickCount: 1 });
  check('no menu at first', !(await open()));
  await mouse('mousePressed', 1000, 500); await mouse('mouseReleased', 1000, 500); await sleep(150);
  const m = await menuAt(); check('a click opens the menu nearby', await open() && Math.hypot((m[0] + m[2]) / 2 - 1000, (m[1] + m[3]) / 2 - 500) < 150, m.map(Math.round).join()); await shot('map-pick');
  await mouse('mousePressed', 600, 600); await mouse('mouseMoved', 650, 640); await mouse('mouseMoved', 700, 640); await mouse('mouseReleased', 700, 640); await sleep(150);
  const m2 = await menuAt(); check('dragging pans, and the menu stays on its spot', Math.abs(m2[0] - m[0] - 100) < 3 && Math.abs(m2[1] - m[1] - 40) < 3, m2.map(Math.round).join());
  await S('Input.dispatchKeyEvent', { type: 'keyDown', code: 'Escape', key: 'Escape' }); await sleep(100); check('Escape closes it', !(await open()));

  // ---- touch
  await S('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
  await S('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 2, mobile: true }); await sleep(300);
  const touch = async (type, ...p) => { await S('Input.dispatchTouchEvent', { type, touchPoints: p.map(([x, y], k) => ({ x, y, id: k + 1 })) }); await sleep(40); };
  await touch('touchStart', [360, 500]); await touch('touchEnd'); await sleep(200); const t = await menuAt();
  check('a tap opens the menu inside the screen', await open() && t[0] >= 0 && t[2] <= 390, t.map(Math.round).join()); await shot('map-phone');
  const h0 = await href();                      // the second finger lands on the open menu, which must not get in the way
  await touch('touchStart', [150, 500]); await touch('touchStart', [150, 500], [250, 500]); await touch('touchMove', [100, 500], [300, 500]); await touch('touchMove', [50, 500], [350, 500]); await touch('touchEnd'); await sleep(200);
  check('pinching does not pick a spot', await href() === h0); await shot('map-pinch');

  // ---- to the game and back
  await ev(`document.getElementById('drive').click()`); await until('!!window.nocturnia');
  const url = await ev('location.search'); check('Drive here opens the game there', `index.html${url}` === h0, url);
  await ev('history.back()'); await sleep(400); await ready();
  const zoom = Number(await ev(`new URLSearchParams(location.search).get('zoom')`)); check('Back returns to the same city, still zoomed by the pinch', await seed() === '7' && Math.abs(zoom - 1.8) < .1, `zoom ${zoom}`);

  // ---- the car starts exactly where the plan shows it, however much city is loaded
  const spots = await ev(`(async()=>{const {x}=await (await import('./js/wasm.js')).loadCity(),D=240,o=[];x.set_seed(7);
    for(let k=0;k<40;k++){const px=Math.round(Math.sin(k*7.1)*4000),pz=Math.round(Math.cos(k*3.3)*4000),ci=Math.floor(px/D),cj=Math.floor(pz/D),out=[];
      for(const r of [2,4]){x.sim_clear();x.grid_begin(Math.floor(px/8)*8-512,Math.floor(pz/8)*8-512);for(let j=cj-r;j<=cj+r;j++)for(let i=ci-r;i<=ci+r;i++)x.sim_add_chunk(i,j,0);x.car_reset(px,pz,2);x.sim_step(0,0,0,0,0);out.push([...new Float64Array(x.memory.buffer,x.car_ptr(),3)])}
      o.push([px,pz,...out])}return o})()`);
  const gap = Math.max(...spots.map(([, , p, q]) => Math.hypot(p[0] - q[0], p[1] - q[1]))), far = Math.max(...spots.map(([x, z, p]) => Math.hypot(p[0] - x, p[1] - z)));
  check('a click leads to a street close by', gap < .01 && far < 80, `at most ${far.toFixed(0)} m away`);
  const [x, z, p] = spots[3]; await ev(`location.href='index.html?seed=7&quality=low&x=${x}&z=${z}'`); await sleep(400); await until('!!window.nocturnia');
  const car = await ev('[nocturnia.car.x,nocturnia.car.z]'); check('the game puts the car there', Math.hypot(car[0] - p[0], car[1] - p[1]) < 1, car.map(Math.round).join());
  if (failed) throw new Error(`${failed} street plan checks failed`);
};
