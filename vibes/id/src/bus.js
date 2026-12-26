// How the bus drives. It lives in road coordinates: distance along the road,
// offset from the centre, and angles relative to the road. That keeps the bus on
// the road by design, and makes loops no different from any other piece.
//
// Angles are positive to the left, like headings. Offsets are positive to the right.

import { clamp, smootherstep } from './math.js';
import { ROAD_HALF_WIDTH, STEP } from './track.js';

export const CRUISE_SPEED = 25; // m/s
export const NITRO_SPEED = 38;
const DRIFT_SPEED = 23.5;
const SHOULDER_SPEED = 12.5;

const ENGINE = 7, NITRO_ENGINE = 18, BRAKES = 16, SLOWING = 9; // m/s²
const MOMENTUM = 16; // how firmly the bus is kept at the road's minimum speed

const TURN_RATE = 0.85, DRIFT_TURN_RATE = 1.45; // rad/s
const MAX_YAW = 0.5, MAX_DRIFT_YAW = 0.95; // relative to the road, so it can't turn back
// At the faster speed settings the game's clock runs faster, but the player's hands
// don't. These powers of the clock rate tame the steering to make up for it.
const TAME_TURN = 1, TAME_YAW = 0.8;
// Slides need more room, or they wouldn't get round the bends.
const TAME_DRIFT_TURN = 0.5, TAME_DRIFT_YAW = 0.25;
const GRIP = 5, DRIFT_GRIP = 1.3; // how fast the motion follows the nose, 1/s

const DRIFT_CHARGE = 0.32; // nitro per second at a full slide
const JUMP_CHARGE = 0.35;
const NITRO_USE = 0.3; // per second
const NITRO_BURST = 0.8; // seconds that even a short tap lasts
const STRAIGHT = 0.28; // rad: a landing closer than this to the road's direction is straight

// At cruising speed this makes the bus fly along the middle of the gap exactly.
const GRAVITY = 11.1;
const HOP = 2.5; // m/s upwards at the lip

const EDGE_MARGIN = 1.5; // from the bus's centre to the outer edge of the shoulder
const STOP_BEFORE_END = 25;

/** help: 0 to 1, how much of the bend the bus takes by itself. */
export function createBus(track, { start = 12, help = 0.75, manual = false } = {}) {
  const bus = {
    s: start, across: 0, height: 0,
    speed: 0,
    yaw: 0, // where the nose points
    course: 0, // where the bus actually moves
    steer: 0, climb: 0,
    nitro: 0,
    airborne: false, drifting: false, burning: false, finished: false,
    shoulder: 0, // 0 on the road, 1 fully on the shoulder
    distance: 0,
    // How the body sits on its springs; only for show.
    roll: 0, pitch: 0, heave: 0,
  };
  let grip = GRIP, burst = 0;
  let rollRate = 0, pitchRate = 0, heaveRate = 0;

  /**
   * input: { steer: -1 to 1, left is positive; drift, nitro, brake, throttle }
   * rate: how much faster than real time the game's clock runs.
   * Returns what happened: { type: 'jump' | 'land' | 'finish' | 'full', ... }
   */
  function step(input, dt, rate = 1) {
    const events = [];
    const i = clamp(Math.floor(bus.s / STEP), 0, track.count - 2);
    const bend = track.curvature[i];
    const inLoop = track.pieceAt(bus.s).type === 'loop';
    const braking = input.brake && !bus.finished;

    bus.steer += clamp((bus.finished ? 0 : input.steer) - bus.steer, (-6 * dt) / rate, (6 * dt) / rate);
    const steering = Math.abs(bus.steer) > 0.1;
    const slip = bus.yaw - bus.course;
    bus.drifting = !!input.drift && !bus.finished && !bus.airborne && !inLoop && bus.speed > 8
      && (Math.abs(bus.steer) > 0.25 || Math.abs(slip) > 0.15);
    bus.shoulder = bus.airborne ? 0 : smootherstep((Math.abs(bus.across) + 0.9 - ROAD_HALF_WIDTH) / 1.5);

    // Nitro.
    if (input.nitro && bus.nitro > 0.02 && !bus.finished) burst = Math.max(burst, bus.burning ? dt * 2 : NITRO_BURST);
    bus.burning = burst > 0 && bus.nitro > 0;
    burst = bus.burning ? burst - dt : 0;
    if (bus.burning) bus.nitro = Math.max(0, bus.nitro - NITRO_USE * dt);
    const charge = (amount) => {
      const before = bus.nitro;
      bus.nitro = Math.min(1, before + amount);
      if (before < 1 && bus.nitro === 1) events.push({ type: 'full' });
    };
    // Scraping along the edge doesn't count.
    if (bus.drifting) charge(DRIFT_CHARGE * (1 - bus.shoulder) * clamp((Math.abs(slip) - 0.12) / 0.33, 0, 1) * dt);

    // Speed.
    const oldSpeed = bus.speed;
    if (!bus.airborne) {
      let wanted = manual && !input.throttle && !bus.burning ? 0 : CRUISE_SPEED;
      if (bus.drifting) wanted = Math.min(wanted, DRIFT_SPEED);
      if (bus.burning) wanted = NITRO_SPEED;
      wanted += (SHOULDER_SPEED - wanted) * bus.shoulder * (wanted > SHOULDER_SPEED);
      if (braking) wanted = 0;
      const slowing = braking ? BRAKES : SLOWING;
      bus.speed += clamp(wanted - bus.speed, -slowing * dt, (bus.burning ? NITRO_ENGINE : ENGINE) * dt);
      const least = track.minSpeed[i];
      if (bus.speed < least) bus.speed = Math.min(least, Math.max(bus.speed, oldSpeed) + MOMENTUM * dt);
    }
    if (bus.finished) {
      const left = Math.max(0, track.length - STOP_BEFORE_END - bus.s);
      bus.speed = Math.min(bus.speed, Math.sqrt(2 * 9 * left));
    }

    // Turning. The road's own turning is taken off, because angles are relative to it.
    const along = (bus.speed * Math.cos(bus.course)) / (1 + bend * bus.across);
    const roadTurn = bend * along;
    const follow = inLoop || bus.finished ? 1 : help;
    const maxYaw = bus.drifting ? MAX_DRIFT_YAW / rate ** TAME_DRIFT_YAW : MAX_YAW / rate ** TAME_YAW;
    const turnRate = bus.drifting ? DRIFT_TURN_RATE / rate ** TAME_DRIFT_TURN : TURN_RATE / rate ** TAME_TURN;
    const room = clamp(1 - (Math.sign(bus.steer) * bus.yaw) / maxYaw, 0, 1.3);
    const turn = bus.steer * turnRate * room * Math.min(1, bus.speed / 12) * (bus.airborne ? 0.7 : 1);
    // A gentle pull back towards the middle, stronger near the edge.
    let aim = Math.sign(bus.across) * 0.32 * clamp((Math.abs(bus.across) - 3.5) / 4, 0, 1);
    let pull = 1.6 * (0.4 + 0.6 * help);
    if (inLoop || bus.finished) {
      aim = clamp(bus.across * 0.08, -0.3, 0.3);
      pull = 2.5;
    } else if (bus.airborne) {
      pull = 0.4;
    } else if (bus.drifting) {
      pull *= 0.25;
    } else if (steering) {
      pull *= 0.35;
    }
    pull *= Math.min(1, bus.speed / 5);
    bus.yaw += (turn + (follow - 1) * roadTurn + pull * (aim - bus.yaw)) * dt;

    grip += ((bus.drifting ? DRIFT_GRIP : GRIP) - grip) * Math.min(1, 5 * dt);
    const swing = bus.airborne ? 0 : grip * (bus.yaw - bus.course);
    bus.course += (swing - roadTurn) * dt;

    // Moving.
    bus.s = Math.min(bus.s + along * dt, track.length);
    bus.across -= bus.speed * Math.sin(bus.course) * dt;
    bus.distance += bus.speed * dt;
    const limit = ROAD_HALF_WIDTH + track.shoulder[i] - EDGE_MARGIN;
    if (Math.abs(bus.across) > limit) {
      const side = Math.sign(bus.across);
      bus.across = side * limit;
      // Slide along the edge instead of pushing against it.
      if (bus.course * side < 0) bus.course = 0;
      if (bus.yaw * side < 0) bus.yaw -= bus.yaw * Math.min(1, 6 * dt);
    }

    // Jumping. Height is measured from the road, or from its imaginary line over a gap.
    if (!bus.airborne && !track.solid[i]) {
      bus.airborne = true;
      bus.climb = HOP;
      events.push({ type: 'jump' });
    }
    if (bus.airborne) {
      const roadCurve = (track.forwards[i * 3 + 4] - track.forwards[i * 3 + 1]) / STEP;
      bus.climb -= (GRAVITY + roadCurve * along * along) * dt;
      bus.height += bus.climb * dt;
      if (bus.height <= 0) {
        if (track.solid[i]) {
          const straight = Math.abs(bus.yaw) < STRAIGHT;
          events.push({ type: 'land', straight, impact: -bus.climb });
          heaveRate += clamp(bus.climb, -9, 0) * 0.35;
          bus.airborne = false;
          if (straight) charge(JUMP_CHARGE);
        }
        // Too slow to cross the gap by itself, so carry it.
        bus.height = 0;
        bus.climb = 0;
      }
    }

    if (!bus.finished && bus.s >= track.finish) {
      bus.finished = true;
      events.push({ type: 'finish' });
    }

    // Body on springs: leans out of bends, lifts its nose when accelerating.
    const sideways = bus.speed * swing, push = (bus.speed - oldSpeed) / dt;
    rollRate += ((-0.0075 * clamp(sideways, -20, 20) - bus.roll) * 70 - rollRate * 9) * dt;
    pitchRate += ((0.0035 * clamp(push, -20, 20) + (bus.airborne ? 0.012 * bus.climb : 0) - bus.pitch) * 60 - pitchRate * 9) * dt;
    const rumble = bus.shoulder * Math.min(1, bus.speed / 10) * Math.sin(bus.distance * 5.3) * 6;
    heaveRate += (-bus.heave * 140 - heaveRate * 11 + rumble) * dt;
    bus.roll += rollRate * dt;
    bus.pitch += pitchRate * dt;
    bus.heave = clamp(bus.heave + heaveRate * dt, -0.25, 0.3);
    return events;
  }

  return { bus, step };
}
