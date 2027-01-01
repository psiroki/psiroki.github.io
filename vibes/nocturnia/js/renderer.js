// WebGL2 renderer. Each frame: mirrored city -> main scene (HDR, multisampled) -> bloom -> screen.
import { programs } from './shaders.js';
import { MODELS, WHEELS } from './models.js';

const D = 240, INST = 48;
// Instance kinds from city.c, grouped by how they are drawn.
const GROUND = new Set([5, 7, 8]), SMALL = new Set([1, 3, 4]), HOLO = 9, TREE = 10, ROOF = 12;
// Vertex ranges in the box mesh. No more than three faces of a box can be seen, so most are
// drawn as a half box that turns to the camera. From above, a pitched roof shows more.
const HALF = [0, 18], FULL = [18, 36];
// dpr caps the canvas pixels per page pixel; scale is the 3D resolution relative to the canvas.
// lights, taps and ripples are compiled into the shaders, see programs() in shaders.js.
const FINE = { dpr: 1.5, lights: 8, taps: 4, ripples: true };
export const QUALITY = {
  low:    { dpr: 1, lights: 3, taps: 1, ripples: false, scale: .6, msaa: 0, mirror: .35, view: 380, rain: 3500, splash: 300, traffic: 30 },
  medium: { ...FINE, scale: .8, msaa: 2, mirror: .5, view: 620, rain: 7000, splash: 700, traffic: 50 },
  high:   { ...FINE, scale: 1, msaa: 4, mirror: .5, view: 760, rain: 12000, splash: 1200, traffic: 70 },
  ultra:  { ...FINE, scale: 1, msaa: 4, mirror: 1, view: 960, rain: 20000, splash: 2000, traffic: 110 },
};

export class Renderer {
  // Switches for the benchmark and its test: draw all box faces, draw the mirror pass.
  tune = { full: false, mirror: true };
  constructor(canvas) {
    const gl = this.gl = canvas.getContext('webgl2', { antialias: false, alpha: false, powerPreference: 'high-performance' });
    if (!gl) throw new Error('Nocturnia needs WebGL2, which this browser or graphics driver does not offer.');
    // Either one makes RGBA16F renderable; some phones only have the second.
    if (!gl.getExtension('EXT_color_buffer_float') && !gl.getExtension('EXT_color_buffer_half_float')) throw new Error('Nocturnia needs floating-point render targets (EXT_color_buffer_float).');
    gl.getExtension('OES_texture_float_linear');
    this.canvas = canvas; this.chunks = new Map(); this.scale = 1; this.built = new Map();   // the shaders come with setQuality()
    this.frame = new Float32Array(16 + 32);
    this.ubo = [0, 1].map(() => { const b = gl.createBuffer(); gl.bindBuffer(gl.UNIFORM_BUFFER, b); gl.bufferData(gl.UNIFORM_BUFFER, this.frame.byteLength, gl.DYNAMIC_DRAW); return b; });

    this.cube = this.buffer(cube()); this.quad = this.buffer(new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]));
    this.empty = gl.createVertexArray();
    this.models = {};
    for (const [name, data] of Object.entries(MODELS)) {
      const vao = gl.createVertexArray(); gl.bindVertexArray(vao); this.buffer(data);
      this.attr(0, 4, 28, 0, 0); this.attr(1, 3, 28, 16, 0);
      this.models[name] = { vao, n: data.length / 7 };
    }
    this.plane = this.boxVao(new Float32Array(12)); this.dynHalo = this.spriteVao(8); this.puffs = this.spriteVao(8); this.shadows = this.spriteVao(8);
    this.cells = this.dataTexture(gl.RGBA32UI, 128, 128); this.lights = this.dataTexture(gl.RGBA32F, 1024, 32);
    gl.bindVertexArray(null);
  }
  buffer(data) { const gl = this.gl, b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW); return b; }
  attr(i, n, stride, off, div) { const gl = this.gl; gl.enableVertexAttribArray(i); gl.vertexAttribPointer(i, n, gl.FLOAT, false, stride, off); gl.vertexAttribDivisor(i, div); }
  dataTexture(fmt, w, h) {
    const gl = this.gl, t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, fmt, w, h);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST); return t;
  }
  boxVao(data) {
    const gl = this.gl, vao = gl.createVertexArray(); gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.cube); this.attr(0, 3, 24, 0, 0); this.attr(1, 3, 24, 12, 0);
    const buf = this.buffer(data); for (let k = 0; k < 3; k++) this.attr(2 + k, 4, INST, k * 16, 1);
    return { vao, buf };
  }
  spriteVao(floats, data) {
    const gl = this.gl, vao = gl.createVertexArray(); gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.quad); this.attr(0, 2, 8, 0, 0);
    const buf = this.buffer(data ?? new Float32Array(floats)); this.attr(1, 4, 32, 0, 1); this.attr(2, 4, 32, 16, 1);
    return { vao, buf, n: data ? data.length / 8 : 0 };
  }

  setQuality(name, change) { this.q = { ...QUALITY[name], ...change }; this.quality = name; this.dirty = true; this.compile(); }
  // Builds the shaders this quality needs. Those it shares with an earlier one are reused.
  compile() {
    const gl = this.gl, wanted = Object.entries(programs(this.q)).map(([name, [vs, fs]]) => ({ name, vs, fs, key: vs + fs }));
    // Start every compile first, then collect: drivers can work in parallel.
    const pending = wanted.filter(w => !this.built.has(w.key)).map(({ name, vs, fs, key }) => {
      const p = gl.createProgram();
      const shaders = [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]].map(([type, src]) => {
        const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s); gl.attachShader(p, s); return s; });
      gl.linkProgram(p); return [name, p, shaders, key];
    });
    for (const [name, p, shaders, key] of pending) {
      if (!gl.getProgramParameter(p, gl.LINK_STATUS))
        throw new Error(`Shader "${name}": ${shaders.map(s => gl.getShaderInfoLog(s)).join('')}${gl.getProgramInfoLog(p)}`);
      const u = {}, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
      for (let k = 0; k < n; k++) { const i = gl.getActiveUniform(p, k); u[i.name] = gl.getUniformLocation(p, i.name); }
      const b = gl.getUniformBlockIndex(p, 'Frame'); if (b !== gl.INVALID_INDEX) gl.uniformBlockBinding(p, b, 0);
      gl.useProgram(p);
      for (const [s, unit] of [['uCells', 0], ['uLights', 1], ['uMirror', 2], ['uTex', 3], ['uTex2', 4]]) if (u[s]) gl.uniform1i(u[s], unit);
      this.built.set(key, { p, u });
    }
    this.prog = Object.fromEntries(wanted.map(w => [w.name, this.built.get(w.key)]));
  }

  // ------------------------------------------------------------------ chunks
  addChunk(key, c) {
    const groups = [[], [], [], [], [], []];   // solid, small, ground, holograms, roofs, trees
    for (let k = 0; k < c.inst.length; k += 12) {
      const kind = c.inst[k + 3];
      groups[kind === TREE ? 5 : kind === ROOF ? 4 : kind === HOLO ? 3 : GROUND.has(kind) ? 2 : SMALL.has(kind) ? 1 : 0].push(k);
    }
    // Pavements first, then the markings that blend over the road.
    groups[2].sort((a, b) => c.inst[a + 3] - c.inst[b + 3]);
    const data = new Float32Array(c.inst.length); let n = 0; const start = [], count = [];
    let x0 = 1e9, z0 = 1e9, x1 = -1e9, z1 = -1e9;
    for (const g of groups) { start.push(n); count.push(g.length); for (const k of g) {
      data.set(c.inst.subarray(k, k + 12), 12 * n++);
      x0 = Math.min(x0, c.inst[k]); z0 = Math.min(z0, c.inst[k + 2]); x1 = Math.max(x1, c.inst[k] + c.inst[k + 4]); z1 = Math.max(z1, c.inst[k + 2] + c.inst[k + 6]); } }
    this.chunks.set(key, { x: c.i * D, z: c.j * D, box: this.boxVao(data), halo: this.spriteVao(0, c.lights), start, count, b: [x0, z0, x1, z1, c.maxH], blocks: c.blocks });
  }
  removeChunk(key) {
    const gl = this.gl, c = this.chunks.get(key); if (!c) return;
    for (const v of [c.box, c.halo]) { gl.deleteVertexArray(v.vao); gl.deleteBuffer(v.buf); }
    this.chunks.delete(key);
  }
  setGrid(ox, oz, cells, lights) {
    const gl = this.gl; this.gx = ox; this.gz = oz;
    gl.bindTexture(gl.TEXTURE_2D, this.cells); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 128, 128, gl.RGBA_INTEGER, gl.UNSIGNED_INT, cells);
    gl.bindTexture(gl.TEXTURE_2D, this.lights); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 1024, 32, gl.RGBA, gl.FLOAT, lights);
  }

  // ------------------------------------------------------------------ render targets
  target(w, h, { depth, levels = 1, msaa = 0 } = {}) {
    const gl = this.gl, t = { w, h, fb: gl.createFramebuffer(), tex: null, rb: [] };
    gl.bindFramebuffer(gl.FRAMEBUFFER, t.fb);
    const rb = (fmt, at) => { const r = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, r);
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, msaa, fmt, w, h); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, at, gl.RENDERBUFFER, r); t.rb.push(r); };
    if (msaa) rb(gl.RGBA16F, gl.COLOR_ATTACHMENT0);
    else {
      t.tex = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t.tex); gl.texStorage2D(gl.TEXTURE_2D, levels, gl.RGBA16F, w, h);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, levels > 1 ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
      for (const k of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, k, gl.CLAMP_TO_EDGE);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t.tex, 0);
    }
    if (depth) rb(gl.DEPTH_COMPONENT24, gl.DEPTH_ATTACHMENT);
    const st = gl.checkFramebufferStatus(gl.FRAMEBUFFER); if (st !== gl.FRAMEBUFFER_COMPLETE) throw new Error(`Render target failed: 0x${st.toString(16)}`);
    return t;
  }
  canvasSize() { const c = this.canvas, d = Math.min(devicePixelRatio || 1, this.q.dpr); return [c.clientWidth, c.clientHeight].map(v => Math.max(2, Math.round(v * d))); }
  // Whether the last drawn frame no longer fits the page or the settings.
  stale() { const [w, h] = this.canvasSize(); return this.dirty || this.canvas.width !== w || this.canvas.height !== h; }
  resize() {
    const gl = this.gl, [cw, ch] = this.canvasSize();
    if (this.canvas.width !== cw || this.canvas.height !== ch) { this.canvas.width = cw; this.canvas.height = ch; this.dirty = true; }
    if (!this.dirty) return;
    this.dirty = false;
    for (const t of this.targets ?? []) { gl.deleteFramebuffer(t.fb); gl.deleteTexture(t.tex); t.rb.forEach(r => gl.deleteRenderbuffer(r)); }
    const s = this.q.scale * this.scale, w = Math.max(64, Math.round(cw * s)), h = Math.max(64, Math.round(ch * s));
    const ok = gl.getInternalformatParameter(gl.RENDERBUFFER, gl.RGBA16F, gl.SAMPLES), msaa = Math.min(this.q.msaa, ok?.[0] ?? 0);
    const mw = Math.max(32, Math.round(w * this.q.mirror)), mh = Math.max(32, Math.round(h * this.q.mirror));
    this.mirror = this.target(mw, mh, { depth: true, levels: 1 + Math.floor(Math.log2(Math.max(mw, mh))) });
    this.hdr = this.target(w, h, { depth: !msaa }); this.ms = msaa ? this.target(w, h, { depth: true, msaa }) : null;
    this.bloom = []; for (let k = 1, a = w, b = h; k <= 6; k++) { a = Math.max(2, a >> 1); b = Math.max(2, b >> 1); this.bloom.push(this.target(a, b)); }
    this.targets = [this.mirror, this.hdr, ...this.bloom, ...(this.ms ? [this.ms] : [])];
  }

  // ------------------------------------------------------------------ frame
  // s: { cam {x,y,z,yaw,pitch,roll,fov}, time, car, traffic, fog, flash, halos, puffs, vel, drops, fade }
  render(s) {
    this.resize();
    const gl = this.gl, { cam } = s, w = this.hdr.w, h = this.hdr.h;
    const cy = Math.cos(cam.yaw), sy = Math.sin(cam.yaw), cp = Math.cos(cam.pitch), sp = Math.sin(cam.pitch);
    const f = [cy * cp, sp, sy * cp], r0 = [-sy, 0, cy], u0 = [-cy * sp, cp, -sy * sp], cr = Math.cos(cam.roll), sr = Math.sin(cam.roll);
    const r = r0.map((v, k) => v * cr + u0[k] * sr), u = u0.map((v, k) => v * cr - r0[k] * sr);
    const near = .25, far = this.q.view * 1.6, ty = Math.tan(cam.fov / 2), tx = ty * w / h, A = (far + near) / (near - far), B = 2 * far * near / (near - far);
    const vp = new Float32Array(16);
    for (let k = 0; k < 3; k++) { vp[k * 4] = r[k] / tx; vp[k * 4 + 1] = u[k] / ty; vp[k * 4 + 2] = -A * f[k]; vp[k * 4 + 3] = f[k]; }
    vp[14] = B;
    // Ray through a pixel: the inverse is only used for directions.
    const inv = new Float32Array([r[0] * tx, r[1] * tx, r[2] * tx, 0, u[0] * ty, u[1] * ty, u[2] * ty, 0, 0, 0, 0, 0, f[0], f[1], f[2], 1]);
    const axes = [r0[0], r0[2], cy, sy], m = (v, n) => ((v % n) + n) % n, car = s.car;
    const F = this.frame; F.set(vp, 0);
    const hx = Math.cos(car.h), hz = Math.sin(car.h);
    F.set([m(cam.x, 512), cam.y, m(cam.z, 512), s.time % 3600, cam.x - this.gx, cam.z - this.gz, 0, 0,
      car.x + hx * 2.2 - cam.x, .62, car.z + hz * 2.2 - cam.z, s.lights ? 1 : 0, hx, -.035, hz, s.flash, ...s.fog, .0021,
      this.q.view, 1, w, h, car.x - hx * 2.4 - cam.x, .7, car.z - hz * 2.4 - cam.z, s.lights ? .10 + .5 * car.brake : 0, hx, hz, .88, 0], 16);
    const load = (b, flip, tw, th) => { F[16 + 21] = flip; F[16 + 22] = tw; F[16 + 23] = th; gl.bindBuffer(gl.UNIFORM_BUFFER, b); gl.bufferSubData(gl.UNIFORM_BUFFER, 0, F); };
    load(this.ubo[0], 1, w, h); load(this.ubo[1], -1, this.mirror.w, this.mirror.h);
    [this.cells, this.lights].forEach((t, k) => { gl.activeTexture(gl.TEXTURE0 + k); gl.bindTexture(gl.TEXTURE_2D, t); });

    const vis = [];
    for (const c of this.chunks.values()) {
      const x = c.x - cam.x, z = c.z - cam.z, [x0, z0, x1, z1, H] = c.b, dx = Math.max(x + x0, -x - x1, 0), dz = Math.max(z + z0, -z - z1, 0), dist = Math.hypot(dx, dz);
      if (dist > this.q.view || !inView(vp, x + x0, -cam.y - H, z + z0, x + x1, H - cam.y, z + z1)) continue;
      vis.push({ c, x, z, dist });
    }
    vis.sort((a, b) => a.dist - b.dist);
    const shade = [];
    for (const t of s.traffic) {
      const x = t.x - cam.x, z = t.z - cam.z, van = t.kind === 2;
      if (x * x + z * z < 250 * 250) shade.push(x, .02, z, van ? 2.7 : 2.25, Math.cos(t.h), Math.sin(t.h), van ? 1.02 : .98, .88);
    }
    this.upload(this.shadows, new Float32Array(shade), shade.length / 8);
    this.upload(this.dynHalo, s.halos, s.haloN); this.upload(this.puffs, s.puffs, s.puffN);

    // 1. The city upside down, for the wet ground to reflect.
    gl.bindBufferBase(gl.UNIFORM_BUFFER, 0, this.ubo[1]);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.mirror.fb); gl.viewport(0, 0, this.mirror.w, this.mirror.h);
    if (this.tune.mirror) this.scene(vis, s, inv, axes, true); else gl.clear(gl.COLOR_BUFFER_BIT);
    gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, this.mirror.tex); gl.generateMipmap(gl.TEXTURE_2D);

    // 2. The scene itself.
    gl.bindBufferBase(gl.UNIFORM_BUFFER, 0, this.ubo[0]);
    const main = this.ms ?? this.hdr; gl.bindFramebuffer(gl.FRAMEBUFFER, main.fb); gl.viewport(0, 0, w, h);
    this.scene(vis, s, inv, axes, false);
    if (this.ms) { gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.ms.fb); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.hdr.fb);
      gl.blitFramebuffer(0, 0, w, h, 0, 0, w, h, gl.COLOR_BUFFER_BIT, gl.NEAREST);
      gl.invalidateFramebuffer(gl.READ_FRAMEBUFFER, [gl.COLOR_ATTACHMENT0, gl.DEPTH_ATTACHMENT]); }

    // 3. Bloom, then tone mapping to the screen.
    gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.disable(gl.BLEND); gl.bindVertexArray(this.empty);
    const tex = (unit, t) => { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, t.tex); };
    const pass = (p, src, dst, a, b, c) => { gl.bindFramebuffer(gl.FRAMEBUFFER, dst.fb); gl.viewport(0, 0, dst.w, dst.h); tex(3, src); gl.uniform4f(p.u.uP, a, b, c, 0); gl.drawArrays(gl.TRIANGLES, 0, 3); };
    let p = this.use('down'), src = this.hdr;
    this.bloom.forEach((d, k) => { pass(p, src, d, 1 / src.w, 1 / src.h, k ? 0 : 1); src = d; });
    p = this.use('up'); gl.enable(gl.BLEND); gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ZERO);
    for (let k = this.bloom.length - 1; k > 0; k--) pass(p, this.bloom[k], this.bloom[k - 1], 1 / this.bloom[k].w, 1 / this.bloom[k].h, .62);
    gl.disable(gl.BLEND);
    p = this.use('final'); gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    tex(3, this.hdr); tex(4, this.bloom[0]); gl.uniform4f(p.u.uP, 1.25, 0, 0, 0); gl.uniform4f(p.u.uQ, s.time % 3600, s.drops, w / h, s.fade); gl.drawArrays(gl.TRIANGLES, 0, 3);
  }

  use(n) { const p = this.prog[n]; this.gl.useProgram(p.p); return p; }
  upload(v, data, n) { const gl = this.gl; v.n = n; if (!n) return; gl.bindBuffer(gl.ARRAY_BUFFER, v.buf); gl.bufferData(gl.ARRAY_BUFFER, data.subarray(0, n * 8), gl.DYNAMIC_DRAW); }
  boxes(p, { c, x, z }, g, n = 1) {
    const gl = this.gl; let count = 0; for (let k = g; k < g + n; k++) count += c.count[k]; if (!count) return;
    gl.bindVertexArray(c.box.vao); gl.uniform3f(p.u.uOff, x, 0, z);
    gl.bindBuffer(gl.ARRAY_BUFFER, c.box.buf); for (let k = 0; k < 3; k++) gl.vertexAttribPointer(2 + k, 4, gl.FLOAT, false, INST, c.start[g] * INST + k * 16);
    gl.drawArraysInstanced(gl.TRIANGLES, ...(g === 4 || this.tune.full ? FULL : HALF), count);
  }

  scene(vis, s, inv, axes, mirror) {
    const gl = this.gl, { cam, car } = s;
    gl.enable(gl.DEPTH_TEST); gl.depthMask(true); gl.depthFunc(gl.LEQUAL); gl.disable(gl.BLEND); gl.enable(gl.CULL_FACE);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.frontFace(mirror ? gl.CW : gl.CCW);

    let p = this.use('car');                                  // vehicles first: they cover a lot of road
    const part = (name, model) => { const m = this.models[name]; gl.bindVertexArray(m.vao); gl.uniformMatrix4fv(p.u.uModel, false, model); gl.drawArrays(gl.TRIANGLES, 0, m.n); };
    if (s.showCar) {
      gl.uniform3f(p.u.uColor, .16, .17, .20); gl.uniform4f(p.u.uState, car.brake, 0, 0, s.lights ? 1 : 0);
      const base = mul(place(car.x - cam.x, car.y, car.z - cam.z, car.h), tilt(car.roll, car.pitch)); part('player', base);
      for (const [x, side] of WHEELS) {
        const a = (x > 0 ? car.steer : 0) + (side < 0 ? Math.PI : 0);
        part('wheel', mul(place(car.x - cam.x, car.y, car.z - cam.z, car.h), mul(place(x, .34, side * .87, a), spinZ(-car.spin * side))));
      }
    }
    for (const t of s.traffic) {
      const x = t.x - cam.x, z = t.z - cam.z, d = Math.hypot(x, z); if (d > this.q.view * .8 || (mirror && d > 220) || x * axes[2] + z * axes[3] < -8) continue;
      gl.uniform3fv(p.u.uColor, t.color); gl.uniform4f(p.u.uState, t.brake, t.signal < 0 || t.knocked, t.signal > 0 || t.knocked, 1);
      part(t.kind === 2 ? 'van' : 'car', place(x, 0, z, t.h));
    }

    p = this.use('box');
    for (const v of vis) { this.boxes(p, v, 0, v.dist < (mirror ? 160 : 380) ? 2 : 1); this.boxes(p, v, 4); }
    p = this.use('tree'); for (const v of vis) this.boxes(p, v, 5);

    if (!mirror) {
      p = this.use('ground'); gl.uniform4fv(p.u.uAxes, axes);
      for (const v of vis) { const c = v.c; if (v.dist < 600) this.slabs(p, v); }
      gl.bindVertexArray(this.plane.vao); gl.bindBuffer(gl.ARRAY_BUFFER, this.plane.buf);
      const R = this.q.view; gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-R, -1, -R, 20, 2 * R, 1, 2 * R, 0, 0, 0, 0, 0]), gl.DYNAMIC_DRAW);
      gl.uniform3f(p.u.uOff, 0, 0, 0); gl.drawArraysInstanced(gl.TRIANGLES, ...HALF, 1);
      // Road paint blends over the asphalt.
      gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false); gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(-2, -8);
      p = this.use('paint'); gl.uniform4fv(p.u.uAxes, axes); for (const v of vis) if (v.dist < 260) this.marks(p, v);
      if (this.shadows.n) { this.use('shadow'); gl.disable(gl.CULL_FACE); gl.bindVertexArray(this.shadows.vao); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.shadows.n); gl.enable(gl.CULL_FACE); }
      gl.disable(gl.POLYGON_OFFSET_FILL); gl.disable(gl.BLEND); gl.depthMask(true);
    }

    p = this.use('sky'); gl.uniformMatrix4fv(p.u.uInv, false, inv); gl.bindVertexArray(this.empty); gl.disable(gl.CULL_FACE); gl.drawArrays(gl.TRIANGLES, 0, 3);

    // Everything that glows is added on top.
    gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE); gl.depthMask(false);
    p = this.use('holo'); gl.enable(gl.CULL_FACE); for (const v of vis) if (v.dist < 500) this.boxes(p, v, 3); gl.disable(gl.CULL_FACE);
    p = this.use('halo'); gl.uniform4fv(p.u.uAxes, axes);
    for (const { c, x, z, dist } of vis) if (dist < (mirror ? 200 : 450) && c.halo.n) { gl.uniform3f(p.u.uOff, x, 0, z); gl.bindVertexArray(c.halo.vao); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, c.halo.n); }
    if (this.dynHalo.n) { gl.uniform3f(p.u.uOff, 0, 0, 0); gl.bindVertexArray(this.dynHalo.vao); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.dynHalo.n); }
    if (!mirror) {
      if (this.puffs.n) { gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA); p = this.use('puff'); gl.uniform4fv(p.u.uAxes, axes); gl.bindVertexArray(this.puffs.vao); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.puffs.n); gl.blendFunc(gl.ONE, gl.ONE); }
      const m = (v, n) => ((v % n) + n) % n; gl.bindVertexArray(this.empty);
      p = this.use('splash'); gl.uniform4fv(p.u.uAxes, axes); gl.uniform3f(p.u.uRain, m(cam.x, 36), 0, m(cam.z, 36)); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.q.splash);
      p = this.use('rain'); gl.uniform3f(p.u.uRain, m(cam.x, 40), m(cam.y, 20), m(cam.z, 40)); gl.uniform3f(p.u.uVel, ...s.vel); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.q.rain);
    }
    gl.disable(gl.BLEND); gl.depthMask(true);
  }
  // The ground group holds pavements (kind 5) followed by markings (7, 8).
  slabs(p, v) { const n = v.c.blocks.length / 5; this.part(p, v, 0, n); }
  marks(p, v) { const n = v.c.blocks.length / 5; this.part(p, v, n, v.c.count[2] - n); }
  part(p, { c, x, z }, from, n) {
    if (n <= 0) return; const gl = this.gl, at = (c.start[2] + from) * INST;
    gl.bindVertexArray(c.box.vao); gl.uniform3f(p.u.uOff, x, 0, z); gl.bindBuffer(gl.ARRAY_BUFFER, c.box.buf);
    for (let k = 0; k < 3; k++) gl.vertexAttribPointer(2 + k, 4, gl.FLOAT, false, INST, at + k * 16);
    gl.drawArraysInstanced(gl.TRIANGLES, ...(this.tune.full ? FULL : HALF), n);
  }
}

// ------------------------------------------------------------------ small maths
// Column-major. Heading h turns +x towards +z.
function place(x, y, z, h) { const c = Math.cos(h), s = Math.sin(h); return new Float32Array([c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, x, y, z, 1]); }
function spinZ(a) { const c = Math.cos(a), s = Math.sin(a); return new Float32Array([c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]); }
function tilt(roll, pitch) { const c = Math.cos(roll), s = Math.sin(roll); return mul(spinZ(pitch), new Float32Array([1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1])); }
function mul(a, b) { const o = new Float32Array(16); for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3]; return o; }
// The box spans from -H to H so that the mirrored city is covered too.
function inView(m, x0, y0, z0, x1, y1, z1) {
  for (let k = 0; k < 5; k++) {
    const ax = k >> 1, s = k & 1 ? -1 : 1, a = m[3] + s * m[ax], b = m[7] + s * m[4 + ax], c = m[11] + s * m[8 + ax], d = m[15] + s * m[12 + ax];
    if (a * (a > 0 ? x1 : x0) + b * (b > 0 ? y1 : y0) + c * (c > 0 ? z1 : z0) + d < 0) return false;
  }
  return true;
}
function cube() {
  const v = [], face = (ax, s, len) => {
    const u = (ax + 1) % 3, w = (ax + 2) % 3, q = [[0, 0], [1, 0], [1, 1], [0, 0], [1, 1], [0, 1]];
    for (const [a, b] of s ? q : q.map(([a, b]) => [b, a])) { const p = [0, 0, 0], n = [0, 0, 0]; p[ax] = s; p[u] = a; p[w] = b; n[ax] = s ? len : -len; v.push(...p, ...n); }
  };
  for (let ax = 0; ax < 3; ax++) face(ax, 1, 2);        // HALF: a normal of length 2 tells the shader to turn the face
  for (let ax = 0; ax < 3; ax++) for (const s of [0, 1]) face(ax, s, 1);
  return new Float32Array(v);
}
