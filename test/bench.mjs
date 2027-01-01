// Checks that skipping hidden box faces doesn't change the picture, that slow devices switch to
// Low, then a short run of the benchmark. Usage:
//   node test/shot.mjs <output folder> 'index.html?seed=1&auto=0&quality=low' test/bench.mjs
export default async ({ ev, shot, sleep, S }) => {
  let failed = 0;
  const check = (name, ok, info = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`); if (!ok) failed++; };
  const until = async (e, n = 200) => { for (let k = 0; k < n; k++) { try { if (await ev(e)) return true; } catch { /* navigating */ } await sleep(150); } return false; };
  await S('Emulation.setDeviceMetricsOverride', { width: 960, height: 540, deviceScaleFactor: 1, mobile: false });
  await until('!!window.nocturnia');

  // The same frame twice, with all faces and with the half boxes, from the road and from the air.
  const r = await ev(`(()=>{const n=nocturnia,R=n.R,g=R.gl;n.stop();const out=[];
    const grab=full=>{R.tune.full=full;n.flash=0;n.draw(0);const w=g.drawingBufferWidth,h=g.drawingBufferHeight,p=new Uint8Array(w*h*4);g.bindFramebuffer(g.FRAMEBUFFER,null);g.readPixels(0,0,w,h,g.RGBA,g.UNSIGNED_BYTE,p);return p};
    n.x.church_site(0,0);const [t,i,j]=new Int32Array(n.x.memory.buffer,n.x.site_ptr(),3);
    for(const [x,z] of [[0,0],[5000,-3000],[-2600,900],[i*240,j*240]])for(const [y,yaw,pitch] of [[2,.4,0],[2,2.9,.3],[14,4.4,-.1],[90,1.2,-.5],[160,5.5,-1.1]]){
      n.goTo(x,z);n.setFly({x:n.car.x,y,z:n.car.z,yaw,pitch});for(let k=0;k<30;k++)n.step(1/30);
      const a=grab(true),b=grab(false),c=grab(true);let d=0,base=0;for(let k=0;k<a.length;k+=4){const e=(p,q)=>Math.max(Math.abs(p[k]-q[k]),Math.abs(p[k+1]-q[k+1]),Math.abs(p[k+2]-q[k+2]))>24;if(e(a,b))d++;if(e(a,c))base++}
      out.push([d/(a.length/4)*100,base/(a.length/4)*100])}
    R.tune.full=false;n.setFly(null);return out})()`);
  const worst = Math.max(...r.map(v => v[0])), noise = Math.max(...r.map(v => v[1]));
  check('half boxes draw the same picture', worst < .1, `${r.length} views, at most ${worst.toFixed(3)}% of pixels differ (${noise.toFixed(3)}% between identical frames)`);

  // A slow device goes from Medium to Low by itself, unless the player picked Medium.
  const start = async (stored, query = '') => {
    await ev(`localStorage.clear();for(const [k,v] of Object.entries(${JSON.stringify(stored)}))localStorage.setItem('nocturnia.'+k,v);window.nocturnia=undefined`);
    await S('Page.navigate', { url: `${await ev('location.origin')}/index.html?seed=1${query}` }); await sleep(300); await until('!!window.nocturnia');
  };
  const drive = (ms, n) => ev(`(()=>{const n=nocturnia,R=n.R;n.stop();for(let k=0;k<40;k++)n.step(.1);for(let k=0;k<${n}*90;k++)n.adapt(${ms});n.draw(0);return R.quality+' '+Math.round(R.q.scale*R.scale*100)})()`);
  await start({}); let d = await drive(16.7, 8); check('a fast device stays on Medium', d.startsWith('medium'), d);
  await start({}); d = await drive(66, 2); check('a slow device gets Low', d.startsWith('low'), d);
  check('and starts with it next time', await ev(`localStorage.getItem('nocturnia.quality')`) === 'low');
  await start({}); d = await ev(`(()=>{const n=nocturnia;n.stop();for(let k=0;k<40;k++)n.step(.1);let t=0;while(n.R.quality==='medium'&&t<60000){n.adapt(100);t+=100}return t})()`);
  check('within about 2 seconds of measuring at 10 fps', d <= 2500, `${d} ms`);
  await start({}); d = await ev(`(()=>{const n=nocturnia,R=n.R;n.stop();for(let k=0;k<40;k++)n.step(.1);for(let k=0;k<900;k++)n.adapt(k%30?16.7:700);return R.quality+' '+Math.round(R.q.scale*R.scale*100)})()`);
  check('hitches on a fast device change nothing', d === 'medium 80', d);
  await start({ quality: 'medium' }); d = await drive(25, 6); check('so does one where Medium was only the default', d.startsWith('low'), d);
  await start({ quality: 'medium', picked: 1 }); d = await drive(66, 4); check('a picked Medium stays, at 35%', d === 'medium 35', d);
  await start({}, '&quality=medium'); d = await drive(66, 4); check('so does one from the address', d === 'medium 35', d);
  await start({}); await ev(`document.querySelector('[data-set=quality][data-v=medium], [data-set=quality] [data-v=medium]').click()`); d = await drive(66, 4); check('picking it in the menu counts', d === 'medium 35', d);

  const origin = await ev('location.origin'), kept = await ev(`localStorage.getItem('nocturnia.quality')`);
  await S('Page.navigate', { url: `${origin}/index.html?bench=0.3` }); await sleep(500);
  check('the benchmark finishes', await until('!!window.nocturnia?.bench'));
  const text = await ev('nocturnia.bench'); console.log(text);
  check('every test has numbers', text.split('\n').filter(l => /\d+ fps +\d+\.\d ms/.test(l)).length === 12);
  check('the results are on screen, with a Copy button', await ev(`document.querySelector('#bench textarea').value===nocturnia.bench&&!!document.querySelector('[data-b=copy]').offsetParent`));
  const [x, y] = await ev(`(()=>{const r=document.querySelector('[data-b=copy]').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()`);
  for (const type of ['mousePressed', 'mouseReleased']) await S('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
  await sleep(300);
  check('Copy works', await ev(`document.querySelector('[data-b=copy]').textContent`) === 'Copied');
  check('the chosen quality is left alone', await ev(`localStorage.getItem('nocturnia.quality')`) === kept, kept); await shot('bench');
  if (failed) throw new Error(`${failed} benchmark checks failed`);
};
