// Keyboard, gamepad, touch, tilt and menu tests in headless Chrome. Usage:
//   node test/shot.mjs <output folder> 'index.html?seed=1&quality=low' test/controls.mjs
export default async ({ ev, shot, sleep, S }) => {
  let failed = 0;
  const check = (name, ok, info = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`); if (!ok) failed++; };
  const ready = async () => { for (let k = 0; k < 60; k++) { try { if (await ev('!!window.nocturnia')) return; } catch { /* still navigating */ } await sleep(200); } };
  const shown = q => ev(`!!document.querySelector('${q}')?.offsetParent`), state = () => ev('nocturnia.state'), speed = () => ev('nocturnia.car.speed');
  const ctl = () => ev('(()=>{const i=nocturnia.input;let c;for(let k=0;k<30;k++)c=i.read(1/60,0);return c})()');
  const key = async (code, up = true) => { const k = { code, key: code }; await S('Input.dispatchKeyEvent', { type: 'keyDown', ...k, ...(code === 'Enter' ? { key: 'Enter', text: '\r', windowsVirtualKeyCode: 13 } : {}) }); if (up) await S('Input.dispatchKeyEvent', { type: 'keyUp', ...k }); };
  await ready();

  // ---- keyboard
  check('starts in the menu', await state() === 'start' && await shown('#menu'));
  await key('Enter'); if (await state() === 'start') { await key('ArrowDown'); await key('Enter'); }
  check('Enter drives', await state() === 'play' && !(await shown('#menu')));
  check('no touch controls with a keyboard', !(await shown('#touch')));
  await key('KeyW', false); await sleep(1200); const v = await speed(); check('W accelerates', v > 2, `${v.toFixed(1)} m/s`);
  await key('Escape'); const p0 = await ev('nocturnia.car.x+nocturnia.car.z'); await sleep(400);
  check('Escape pauses and freezes the car', await state() === 'paused' && p0 === await ev('nocturnia.car.x+nocturnia.car.z'));
  const perf = await ev(`document.getElementById('perf').innerText`); check('the pause menu shows fps and resolution', /\d+ fps at \d+% resolution, low quality/.test(perf), perf);
  await shot('menu-keys'); await S('Input.dispatchKeyEvent', { type: 'keyUp', code: 'KeyW' });
  await key('Escape'); check('Escape resumes', await state() === 'play');
  check('nothing stays pressed after a pause', (await ctl()).gas === 0);

  // ---- gamepad
  await ev(`(()=>{window.pad={id:'Test pad',index:0,connected:true,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:17},()=>({pressed:false,value:0})),vibrationActuator:{playEffect:(t,o)=>{window.rumbled=o;return Promise.resolve()}}};navigator.getGamepads=()=>[window.pad]})()`);
  const btn = (k, val) => ev(`(()=>{pad.buttons[${k}]={pressed:${val}>.5,value:${val}}})()`), tap = async k => { await btn(k, 1); await sleep(90); await btn(k, 0); await sleep(90); };
  await sleep(100); await btn(7, .6); await ev('pad.axes[0]=.8'); await sleep(100); let c = await ctl();
  check('trigger is analogue, stick steers right', Math.abs(c.gas - .6) < .01 && c.steer > .3 && c.steer < .9, JSON.stringify(c));
  check('gamepad is the active device', await ev('document.body.dataset.device') === 'pad');
  await btn(7, 0); await ev('pad.axes[0]=0'); await tap(9); check('Start pauses', await state() === 'paused'); await shot('menu-pad');
  for (let k = 0; k < 8 && !(await ev(`document.activeElement.closest('[data-set=quality]')!==null`)); k++) await tap(13);
  await tap(15); await tap(0); check('menu works from the pad', await ev('nocturnia.R.quality') === 'medium', await ev('nocturnia.R.quality'));
  // A setting clicked with the mouse makes the browser hide the focus marker from then on.
  const at = await ev(`(()=>{const r=document.querySelector('[data-set=quality] [data-v=low]').getBoundingClientRect();return{x:r.x+r.width/2,y:r.y+r.height/2}})()`);
  for (const type of ['mousePressed', 'mouseReleased']) await S('Input.dispatchMouseEvent', { type, ...at, button: 'left', clickCount: 1 });
  const marked = () => ev(`document.activeElement.closest('.row')!==null&&getComputedStyle(document.activeElement).outlineStyle==='solid'`);
  await tap(1); await tap(9); const m0 = await marked(); await tap(13); check('the pad always sees what is selected', await state() === 'paused' && m0 && await marked());
  await ev(`document.querySelector('[data-do=drive]').focus()`); await btn(0, 1); await sleep(120); c = await ctl();
  check('A resumes without pulling the handbrake', await state() === 'play' && c.hand === 0); await btn(0, 0); await sleep(80); await btn(0, 1); await sleep(80); check('A is the handbrake', (await ctl()).hand === 1); await btn(0, 0);
  await ev('nocturnia.input.rumble(.8)'); check('crashes rumble', await ev('window.rumbled?.strongMagnitude') === .8);
  await ev('navigator.getGamepads=()=>[]'); await sleep(100); check('unplugging pauses', await state() === 'paused');

  // ---- a phone held upright
  await S('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
  const phone = (w, h, angle) => S('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 2, mobile: true, screenOrientation: { type: angle ? 'landscapePrimary' : 'portraitPrimary', angle } });
  await phone(390, 844, 0); await S('Page.reload'); await sleep(300); await ready(); await sleep(300);
  check('upright phone draws landscape', await ev(`(()=>{const v=document.getElementById('view');return v.clientWidth===844&&v.clientHeight===390})()`));
  await shot('phone-upright-menu');
  const box = q => ev(`(()=>{const r=document.querySelector('${q}').getBoundingClientRect();return{x:r.x+r.width/2,y:r.y+r.height/2}})()`);
  let points = []; const send = type => S('Input.dispatchTouchEvent', { type, touchPoints: points });
  const press = async (id, p) => { points.push({ ...p, id }); await send('touchStart'); }, slide = async (id, p) => { Object.assign(points.find(q => q.id === id), p); await send('touchMove'); }, lift = async id => { points = points.filter(q => q.id !== id); await send('touchEnd'); };
  const tapOn = async q => { await press(9, await box(q)); await lift(9); await sleep(250); };
  await tapOn('[data-do=drive]'); check('tapping Drive drives', await state() === 'play', await state());
  await sleep(300); check('touch controls appear', await shown('#gas') && await shown('#wheel'));
  await press(1, { x: 120, y: 200 }); await slide(1, { x: 120, y: 235 }); await press(2, await box('#gas')); await sleep(150); c = await ctl();
  check('two thumbs: gas and steering right, along the turned screen', c.gas === 1 && c.steer > .2 && c.steer < .7, JSON.stringify(c)); await shot('phone-upright-drive');
  await slide(2, await box('#brake')); await sleep(60); c = await ctl(); check('thumb slides from gas to brake', c.gas === 0 && c.brake === 1);
  await lift(1); await lift(2); await sleep(60); c = await ctl(); check('letting go releases everything', !c.gas && !c.brake && Math.abs(c.steer) < .01);

  // ---- landscape, and tilt
  await phone(844, 390, 90); await sleep(400); check('landscape phone is not turned', await ev(`getComputedStyle(document.getElementById('game')).transform`) === 'none');
  await tapOn('[data-act=pause]'); check('pause button', await state() === 'paused');
  await tapOn('[data-v=tilt]'); await sleep(1700); check('no sensor: says so and stays on touch', await ev(`document.body.dataset.steer==='touch'&&!document.getElementById('tiltnote').hidden`)); await shot('phone-menu');
  // Held like a steering wheel in landscape (top edge to the left), then turned clockwise.
  const orient = (beta, gamma) => ev(`dispatchEvent(new DeviceOrientationEvent('deviceorientation',{alpha:0,beta:${beta},gamma:${gamma}}))`);
  await press(9, await box('[data-v=tilt]')); await lift(9); await sleep(200); await orient(0, -80); await sleep(300);
  check('tilt switches on', await ev('document.body.dataset.steer') === 'tilt', await ev('nocturnia.input.tilt.status')); await shot('phone-menu-tilt');
  await tapOn('[data-do=drive]'); await sleep(200); check('tilt hides the steering pad', !(await shown('#wheel')) && await shown('#gas')); await shot('phone-tilt');
  c = await ctl(); check('level is straight ahead', Math.abs(c.steer) < .01, c.steer.toFixed(2));
  // Directions are worked out from the definition: with the top edge left, "right" is the bottom edge.
  await orient(15, -60); c = await ctl(); check('right side down steers right', c.steer > .2, c.steer.toFixed(2));
  await orient(-15, -60); c = await ctl(); check('left side down steers left', c.steer < -.2, c.steer.toFixed(2));
  await ev(`nocturnia.input.use('pad')`); check('another device hides the touch controls', !(await shown('#touch')));
  await press(3, { x: 420, y: 150 }); await lift(3); check('touching the screen brings them back', await shown('#gas'));
  if (failed) throw new Error(`${failed} control checks failed`);
};
