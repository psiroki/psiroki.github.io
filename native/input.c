/**
 * @file
 * Keyboard, mouse and controllers, see input.h. The steering feels as in web/js/input.js.
 */
#include <math.h>
#include <string.h>
#include "app.h"
#include "input.h"

static uint8_t key[SDL_NUM_SCANCODES], button[SDL_CONTROLLER_BUTTON_MAX];
/** -1 to 1, with a dead zone for the sticks. */
static double axis[SDL_CONTROLLER_AXIS_MAX];
static SDL_GameController *pad;
static int queue[32], n_queue, in_menu, is_pad;
/** A or B was down when the menu closed: that press was for the menu, not for the handbrake or gas. */
static int ignore_a, ignore_b;
/** Select was pressed while driving, and nothing else with it. */
static int select_alone;
static double eased, repeat;
static int held;

static double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static void ask(int action) { if (action && n_queue < 32) queue[n_queue++] = action; }
int input_next(void) { if (!n_queue) return ACT_NONE; int a = queue[0]; memmove(queue, queue + 1, --n_queue * sizeof *queue); return a; }
int input_is_pad(void) { return is_pad; }

/** Lets go of everything, as releases may never arrive. */
static void release(void) { memset(key, 0, sizeof key); memset(button, 0, sizeof button); memset(axis, 0, sizeof axis); select_alone = 0; }
void input_menu(int open) {
  // Buttons that are still down stay so, or Select + X would fail right after opening the menu.
  ignore_a = !open && button[SDL_CONTROLLER_BUTTON_A]; ignore_b = !open && button[SDL_CONTROLLER_BUTTON_B];
  in_menu = open; select_alone = 0; held = ACT_NONE; memset(key, 0, sizeof key);
}

static void key_down(const SDL_KeyboardEvent *e) {
  int k = e->keysym.scancode; is_pad = 0;
  if (in_menu) {
    switch (k) {
      case SDL_SCANCODE_UP: ask(NAV_UP); break;
      case SDL_SCANCODE_DOWN: ask(NAV_DOWN); break;
      case SDL_SCANCODE_LEFT: ask(NAV_LEFT); break;
      case SDL_SCANCODE_RIGHT: ask(NAV_RIGHT); break;
      case SDL_SCANCODE_RETURN: case SDL_SCANCODE_SPACE: if (!e->repeat) ask(NAV_SELECT); break;
      case SDL_SCANCODE_ESCAPE: if (!e->repeat) ask(NAV_BACK); break;
      case SDL_SCANCODE_P: case SDL_SCANCODE_H: if (!e->repeat) ask(NAV_RESUME); break;
      case SDL_SCANCODE_W: if (!e->repeat) { ask(NAV_RESUME); key[k] = 1; } break;
      default: break;
    }
    return;
  }
  if (e->repeat) return;
  key[k] = 1;
  switch (k) {
    case SDL_SCANCODE_C: ask(ACT_CAMERA); break;
    case SDL_SCANCODE_R: ask(ACT_RESET); break;
    case SDL_SCANCODE_T: ask(ACT_FAR); break;
    case SDL_SCANCODE_L: ask(ACT_LIGHTS); break;
    case SDL_SCANCODE_F: ask(ACT_FLY); break;
    case SDL_SCANCODE_M: ask(ACT_SOUND); break;
    case SDL_SCANCODE_P: case SDL_SCANCODE_H: case SDL_SCANCODE_ESCAPE: ask(ACT_PAUSE); break;
    default: break;
  }
}

static void button_down(int b) {
  is_pad = 1; button[b] = 1;
  if (b == SDL_CONTROLLER_BUTTON_GUIDE || (b == SDL_CONTROLLER_BUTTON_X && button[SDL_CONTROLLER_BUTTON_BACK])) { quit = 1; return; }
  if (b != SDL_CONTROLLER_BUTTON_BACK) select_alone = 0;
  if (in_menu) switch (b) {
    case SDL_CONTROLLER_BUTTON_A: ask(NAV_SELECT); break;
    case SDL_CONTROLLER_BUTTON_B: ask(NAV_BACK); break;
    case SDL_CONTROLLER_BUTTON_START: ask(NAV_RESUME); break;
    default: break;                 // directions are handled by input_poll()
  } else switch (b) {
    case SDL_CONTROLLER_BUTTON_START: ask(ACT_PAUSE); break;
    case SDL_CONTROLLER_BUTTON_X: ask(ACT_LIGHTS); break;
    case SDL_CONTROLLER_BUTTON_Y: ask(ACT_CAMERA); break;
    case SDL_CONTROLLER_BUTTON_BACK: select_alone = 1; break;
    default: break;
  }
}
static void button_up(int b) {
  button[b] = 0;
  if (b == SDL_CONTROLLER_BUTTON_A) ignore_a = 0;
  if (b == SDL_CONTROLLER_BUTTON_B) ignore_b = 0;
  // Select acts on release, because Select + X means something else.
  if (b == SDL_CONTROLLER_BUTTON_BACK && select_alone) { select_alone = 0; if (!in_menu) ask(ACT_RESET); }
}

static double look_x, look_y;
void input_event(const SDL_Event *e) {
  switch (e->type) {
    case SDL_KEYDOWN: key_down(&e->key); break;
    case SDL_KEYUP: key[e->key.keysym.scancode] = 0; break;
    case SDL_MOUSEMOTION: if (e->motion.state & SDL_BUTTON_LMASK) { look_x += e->motion.xrel * .005; look_y += e->motion.yrel * .004; } break;
    case SDL_CONTROLLERBUTTONDOWN: button_down(e->cbutton.button); break;
    case SDL_CONTROLLERBUTTONUP: button_up(e->cbutton.button); break;
    case SDL_CONTROLLERAXISMOTION: {
      int a = e->caxis.axis; double v = e->caxis.value / 32767., dead = a == SDL_CONTROLLER_AXIS_TRIGGERLEFT || a == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? .02 : .12;
      axis[a] = fabs(v) < dead ? 0 : clamp((v - copysign(dead, v)) / (1 - dead), -1, 1);
      if (fabs(v) > .3) is_pad = 1;
      break; }
    case SDL_CONTROLLERDEVICEADDED: {
      SDL_GameController *c = SDL_GameControllerOpen(e->cdevice.which); if (!c) break;
      if (!pad) { pad = c; is_pad = 1; }
      char *m = SDL_GameControllerMapping(c); say("  controller: %s\n  mapping: %s\n", SDL_GameControllerName(c), m ? m : "none"); SDL_free(m);
      break; }
    case SDL_CONTROLLERDEVICEREMOVED:
      if (!pad || SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) != e->cdevice.which) break;
      SDL_GameControllerClose(pad); pad = NULL; release(); if (!in_menu) ask(ACT_PAUSE);
      break;
    case SDL_WINDOWEVENT: if (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) { release(); if (!in_menu) ask(ACT_PAUSE); } break;
  }
}

void input_poll(double dt) {
  if (!in_menu) return;
  double x = axis[SDL_CONTROLLER_AXIS_LEFTX], y = axis[SDL_CONTROLLER_AXIS_LEFTY];
  int dir = button[SDL_CONTROLLER_BUTTON_DPAD_UP] || y < -.5 ? NAV_UP : button[SDL_CONTROLLER_BUTTON_DPAD_DOWN] || y > .5 ? NAV_DOWN
    : button[SDL_CONTROLLER_BUTTON_DPAD_LEFT] || x < -.5 ? NAV_LEFT : button[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] || x > .5 ? NAV_RIGHT : ACT_NONE;
  if (dir != held) { held = dir; repeat = .4; ask(dir); }
  else if (dir && (repeat -= dt) <= 0) { repeat = .13; ask(dir); }
}

/** 1 if either key is down. */
static int is(int a, int b) { return key[a] || key[b]; }
void input_read(double dt, double speed, int flying, Controls *out) {
  // Arrows fly the camera and don't drive the car meanwhile.
  int arrows = !flying, pad_steer = button[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] - button[SDL_CONTROLLER_BUTTON_DPAD_LEFT];
  double want = clamp((key[SDL_SCANCODE_D] || (arrows && key[SDL_SCANCODE_RIGHT])) - (key[SDL_SCANCODE_A] || (arrows && key[SDL_SCANCODE_LEFT])) + pad_steer, -1, 1);
  // Keys and the D-pad are on or off, so ease them: gently when fast, quicker back to the centre.
  double rate = want == 0 ? 5.5 : want * eased < 0 || eased == 0 ? 7 : 3.4 / (1 + fabs(speed) / 45);
  eased += clamp(want - eased, -rate * dt, rate * dt);
  double stick = axis[SDL_CONTROLLER_AXIS_LEFTX], rx = axis[SDL_CONTROLLER_AXIS_RIGHTX], ry = axis[SDL_CONTROLLER_AXIS_RIGHTY];
  out->steer = stick ? copysign(pow(fabs(stick), 1.5), stick) : eased;
  // The shoulder buttons double the triggers, which are hard to reach on small handhelds.
  int gas = is(SDL_SCANCODE_W, arrows ? SDL_SCANCODE_UP : SDL_SCANCODE_W) || button[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] || (button[SDL_CONTROLLER_BUTTON_B] && !ignore_b);
  int brake = is(SDL_SCANCODE_S, arrows ? SDL_SCANCODE_DOWN : SDL_SCANCODE_S) || button[SDL_CONTROLLER_BUTTON_LEFTSHOULDER];
  out->gas = fmax(gas, axis[SDL_CONTROLLER_AXIS_TRIGGERRIGHT]);
  out->brake = fmax(brake, axis[SDL_CONTROLLER_AXIS_TRIGGERLEFT]);
  out->hand = key[SDL_SCANCODE_SPACE] || (button[SDL_CONTROLLER_BUTTON_A] && !ignore_a);
  look_x += rx * 2.5 * dt; look_y += ry * 1.5 * dt;
  if (look_x || look_y) { out->look_x += look_x; out->look_y = clamp(out->look_y + look_y, -1.2, 1.2); out->look_idle = 0; look_x = look_y = 0; }
  out->fly_ahead = key[SDL_SCANCODE_UP] - key[SDL_SCANCODE_DOWN]; out->fly_side = key[SDL_SCANCODE_RIGHT] - key[SDL_SCANCODE_LEFT];
  out->fly_up = key[SDL_SCANCODE_E] - key[SDL_SCANCODE_Q]; out->fly_fast = key[SDL_SCANCODE_LSHIFT];
}

void input_rumble(double strength, int ms) {
  if (!pad || !is_pad) return;
  Uint16 v = clamp(strength, 0, 1) * 65535; SDL_GameControllerRumble(pad, v, v * .6, ms);
}
