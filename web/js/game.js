// The game's rules live in src/game.c, shared with the native version. This is their JavaScript
// side: it passes the controls in and the state out. Members are in the order of game.h.
const CAM = ['x', 'y', 'z', 'yaw', 'pitch', 'roll', 'fov'];
const CAR = ['x', 'z', 'y', 'h', 'vx', 'vz', 'speed', 'steer', 'roll', 'pitch', 'spin', 'slip', 'wet', 'impact', 'brake', 'gas'];

export class Game {
  cam = {}; car = {}; traffic = []; fog = [0, 0, 0]; wind = [0, 0, 0]; walls = [{}, {}];
  constructor(x) {
    this.x = x; x.game_shuffle(Math.random() * 2 ** 32);
    const numbers = this.read(); if (numbers !== x.game_size()) throw new Error('game.js and game.h differ: reload the page to get matching files.');
  }
  zoneName() { const a = new Uint8Array(this.x.memory.buffer, this.x.game_zone_name(), 20); return new TextDecoder().decode(a.slice(0, a.indexOf(0))); }
  doubles(ptr, n) { return new Float64Array(this.x.memory.buffer, ptr, n); }
  read() {
    const a = this.doubles(this.x.game_state(), this.x.game_size()); let k = 0;
    const into = (o, names) => { for (const n of names) o[n] = a[k++]; };
    into(this, ['time']); into(this.cam, CAM); into(this.car, CAR); into(this.fog, [0, 1, 2]);
    into(this, ['flash', 'fade', 'drops', 'showCar', 'flying', 'mode']); into(this.wind, [0, 1, 2]); for (const w of this.walls) into(w, ['near', 'dist']);
    into(this, ['zone', 'crash', 'thunder', 'vehicles', 'haloN', 'puffN']);
    const v = this.doubles(this.x.game_vehicles(), this.vehicles * 10); this.traffic.length = this.vehicles;
    for (let i = 0, o = 0; i < this.vehicles; i++, o += 10) this.traffic[i] = { x: v[o], z: v[o + 1], h: v[o + 2], brake: v[o + 3], kind: v[o + 4], knocked: v[o + 5], signal: v[o + 6], color: [v[o + 7], v[o + 8], v[o + 9]] };
    this.halos = new Float32Array(this.x.memory.buffer, this.x.game_halos(), 1200 * 8); this.puffs = new Float32Array(this.x.memory.buffer, this.x.game_puffs(), 500 * 8);
    return k;
  }
  // ctl: gas, brake, steer, hand. look: angles x, y and idle seconds, which the camera recentres.
  // flight: ahead, side, up, fast.
  step(dt, ctl, look, flight = [0, 0, 0, 0]) {
    const c = this.doubles(this.x.game_controls(), 11);
    c.set([ctl.gas, ctl.brake, ctl.steer, ctl.hand, look.x, look.y, look.idle, ...flight]);
    this.x.game_step(dt); [look.x, look.y, look.idle] = c.subarray(4, 7); this.read();
  }
  go(px, pz, fresh) { this.x.game_go(px, pz, fresh); this.read(); }
  camera(mode) { this.x.game_camera(mode); this.read(); }
  fly(f) { if (f) this.x.game_fly(f.x, f.y, f.z, f.yaw, f.pitch); else this.x.game_land(); this.read(); }
}
