// Plays the demo in headless Chrome and reports frame rate, sync and errors.
// node tools/browser.mjs [start seconds] [run seconds] [screenshot.png] [extra query]
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { readFile, mkdtemp, rm } from 'node:fs/promises';
import { writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
const [from = 0, secs = 190, shot, extra = ''] = process.argv.slice(2), web = new URL('../web/', import.meta.url);
const types = { html: 'text/html', js: 'text/javascript', wasm: 'application/wasm' };
const srv = createServer(async (q, r) => { const p = q.url.split('?')[0].slice(1) || 'index.html';
  try { const b = await readFile(new URL(p, web)); r.writeHead(200, { 'content-type': types[p.split('.').pop()] ?? 'application/octet-stream' }); r.end(b); } catch { r.writeHead(404); r.end(); } }).listen(0, '127.0.0.1');
await new Promise(ok => srv.once('listening', ok));
const dir = await mkdtemp(tmpdir() + '/lux-chrome-');
const chrome = spawn('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', ['--headless=new', '--mute-audio', '--remote-debugging-port=0', `--user-data-dir=${dir}`, '--no-first-run', '--window-size=1280,720', '--autoplay-policy=no-user-gesture-required', 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const port = await new Promise(ok => { let s = ''; chrome.stderr.on('data', d => { const m = /ws:\/\/[^:]+:(\d+)/.exec(s += d); if (m) ok(m[1]); }); });
const page = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(p => p.type === 'page');
const ws = new WebSocket(page.webSocketDebuggerUrl); await new Promise(ok => { ws.onopen = ok; });
let n = 0, errors = 0; const wait = new Map();
ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id) wait.get(m.id)?.(m.result);
  if (m.method === 'Runtime.exceptionThrown' || (m.method === 'Runtime.consoleAPICalled' && m.params.type === 'error') || (m.method === 'Log.entryAdded' && m.params.entry.level === 'error')) { errors++; console.log('ERROR', JSON.stringify(m.params).slice(0, 400)); } };
const send = (method, params = {}) => new Promise(ok => { wait.set(++n, ok); ws.send(JSON.stringify({ id: n, method, params })); });
const ev = async x => (await send('Runtime.evaluate', { expression: x, returnByValue: true, userGesture: true })).result?.value;
const sleep = ms => new Promise(ok => setTimeout(ok, ms));
await send('Runtime.enable'); await send('Log.enable'); await send('Page.enable');
await send('Page.navigate', { url: `http://127.0.0.1:${srv.address().port}/?t=${from}${extra}` });
const t0 = Date.now(); while ((await ev('window.demoStats?.state')) !== 'ready' && Date.now() - t0 < 30000) await sleep(50);
console.log(`ready after ${Date.now() - t0} ms, state ${await ev('demoStats.state')}`);
if (shot) writeFileSync(shot.replace('.png', '-start.png'), Buffer.from((await send('Page.captureScreenshot')).data, 'base64'));
await ev('document.getElementById("start").click()');
let last = 0, low = 1e9;
for (let i = 0; i < secs / 4; i++) { await sleep(4000); const s = JSON.parse(await ev('JSON.stringify({...demoStats, size: document.getElementById("screen").height})'));
  const fps = (s.frames - last) / 4; last = s.frames; if (i && s.state === 'playing') low = Math.min(low, fps);
  console.log(`t=${s.t.toFixed(1)} fps=${fps.toFixed(1)} latency=${(s.latency * 1000).toFixed(0)}ms sync=${(s.audioError * 1000).toFixed(0)}ms ${s.size}p ${s.state}`); if (s.state === 'ended') break; }
if (shot) writeFileSync(shot, Buffer.from((await send('Page.captureScreenshot')).data, 'base64'));
console.log(`lowest ${low.toFixed(1)} fps, ${errors} errors`);
ws.close(); chrome.kill(); srv.close(); await new Promise(ok => chrome.once('exit', ok)); await rm(dir, { recursive: true, force: true, maxRetries: 5 });
process.exit(errors ? 1 : 0);
