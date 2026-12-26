import assert from 'node:assert/strict';
import { test } from 'node:test';
import { tiltToSteer, upFromOrientation } from '../src/tilt.js';
import { padToSteer } from '../src/touch.js';

const steer = (beta, gamma, screenAngle) => tiltToSteer(upFromOrientation(beta, gamma), screenAngle);

test('a level device goes straight, however far it leans back', () => {
  for (const lean of [0, 20, 45, 90]) {
    assert.equal(Math.abs(steer(lean, 0, 0)), 0);
    // In landscape, leaning back is a turn around the device's long side.
    assert.equal(Math.abs(steer(0, -lean, 90)), 0);
    assert.equal(Math.abs(steer(0, lean, 270)), 0);
  }
});

test('lowering the right side steers right, whichever way the device is held', () => {
  // Portrait: gamma > 0 is right side down.
  assert.ok(steer(0, 15, 0) < -0.3);
  assert.ok(steer(0, -15, 0) > 0.3);
  // Landscape with the top of the device on the left: right side down is top up, beta > 0.
  assert.ok(steer(15, -40, 90) < -0.3);
  assert.ok(steer(-15, -40, 90) > 0.3);
  // The other landscape.
  assert.ok(steer(15, 40, 270) > 0.3);
  assert.ok(steer(-15, 40, 270) < -0.3);
});

test('tilting is limited, and the accelerometer alone gives the same direction', () => {
  assert.equal(steer(0, 60, 0), -1);
  assert.equal(steer(0, -60, 0), 1);
  // Right side down: gravity's reaction points to the left of the device.
  assert.ok(tiltToSteer([-0.3, 0], 0) < 0);
});

test('the steering pad is gentle near its middle and full well before its ends', () => {
  assert.equal(Math.abs(padToSteer(0.05)), 0);
  assert.equal(padToSteer(-0.6), 1);
  assert.equal(padToSteer(0.6), -1);
  assert.ok(padToSteer(-0.25) > 0.2 && padToSteer(-0.25) < 0.7);
});
