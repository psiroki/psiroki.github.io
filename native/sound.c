/**
 * @file
 * The sound, see sound.h. Filters, gains and the compressor work as the Web Audio API defines
 * them, so that the numbers from web/js/audio.js can be used as they are.
 */
#include <math.h>
#include <string.h>
#include <SDL.h>
#include "app.h"
#include "sound.h"

/** Settings change between steps of this many samples; gains glide within them. */
#define STEP 32
#define TAU 6.2831853f

static int rate = 48000;
static SDL_AudioDeviceID device;
/** Seconds the thread has spent working, and seconds of sound it made meanwhile. */
static double busy, made;
/** The buffer, in samples: small where that works, or else large enough for the stalls of 50 to 90 ms on the TrimUI Brick. */
#define BUFFER_SMALL 1024
#define BUFFER_LARGE 4096
static int buffer = BUFFER_SMALL;
/** When the thread was last asked for sound, and the longest it has gone unasked since the last look. */
static double asked, gap;
static int dropouts, all_dropouts;

// ---------------------------------------------------------------- values that glide to a target
enum { PITCH, ENGINE_CUT, ENGINE, RASP, ROAD, ROAD_FREQ, TYRE, TYRE_FREQ, ECHO_L, ECHO_R, DELAY_L, DELAY_R, VOLUME, GLIDES };
/** How many seconds each takes to get 63% of the way. */
static const float SLOWNESS[GLIDES] = {.05f, .06f, .06f, .06f, .1f, .1f, .05f, .1f, .05f, .05f, .12f, .12f, .1f};
static float value[GLIDES], target[GLIDES], before[GLIDES];
static int started;

// ---------------------------------------------------------------- filters
typedef enum { LOWPASS, HIGHPASS, BANDPASS } Kind;
/** A second-order filter and its memory, for the left and right channel. */
typedef struct { float b0, b1, b2, a1, a2, z[2][2]; } Filter;
/** Sets the frequency. q is in decibels for LOWPASS and HIGHPASS, as in Web Audio. */
static void tune(Filter *f, Kind kind, float freq, float q) {
  float w = TAU * fminf(freq, rate * .49f) / rate, c = cosf(w), a = sinf(w) / 2 / (kind == BANDPASS ? q : powf(10, q / 20)), n = 1 / (1 + a);
  if (kind == BANDPASS) { f->b0 = a * n; f->b1 = 0; f->b2 = -a * n; }
  else { float s = kind == LOWPASS ? 1 - c : 1 + c; f->b0 = f->b2 = s / 2 * n; f->b1 = (kind == LOWPASS ? s : -s) * n; }
  f->a1 = -2 * c * n; f->a2 = (1 - a) * n;
}
static inline float filter(Filter *f, int channel, float x) {
  float *z = f->z[channel], y = f->b0 * x + z[0];
  z[0] = f->b1 * x - f->a1 * y + z[1]; z[1] = f->b2 * x - f->a2 * y;
  return y;
}

// ---------------------------------------------------------------- sources
/** Filtered white noise, different on the left and right. */
typedef struct { uint32_t seed; Filter f; } Noise;
/** One sample of white noise for both channels, from -1 to 1. */
static inline void white(uint32_t *seed, float *l, float *r) {
  uint32_t s = *seed; s ^= s << 13; s ^= s >> 17; s ^= s << 5; *seed = s;
  *l = (int16_t)s * (1 / 32768.f); *r = (int16_t)(s >> 16) * (1 / 32768.f);
}
static Noise hiss, patter, rumble, road, tyre;

/** The engine: three tones, as factors of its pitch. Web Audio's are quieter by PEAK, to leave room for overshoot. */
#define PEAK .85f
static const struct { float factor; int square; float gain; } TONE[3] = {{1, 0, .5f * PEAK}, {.5f, 1, .35f * PEAK}, {1.503f, 0, .22f * PEAK}};
static float phase[3];
/** Rounds off the jump of a wave at phase 0, which would otherwise sound harsh. d is the phase per sample. */
static inline float corner(float p, float d) {
  if (p < d) { p /= d; return p + p - p * p - 1; }
  if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; }
  return 0;
}
/** The engine filter, and the path for the upper harmonics, which small speakers need. */
static Filter engine, rasp_low, rasp_high;
#ifdef HANDHELD
#define SMALL_SPEAKER 2
#else
#define SMALL_SPEAKER 1
#endif

/** Walls throw the car's bright sounds back. echo_in: what goes there, filtered. */
#define ECHO_SIZE 16384
static float echo[ECHO_SIZE][2];
static uint32_t echo_at;
static Filter echo_in;

/** Crashes and thunder: noise that fades while its filter closes. */
typedef struct { Noise n; float freq, gain, decay, age; int on; } Burst;
static Burst bursts[16];
/** Starts one after `delay` seconds. */
static void burst(float freq, float gain, float decay, float delay) {
  for (int k = 0; k < 16; k++) if (!bursts[k].on) {
    static uint32_t seed = 77; seed = seed * 69069 + 12345;
    bursts[k] = (Burst){.n = {.seed = seed | 1}, .freq = freq, .gain = gain, .decay = decay, .age = -delay, .on = 1}; return;
  }
}

// ---------------------------------------------------------------- compressor
/**
 * The browser's compressor at its default settings: from -24 dB on, louder input gains less and
 * less, and everything is made louder in return. Without it, a crash would distort.
 */
static const float THRESHOLD = .0630957f, KNEE_END = 1.9952623f, RATIO = 12;
static float bend, makeup, reduction = 1;
/** It hears everything 6 ms before the player does, so that it can turn a crash down in time. */
static float ahead[1024][2];
static uint32_t ahead_at;
static float curve(float x, float k) { return x < THRESHOLD ? x : THRESHOLD + (1 - expf(-k * (x - THRESHOLD))) / k; }
static void compressor_init(void) {
  // Find the bend whose slope in decibels has come down to 1 / RATIO at the end of the knee.
  float low = .1f, high = 10000;
  for (int k = 0; k < 24; k++) {
    bend = sqrtf(low * high); float slope = log10f(curve(KNEE_END * 1.001f, bend) / curve(KNEE_END, bend)) / log10f(1.001f);
    if (slope < 1 / RATIO) high = bend; else low = bend;
  }
  makeup = powf(1 / curve(1, bend), .6f);
}
static inline float compress(float peak, float attack, float release) {
  float want = peak < THRESHOLD ? 1 : curve(fminf(peak, KNEE_END), bend) / peak;
  reduction += (want - reduction) * (want < reduction ? attack : release);
  return makeup * sinf(TAU / 4 * reduction);
}

// ---------------------------------------------------------------- mixing
void sound_init(int per_second) {
  rate = per_second; compressor_init();
  hiss.seed = 1; patter.seed = 22; rumble.seed = 333; road.seed = 4444; tyre.seed = 55555;
  tune(&hiss.f, HIGHPASS, 3800, .3f); tune(&patter.f, BANDPASS, 900, .4f); tune(&rumble.f, LOWPASS, 140, .3f);
  tune(&rasp_low, HIGHPASS, 480, 1); tune(&rasp_high, LOWPASS, 2600, 1); tune(&echo_in, HIGHPASS, 1400, 1);
  target[VOLUME] = .7f;
}
/** Adds filtered noise to the mix, with a gain that goes from g by dg per sample. */
static void add(Noise *s, float mix[][2], float bright[][2], int n, float g, float dg) {
  for (int k = 0; k < n; k++, g += dg) {
    float l, r; white(&s->seed, &l, &r); l = filter(&s->f, 0, l) * g; r = filter(&s->f, 1, r) * g;
    mix[k][0] += l; mix[k][1] += r; if (bright) { bright[k][0] += l; bright[k][1] += r; }
  }
}
static void add_engine(float mix[][2], float bright[][2], int n) {
  float g = before[ENGINE], dg = (value[ENGINE] - g) / n, h = before[RASP], dh = (value[RASP] - h) / n;
  for (int k = 0; k < n; k++, g += dg, h += dh) {
    float sum = 0;
    for (int t = 0; t < 3; t++) {
      float d = value[PITCH] * TONE[t].factor / rate, p = phase[t] + d; p -= p >= 1; phase[t] = p;
      float half = p < .5f ? p + .5f : p - .5f;
      sum += TONE[t].gain * (TONE[t].square ? (p < .5f ? 1 : -1) + corner(p, d) - corner(half, d) : 2 * p - 1 - corner(p, d));
    }
    float low = filter(&engine, 0, sum) * g, top = filter(&rasp_high, 0, filter(&rasp_low, 0, sum)) * h;
    for (int c = 0; c < 2; c++) { mix[k][c] += low + top; bright[k][c] += top; }
  }
}
static void add_echoes(float mix[][2], float bright[][2], int n) {
  // Each side's echo is panned 85% of the way there; what was on the other side comes along.
  static const float KEEP = .2334454f, MOVE = .9723699f;
  for (int k = 0; k < n; k++) {
    float *in = echo[echo_at++ % ECHO_SIZE], f = (float)k / n;
    for (int c = 0; c < 2; c++) in[c] = filter(&echo_in, c, bright[k][c]);
    for (int side = 0; side < 2; side++) {
      float gain = before[ECHO_L + side] + (value[ECHO_L + side] - before[ECHO_L + side]) * f;
      float back = (before[DELAY_L + side] + (value[DELAY_L + side] - before[DELAY_L + side]) * f) * rate;
      back = back < 0 ? 0 : back > ECHO_SIZE - 3 ? ECHO_SIZE - 3 : back;
      int whole = back; float part = back - whole, got[2];
      const float *a = echo[(echo_at - 1 - whole) % ECHO_SIZE], *b = echo[(echo_at - 2 - whole) % ECHO_SIZE];
      for (int c = 0; c < 2; c++) got[c] = (a[c] + (b[c] - a[c]) * part) * gain;
      mix[k][side] += got[side] + got[!side] * MOVE; mix[k][!side] += got[!side] * KEEP;
    }
  }
}
static void add_burst(Burst *b, float mix[][2], int n) {
  if (b->age < 0) { b->age += (float)n / rate; return; }
  tune(&b->n.f, LOWPASS, b->freq * powf(.25f, b->age / b->decay), 1);
  // Up within 15 ms, then down to next to nothing.
  float level[2];
  for (int k = 0; k < 2; k++) { float t = b->age + (float)(k * n) / rate; level[k] = t < .015f ? b->gain * t / .015f : b->gain * powf(.0005f / b->gain, (t - .015f) / (b->decay - .015f)); }
  add(&b->n, mix, NULL, n, level[0], (level[1] - level[0]) / n);
  b->age += (float)n / rate; if (b->age >= b->decay) b->on = 0;
}

/** Makes the next n samples, at most STEP. */
static void render_step(float *out, int n) {
  float mix[STEP][2] = {{0}}, bright[STEP][2] = {{0}}, time = (float)n / rate;
  for (int k = 0; k < GLIDES; k++) { before[k] = value[k]; value[k] += (target[k] - value[k]) * (1 - expf(-time / SLOWNESS[k])); }
  // While silent, the city stands still, and costs next to nothing.
  if (!target[VOLUME] && value[VOLUME] < 1e-4f) { memset(out, 0, n * 2 * sizeof *out); return; }
  tune(&engine, LOWPASS, value[ENGINE_CUT], 2); tune(&road.f, BANDPASS, value[ROAD_FREQ], .5f); tune(&tyre.f, BANDPASS, value[TYRE_FREQ], 5);
  add(&hiss, mix, NULL, n, .026f, 0); add(&patter, mix, NULL, n, .034f, 0); add(&rumble, mix, NULL, n, .16f, 0);
  add(&road, mix, bright, n, before[ROAD], (value[ROAD] - before[ROAD]) / n);
  add(&tyre, mix, bright, n, before[TYRE], (value[TYRE] - before[TYRE]) / n);
  add_engine(mix, bright, n); add_echoes(mix, bright, n);
  for (int k = 0; k < 16; k++) if (bursts[k].on) add_burst(&bursts[k], mix, n);
  float attack = 1 - expf(-1 / (.003f * rate)), release = 1 - expf(-1 / (.25f * rate));
  uint32_t wait = rate * 6 / 1000;
  for (int k = 0; k < n; k++) {
    float v = before[VOLUME] + (value[VOLUME] - before[VOLUME]) * k / n, l = mix[k][0] * v, r = mix[k][1] * v;
    float g = compress(fmaxf(fabsf(l), fabsf(r)), attack, release), *in = ahead[ahead_at % 1024];
    const float *now = ahead[(ahead_at++ - wait) % 1024]; in[0] = l; in[1] = r;
    out[2 * k] = fmaxf(-1, fminf(1, now[0] * g)); out[2 * k + 1] = fmaxf(-1, fminf(1, now[1] * g));
  }
}
void sound_render(float *out, int n) { for (int k; n > 0; n -= k, out += 2 * k) { k = n < STEP ? n : STEP; render_step(out, k); } }

// ---------------------------------------------------------------- the device
/** SDL calls this on its audio thread whenever it needs more. */
static void callback(void *unused, Uint8 *stream, int bytes) {
  (void)unused; int n = bytes / (2 * sizeof(float)); double begin = now();
  if (asked) gap = fmax(gap, begin - asked);
  asked = begin;
  sound_render((float *)stream, n); busy += now() - begin; made += (double)n / rate;
}
static int open_device(void) {
  SDL_AudioSpec want = {.freq = 48000, .format = AUDIO_F32SYS, .channels = 2, .samples = buffer, .callback = callback}, have;
  device = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
  if (!device) { say("No sound: %s\n", SDL_GetError()); return 0; }
  say("Sound: %s, %d Hz, %d samples or %.0f ms at a time\n", SDL_GetCurrentAudioDriver(), have.freq, have.samples, 1000. * have.samples / have.freq);
  rate = have.freq; asked = gap = 0; dropouts = 0; return 1;
}
void sound_start(int samples) {
  if (device) return;
  buffer = samples > BUFFER_SMALL ? BUFFER_LARGE : BUFFER_SMALL;
  if (SDL_InitSubSystem(SDL_INIT_AUDIO)) { say("No sound: %s\n", SDL_GetError()); return; }
  if (open_device()) { sound_init(rate); SDL_PauseAudioDevice(device, 0); }
}
int sound_buffer(void) { return buffer; }
void sound_stop(void) {
  if (!device) return;
  SDL_CloseAudioDevice(device); device = 0; SDL_QuitSubSystem(SDL_INIT_AUDIO); value[VOLUME] = 0;
  if (made > 0) say("  Sound kept its own thread %.1f%% busy, %d dropouts\n", busy / made * 100, all_dropouts);
}
/** Looks for dropouts, and changes to the large buffer after two. t: the game's clock, for the log. */
static void watch_device(double t) {
  static double looked; double since = now() - looked, longest; looked += since;
  SDL_LockAudioDevice(device); longest = gap; gap = 0; SDL_UnlockAudioDevice(device);
  // Two buffers were full, so after that long there is nothing left. While the game itself is
  // busy loading, a dropout says nothing about the buffer.
  if (longest < 2. * buffer / rate || since > .5) return;
  if (all_dropouts++ < 30) say("sound dropped out at %.1f s: nothing for %.0f ms\n", t, longest * 1000);
  if (++dropouts < 2 || buffer == BUFFER_LARGE) return;
  SDL_CloseAudioDevice(device); buffer = BUFFER_LARGE;
  if (open_device()) SDL_PauseAudioDevice(device, 0);
}

// ---------------------------------------------------------------- the game's side
static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
void sound_update(const Game *g) {
  const Car *car = &g->car; static const float TOP[5] = {11, 20, 31, 44, 70};
  // Five gears: the pitch climbs to each one's top speed, then drops.
  float speed = fabs(car->speed), gas = car->gas; int gear = 0; while (gear < 4 && speed >= TOP[gear]) gear++;
  float low = gear ? TOP[gear - 1] * .62f : 0, rpm = .2f + .8f * clamp((speed - low) / (TOP[gear] - low), 0, 1);
  if (device) watch_device(g->time);
  if (device) SDL_LockAudioDevice(device);
  target[PITCH] = 38 + 125 * rpm; target[ENGINE_CUT] = 220 + rpm * 700 + gas * 1300;
  target[ENGINE] = .05f + gas * .10f + rpm * .03f; target[RASP] = (.05f + gas * .11f + rpm * .05f) * SMALL_SPEAKER;
  target[ROAD] = fminf(.13f, speed * .0036f) * (1 + car->wet); target[ROAD_FREQ] = 700 + speed * 45;
  target[TYRE] = car->slip * .30f; target[TYRE_FREQ] = 800 + speed * 9;
  for (int k = 0; k < 2; k++) { target[ECHO_L + k] = g->walls[k].near * 2.2f; target[DELAY_L + k] = 2 * g->walls[k].dist / 343; }
  if (!started) { started = 1; float v = value[VOLUME]; memcpy(value, target, sizeof value); value[VOLUME] = v; }
  if (g->crash) { float v = g->crash; burst(1800, fminf(1, v / 12), .35f, 0); burst(220, fminf(1, v / 8), .3f, 0); }
  if (g->thunder) { float delay = g->thunder; burst(300, .9f, 4.5f, delay); burst(120, .8f, 6, delay + .3f); }
  if (device) SDL_UnlockAudioDevice(device);
}
void sound_switch(int on) {
  if (device) SDL_LockAudioDevice(device);
  target[VOLUME] = on ? .7f : 0;
  if (device) SDL_UnlockAudioDevice(device);
}
