// Renders the 1200x630 link preview image from the game. Usage:
//   node test/shot.mjs web 'index.html?seed=1&auto=0&quality=ultra' test/cover.mjs
// The spots below belong to seed 1; without a seed the game picks a random city.
// Set COVER=all to render every candidate as cover-<n>.jpg instead of just the chosen one.
const SPOTS = [
  // place, seconds of driving, camera: distance, angle off the car's tail, height, pitch
  { x: 5000, z: -3000, t: 3, d: 7.5, a: .42, y: 1.5, p: .10 },
  { x: 5000, z: -3000, t: 5, d: 7, a: -.38, y: 1.2, p: .13 },
  { x: 0, z: 0, t: 2, d: 7.5, a: .4, y: 1.4, p: .11 },
  { x: 900, z: 900, t: 4, d: 7.5, a: -.4, y: 1.4, p: .11 },
];
const CHOSEN = 1;

export default async ({ ev, shot, sleep, S }) => {
  await S('Emulation.setDeviceMetricsOverride', { width: 1200, height: 630, deviceScaleFactor: 1, mobile: false });
  for (let k = 0; k < 80 && !(await ev('!!window.nocturnia')); k++) await sleep(250);
  await ev(`(()=>{nocturnia.stop();document.querySelectorAll('.hud,#settings,#help').forEach(e=>e.style.display='none');
    const t=document.createElement('div');t.innerHTML='<b>NOCTURNIA</b><span>The infinite city. It is night, and it is raining.</span>';
    t.style.cssText='position:fixed;inset:0;display:flex;flex-direction:column;align-items:center;padding-top:62px;color:#fff;background:linear-gradient(#05060bb0,#05060b00 48%)';
    t.children[0].style.cssText='font-weight:200;font-size:104px;line-height:1.1;letter-spacing:.2em;margin-right:-.2em;text-shadow:0 0 26px #ff2f8f,0 0 70px #ff2f8f';
    t.children[1].style.cssText='font-size:27px;letter-spacing:.04em;text-shadow:0 0 10px #000,0 0 4px #000';document.body.append(t)})()`);
  const one = async (s, name) => {
    await ev(`(()=>{const n=nocturnia,c=n.car;n.setFly(null);n.goTo(${s.x},${s.z});for(let k=0;k<${s.t}*30;k++)n.step(1/30,{gas:.7,brake:0,steer:0,hand:0});
      const h=c.h+${s.a};n.setFly({x:c.x-Math.cos(h)*${s.d},y:${s.y},z:c.z-Math.sin(h)*${s.d},yaw:h,pitch:${s.p}});n.step(1/60);n.flash=0;for(let k=0;k<3;k++)n.draw(1/60)})()`);
    await shot(name);
  };
  if (process.env.COVER === 'all') for (const [k, s] of SPOTS.entries()) await one(s, `cover-${k}`);
  else await one(SPOTS[CHOSEN], 'cover');
};
