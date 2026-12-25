// Per-function code size: links an unstripped copy and reads its name section.
import { execSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
const root = new URL('..', import.meta.url).pathname, tmp = root + 'build/named.wasm';
const cmds = JSON.parse(execSync('ninja -C build -t compdb', { cwd: root, maxBuffer: 1e8 }).toString().replace(/^ninja:.*\n/, ''));
const link = cmds.map(c => c.command).find(c => /--strip-all/.test(c));
const cmd = link.replace(/^: && /, '').split(' && ')[0].replace('-Wl,--strip-all', '').replace(/-o \S+/, `-o ${tmp}`);
execSync(cmd, { cwd: root + 'build' });
execSync(`node tools/shrink.mjs ${tmp}`, { cwd: root });
const b = readFileSync(tmp); let p = 8;
const leb = () => { let r = 0, s = 0, c; do { c = b[p++]; r |= (c & 127) << s; s += 7; } while (c & 128); return r >>> 0; };
const sizes = [], names = {}, sect = {};
while (p < b.length) {
  const id = b[p++], n = leb(), end = p + n; sect[id] = n;
  if (id === 10) { const c = leb(); for (let i = 0; i < c; i++) { const s = leb(); sizes.push(s); p += s; } }
  if (id === 0) { const l = leb(), nm = b.toString('utf8', p, p + l); p += l;
    if (nm === 'name') while (p < end) { const t = b[p++], s = leb(), e = p + s;
      if (t === 1) { const c = leb(); for (let i = 0; i < c; i++) { const k = leb(), q = leb(); names[k] = b.toString('utf8', p, p + q); p += q; } } p = e; } }
  p = end;
}
console.log('code', sect[10], 'data', sect[11]);
sizes.map((s, i) => [s, names[i] ?? i]).sort((a, b) => b[0] - a[0]).slice(0, 45).forEach(r => console.log(String(r[0]).padStart(6), r[1]));
