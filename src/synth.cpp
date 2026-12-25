// The soundtrack: 44.1 kHz stereo, A minor, Am F C G. Rendered in blocks, strictly in order.
#include "timeline.h"
constexpr int SR = 44100, STEP = 11025 / 2, BLOCK = 4096; // STEP is a 16th note (5512, see below)
constexpr float DT = 1.f / SR;

static float out[BLOCK * 2];
static float mf[128]; // midi note -> phase increment
static int pos;
static unsigned rng;

static const u8 ROOT[4] = {45, 41, 48, 43};
static const u8 CHORD[4][3] = {{57, 60, 64}, {57, 60, 65}, {55, 60, 64}, {55, 59, 62}};
// lead, 8th notes, 0 = hold
static const u8 LEAD[64] = {
    76, 0, 0, 74, 72, 0, 74, 0, 72, 0, 0, 69, 0, 0, 67, 69, 67, 0, 0, 72, 0, 74, 76, 0, 74, 0, 0, 71, 0, 0, 67, 0,
    76, 0, 0, 79, 76, 0, 74, 0, 81, 0, 0, 79, 77, 0, 76, 72, 79, 0, 0, 76, 0, 0, 72, 74, 74, 0, 0, 79, 0, 0, 71, 0};
static const u8 ARP[16] = {0, 1, 2, 3, 1, 2, 3, 4, 2, 3, 4, 5, 4, 3, 2, 1}; // chord tones, 3+ = octave up
static const u8 BASS[16] = {0, 0, 12, 0, 0, 12, 0, 0, 0, 0, 12, 0, 0, 12, 0, 7};

I float noise1() { rng = rng * 1664525u + 1013904223u; return (int)rng * (1 / 2147483648.f); }
I float wrap(float &p, float d) { p += d; if (p >= 1) p -= 1; return p; }
I float blep(float p, float d) { // smooths the step of a saw or pulse
  if (p < d) { p /= d; return p + p - p * p - 1; }
  if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; }
  return 0;
}
I float saw(float &p, float d) { wrap(p, d); return 2 * p - 1 - blep(p, d); }
I float pulse(float &p, float d, float w) {
  wrap(p, d);
  float q = p + 1 - w; if (q >= 1) q -= 1;
  return (p < w ? 1.f : -1.f) + blep(p, d) - blep(q, d) + (1 - 2 * w);
}
I float tri(float &p, float d) { wrap(p, d); return 4 * absf(p - .5f) - 1; }
struct Svf { // topology-preserving state variable filter
  float a, b, lp, bp, hp;
  M void run(float x, float f, float k) { // f = cutoff Hz, k = damping (2 none .. .1 squeal)
    float w = minf(f, 16000) * PI * DT, g = w * (1 + w * w * .3333f + w * w * w * w * .1333f);
    float a1 = 1 / (1 + g * (g + k)), v3_ = x - b;
    bp = a1 * a + g * a1 * v3_; lp = b + g * bp;
    a = 2 * bp - a; b = 2 * lp - b;
    hp = x - k * bp - lp;
  }
};

static struct {
  float bass[3], pad[2][9], arp[2], lead[4], chip[3], drone[2];
  Svf fbass, fpad[2], farp, flead, fsn, fhat, frise, fin;
  float note, glide, vib, dcx[2], dcy[2];
} s;

// ---- echo and room
constexpr int DLY = STEP * 3;
static float echo[2][DLY], ef[2], line[2][4][2400], ap[2][2][700], damp[2][4];
static int ei, li[2][4], ai[2][2];
static const short CL[4] = {1557, 1617, 1491, 1422}, AL[2] = {556, 341};

I float reverb(int c, float x) {
  float y = 0;
  for (int i = 0; i < 4; i++) {
    int n = CL[i] + c * 23 + i * 211;
    float &m = line[c][i][li[c][i]];
    y += m;
    damp[c][i] += (m - damp[c][i]) * .55f;
    m = x + damp[c][i] * .86f;
    if (++li[c][i] >= n) li[c][i] = 0;
  }
  y *= .25f;
  for (int i = 0; i < 2; i++) {
    float &m = ap[c][i][ai[c][i]], o = m - y * .5f;
    m = y + m * .5f; y = o;
    if (++ai[c][i] >= AL[i] + c * 23) ai[c][i] = 0;
  }
  return y;
}

I bool in(int bar, int a, int b) { return bar >= a && bar < b; }
I float clip(float x) { x = clampf(x, -3, 3); return x * (27 + x * x) / (27 + 9 * x * x); }

extern "C" __attribute__((export_name("audio_init"))) void audio_init() {
  for (int i = 0; i < 128; i++) mf[i] = 440 * exp2f_((i - 69) / 12.f) * DT;
  pos = 0; rng = 12345; s.note = s.glide = 76;
}
extern "C" __attribute__((export_name("audio_ptr"))) float *audio_ptr() { return out; }

extern "C" __attribute__((export_name("audio_render"))) void audio_render(int n) {
  for (int i = 0; i < n && i < BLOCK; i++, pos++) {
    // 16th = 5512.5 samples, so count in halves to stay exactly on the beat
    int half = pos * 2, st = half / 11025;
    float ts = (half - st * 11025) * .5f * DT;                // seconds since this 16th
    int beat = st >> 2, bar = st >> 4, s16 = st & 15;
    float tb = ts + (st & 3) * .125f, t = st * .125f + ts;    // since the beat; absolute
    const u8 *ch = CHORD[bar & 3];
    int root = ROOT[bar & 3];
    float l = 0, r = 0, sendL = 0, sendR = 0, rev = 0;

    bool kon = kick_on(beat) && t < DURATION;
    float big = bar >= 32 ? 1 : 0;
    float duck = kon ? .22f + .78f * smooth(.02f, .32f, tb) : 1;

    // ---- drums
    if (kon) {
      float ph = 47 * tb + (4 + 5 * big) * (1 - expf_(-tb * 38));
      float k = sinf_(TAU * fract(ph)) * expf_(-tb * (9 - 2.5f * big)) * minf(1, tb * 900);
      k += noise1() * expf_(-tb * 400) * .3f;
      l += k * (.62f + .26f * big); r += k * (.62f + .26f * big);
    }
    bool half_time = in(bar, 44, 52);
    bool son = (in(bar, 4, 28) || in(bar, 32, 60)) && (half_time ? (beat & 3) == 2 : (beat & 1));
    float tsn = tb;
    if (half_time && (beat & 3) == 3) { son = true; tsn += .5f; }
    bool roll = (bar == 31 || bar == 53 || bar == 43 || bar == 11 || bar == 19 || bar == 27) && s16 >= (bar == 31 ? 0 : 12);
    if (roll) { son = true; tsn = ts; }
    if (son) {
      float w = noise1();
      s.fsn.run(w, 1900, 1.1f);
      float body = sinf_(TAU * fract(185 * tsn + 2 * (1 - expf_(-tsn * 60)))) * expf_(-tsn * 22);
      float tail = expf_(-tsn * 16) + big * .42f * (1 - smooth(.19f, .23f, tsn)); // gated tail
      float v = roll ? (bar == 31 ? .15f + .5f * s16 / 15.f : .5f) : 1;
      float x = (body * .5f + (s.fsn.bp * .7f + w * .16f) * tail) * v * (.42f + .16f * big);
      l += x; r += x; rev += x * .30f * big;
    }
    if (in(bar, 8, 28) || in(bar, 34, 44) || in(bar, 48, 60)) {
      bool open = (st & 3) == 2;
      s.fhat.run(noise1(), 8200, .9f);
      float h = s.fhat.hp * expf_(-ts * (open ? 17 : 60)) * (open ? .16f : (st & 1) ? .05f : .09f);
      l += h * .8f; r += h * 1.1f;
    }

    // ---- first half: chip voices
    float chip = in(bar, 4, 28) ? 1 : 0;
    if (chip > 0) {
      // triangle bass, 50 Hz arpeggio chord, pulse lead
      float b = tri(s.chip[0], mf[root - 12 + BASS[s16]]) * minf(1, (.125f - ts) * 200) * minf(1, ts * 400);
      int f50 = (int)(t * 50) % 3;
      float a = pulse(s.chip[1], mf[ch[f50] + 12], .25f + .15f * sinf_(t * 1.7f)) * expf_(-ts * ((st & 1) ? 14 : 6));
      float g = (bar >= 6) * .085f;
      l += b * .30f * duck + a * g * 1.25f; r += b * .30f * duck + a * g * .7f;
      sendL += a * g * .5f;
    }
    // ---- shared lead line: thin pulse in the first half, fat saws in the second
    int e8 = (st >> 1) & 63, held = 0;
    while (held < 63 && !LEAD[(e8 - held) & 63]) held++;
    float tn = held * .25f + (st & 1) * .125f + ts; // since the note began
    s.note = LEAD[(e8 - held) & 63];
    s.glide += (s.note - s.glide) * .0022f;
    float vib = sinf_(TAU * fract(5.6f * t)) * smooth(.25f, .7f, tn);
    if (in(bar, 12, 28)) {
      float d = mf[(int)s.note] * (1 + .006f * vib);
      float x = pulse(s.lead[3], d, .5f - .2f * smooth(0, .4f, tn)) * (.25f + .75f * expf_(-tn * 3)) * minf(1, tn * 300) * .13f;
      l += x * .8f; r += x * 1.1f; sendL += x * .4f; sendR += x * .3f;
    }
    if (in(bar, 36, 44) || in(bar, 54, 61)) {
      float d = 440 * exp2f_((s.glide - 69) * (1 / 12.f)) * DT * (1 + .007f * vib);
      float x = saw(s.lead[0], d) + saw(s.lead[1], d * 1.006f) + .6f * pulse(s.lead[2], d * .5f, .4f);
      if (bar >= 54) x += .5f * saw(s.lead[3], d * 2.003f);
      s.flead.run(x, 1500 + 2600 * expf_(-tn * 2.5f) + 500 * vib, .8f);
      float v = s.flead.lp * minf(1, tn * 150) * (.35f + .65f * expf_(-tn * 1.1f)) * .20f * (bar == 60 ? 1 - smooth(0, 2, t - 120) : 1);
      l += v; r += v; sendL += v * .45f; sendR += v * .3f; rev += v * .35f;
    }

    // ---- saw bass
    if (in(bar, 16, 28) || in(bar, 32, 60)) {
      float d = mf[root - 12 + BASS[s16]], lvl = bar < 32 ? .5f : 1;
      float x = saw(s.bass[0], d) + saw(s.bass[1], d * 1.007f) + .7f * pulse(s.bass[2], d * .5f, .5f);
      s.fbass.run(x, 160 + (700 + 900 * smooth(32, 40, bar)) * expf_(-ts * 13), .55f);
      float v = clip(s.fbass.lp * 1.1f) * .27f * lvl * duck * minf(1, ts * 500) * minf(1, (.125f - ts) * 300);
      l += v; r += v;
    }
    // ---- pads
    if (in(bar, 26, 64) || bar < 4) {
      float in0 = bar < 4 ? smooth(1, 7, t) * .55f : smooth(52, 57, t) * (1 - smooth(121, 126.4f, t));
      float cut = bar < 4 ? 300 + 1100 * smooth(3, 8, t) : bar < 32 ? 500 + 3000 * smooth(58, 64, t) : half_time ? 1000 : 2300;
      for (int c = 0; c < 2; c++) {
        float x = 0;
        for (int k = 0; k < 9; k++) {
          float det = 1 + (k / 3 - 1) * .0065f + (c ? .0016f : -.0016f);
          x += saw(s.pad[c][k], mf[ch[k % 3]] * det);
        }
        s.fpad[c].run(x, cut + 200 * sinf_(t * .8f + c), 1.2f);
        float v = s.fpad[c].lp * .058f * in0 * (bar >= 32 ? duck : 1);
        (c ? r : l) += v; rev += v * .45f;
      }
    }
    // ---- sixteenth arpeggio
    if (in(bar, 28, 64)) {
      int a = ARP[s16], nn = ch[a % 3] + 12 * (a / 3) + 12;
      float x = pulse(s.arp[0], mf[nn], .35f) + saw(s.arp[1], mf[nn] * 1.004f);
      float open = bar < 32 ? .15f + .85f * smooth(57, 64, t) : bar >= 60 ? 1 - smooth(120, 126, t) : half_time ? .5f : .8f;
      s.farp.run(x, 300 + 4200 * open * expf_(-ts * 12), .5f);
      float v = s.farp.lp * minf(1, ts * 800) * expf_(-ts * 7) * .13f * (bar >= 60 ? open : 1);
      float pan = .5f + .35f * sinf_(t * 1.3f);
      l += v * (1 - pan) * 1.6f; r += v * pan * 1.6f; sendL += v * .55f; rev += v * .25f;
    }
    // ---- sub drone in the temple
    if (in(bar, 44, 54)) {
      float x = sinf_(TAU * wrap(s.drone[0], mf[33])) * .10f * duck;
      l += x; r += x;
    }

    // ---- effects tied to the picture
    if (t < 5) { // tube warm-up, typing ticks
      float hum = saw(s.drone[1], 50 * DT) * .02f * smooth(0, .3f, t) * (1 - smooth(4, 5, t));
      float thump = sinf_(TAU * fract(60 * t)) * expf_(-t * 9) * .5f + noise1() * expf_(-t * 14) * .15f;
      float key = fract(t * 14);
      float tick = t > .9f && t < 4.1f ? noise1() * expf_(-key * 26) * .10f : 0;
      l += hum + thump + tick; r += hum + thump + tick * .7f;
    }
    // risers into 8, 64, 88, 108
    static const u8 RISE[] = {8, 64, 88, 108};
    for (u8 at : RISE) {
      float k = 1 - (at - t) * .5f;
      if (k > 0 && k < 1) {
        s.frise.run(noise1(), 300 + 7000 * k * k, .5f);
        l += s.frise.bp * k * k * .20f; r += s.frise.bp * k * k * .20f;
      }
      float a = t - at; // crash
      if (a >= 0 && a < 2.5f) {
        s.fin.run(noise1(), 5200, 1.2f);
        float c = (s.fin.hp * .7f + s.fin.bp * .3f) * expf_(-a * 2.2f) * .17f;
        l += c; r += c * .8f; rev += c * .3f;
      }
    }
    if (t > T_OFF) { // power-off
      float a = t - T_OFF;
      float x = sinf_(TAU * fract(90 * (1 - expf_(-a * 9)) + 40 * a)) * expf_(-a * 8) * .7f + noise1() * expf_(-a * 30) * .4f;
      l += x; r += x;
    }

    // ---- dotted-eighth ping-pong echo, then the room
    float *eL = &echo[0][ei], *eR = &echo[1][ei], oL = *eL, oR = *eR;
    ef[0] += (oL - ef[0]) * .4f; ef[1] += (oR - ef[1]) * .4f;
    *eL = sendL + ef[1] * .5f; *eR = sendR + ef[0] * .5f;
    if (++ei >= DLY) ei = 0;
    l += oL * .8f; r += oR * .8f;
    rev += (oL + oR) * .12f;
    l += reverb(0, rev) * .75f; r += reverb(1, rev) * .75f;

    float end = 1 - smooth(127.4f, 127.95f, t);
    float io[2] = {l, r};
    for (int c = 0; c < 2; c++) { // DC blocker, soft clip
      s.dcy[c] = io[c] - s.dcx[c] + .9985f * s.dcy[c]; s.dcx[c] = io[c];
      out[i * 2 + c] = clip(s.dcy[c] * 1.15f) * .93f * end;
    }
  }
}
