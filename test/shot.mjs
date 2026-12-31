// Runs the game in headless Chrome, takes screenshots and measures frame time.
// Usage: node test/shot.mjs <output folder> [page, default index.html?seed=1&auto=0&quality=high] [script]
import { spawn } from 'node:child_process';
import http from 'node:http';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

const out = process.argv[2], page = process.argv[3] ?? 'index.html?seed=1&auto=0&quality=high', script = process.argv[4];
if (!out) { console.error('Usage: node test/shot.mjs <output folder> [page] [script file]'); process.exit(2); }
fs.mkdirSync(out, { recursive: true });
const root = new URL('../web/', import.meta.url).pathname, types = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.jpg': 'image/jpeg','.wasm': 'application/wasm' };
const server = http.createServer((q, r) => {
  const f = path.join(root, path.normalize(decodeURIComponent(q.url.split('?')[0])));
  fs.readFile(f, (e, d) => { r.writeHead(e ? 404 : 200, { 'content-type': types[path.extname(f)] ?? 'application/octet-stream' }); r.end(e ? '' : d); });
}).listen(0, '127.0.0.1');
await new Promise(r => server.on('listening', r));
const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'nocturnia-'));
const chrome = spawn(process.env.CHROME ?? 'google-chrome', ['--headless=new', '--remote-debugging-port=0', `--user-data-dir=${profile}`, '--no-first-run',
  '--ignore-gpu-blocklist', '--enable-gpu', ...(process.env.GL ?? '--use-angle=gl-egl').split(' '), '--window-size=1600,900', '--mute-audio', 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
let code = 0;
try {
  const url = await new Promise((ok, no) => { let s = ''; chrome.stderr.on('data', d => { s += d; const m = s.match(/ws:\/\/\S+/); if (m) ok(m[0]); }); chrome.on('exit', () => no(new Error('Chrome quit: ' + s.slice(-500)))); setTimeout(() => no(new Error('Chrome did not start')), 20000); });
  const ws = new WebSocket(url); await new Promise(r => { ws.onopen = r; });
  let id = 0; const wait = new Map();
  ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id) { const [ok, no] = wait.get(m.id); wait.delete(m.id); m.error ? no(new Error(m.error.message)) : ok(m.result); }
    else if (m.method === 'Runtime.exceptionThrown') { code = 1; console.log('EXCEPTION', m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text); }
    else if (m.method === 'Runtime.consoleAPICalled') console.log('console:', ...m.params.args.map(a => a.value ?? a.description));
    else if (m.method === 'Log.entryAdded') console.log('log:', m.params.entry.text); };
  const send = (method, params = {}, sessionId) => new Promise((ok, no) => { wait.set(++id, [ok, no]); ws.send(JSON.stringify({ id, method, params, sessionId })); });
  const { targetInfos } = await send('Target.getTargets'), t = targetInfos.find(t => t.type === 'page');
  const { sessionId } = await send('Target.attachToTarget', { targetId: t.targetId, flatten: true }), S = (m, p) => send(m, p, sessionId);
  await S('Runtime.enable'); await S('Log.enable'); await S('Page.enable');
  await S('Emulation.setDeviceMetricsOverride', { width: 1600, height: 900, deviceScaleFactor: 1, mobile: false });
  await S('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/${page}` });
  const ev = async expression => { const r = await S('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true }); if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text); return r.result.value; };
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const shot = async name => { const { data } = await S('Page.captureScreenshot', { format: 'jpeg', quality: 88 }); fs.writeFileSync(path.join(out, name + '.jpg'), Buffer.from(data, 'base64')); console.log('shot', name); };
  if (script) await (await import(path.resolve(script))).default({ ev, shot, sleep, S });
  else {
    await sleep(3000); await shot('page');
  }
} catch (e) { console.log('ERROR', e.message); code = 1; } finally { chrome.kill(); server.close(); setTimeout(() => { fs.rmSync(profile, { recursive: true, force: true, maxRetries: 5 }); process.exit(code); }, 500); }
