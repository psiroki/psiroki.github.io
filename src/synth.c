// Soundtrack: every layer is a fixed set of oscillators, retuned by the sequencer.
#include "rt.h"
#define SR 44100.f
#define STEP 11025           // samples per eighth note at 120 BPM
#define MAXN 8192

// Melody: pitch letter ('A' = middle C, '.' = rest) and length in eighths (':' = 10).
#define VENI1 "E2H2L2L2L2J1M1L1J1H:"
#define VENI2 "J2L2H2E2H2J1G1E1C1E:"
#define VENI3 "J2E2E2G2H2G2E2C:"
#define VENI4 "H2J2L2L2L2J1M1L1J1H:"
#define GAUDE "O2O2L2L2L2J1M1L1J1H:"
#define VERSE "H4C2H2J4C4L2J2L2M2L4J2H2H4G2E2G2H2J2L2G4E3C1C8"
#define NATUM "O4M2L2M4L4J2L2H2J2G3E1C2H2"
#define REFR  "H2G2H2J2H4C2L2L2J2L2M2L4J2L2M2L2J2H2G4H2M2L4J3H1H8"
#define R8 ".8"
static const char melody[] =
  VENI1 VENI2 VENI3 VENI4 GAUDE VENI2                  // 18 bars
  GAUDE VENI2 R8 R8 R8 R8                              // 10
  R8 R8 R8 R8 R8 R8 R8 R8 R8 ".6H2"                    // 10
  VERSE NATUM                                          // 12
  REFR GAUDE R8 R8 ".6H2"                              // 14
  VERSE                                                // 8
  NATUM REFR                                           // 12
  "M8L8M8L8J8J8H8.8";                                  // 8
// One chord per half bar.
#define CVERSE "GGDGGCGDEaDGDaDD"
#define CNATUM "GGDGDEDD"
#define CREFR "GDGGGGGDCaDCGDGG"
static const char chords[] =
  "..................GGEDGGGEEDGGDEGBEE"
  "GEEDGGDEGBEECCDDEEEE" "EEEECCCCAAAAGGDDBBDD"
  CVERSE CNATUM CREFR "GEEDGGCCAADD" CVERSE CNATUM CREFR "CCGGCCGGAADDGGGG";
static const char ckeys[] = "EGDCAaB";
static const unsigned char cnote[][4] = { // bass, three voices
  {40, 52, 55, 59}, {43, 50, 55, 59}, {38, 50, 54, 57}, {36, 52, 55, 60}, {45, 52, 57, 60}, {45, 52, 57, 61}, {35, 50, 54, 59}};

enum { MCH = 1, MOR = 2, MBE = 4, MLE = 8, POR = 16, PCH = 32, PSA = 64, ARP = 128, BAS = 256, KIK = 512, DRU = 1024, DRO = 2048, PEAL = 4096 };
static const struct { unsigned short bar, on; } mixer[] = {
  {0, DRO | MCH}, {9, DRO | MCH | POR}, {12, DRO | MCH | POR | PCH},
  {18, MOR | PCH | BAS | DRO}, {24, MBE | PCH | POR | BAS | KIK | ARP},
  {28, ARP | DRO | PCH}, {32, ARP | PSA | BAS | KIK}, {36, ARP | PSA | BAS | DRU},
  {38, MCH | MLE | PSA | ARP | BAS | KIK | DRU}, {46, MCH | MLE | MBE | PSA | ARP | BAS | KIK | DRU},
  {50, MCH | MBE | PCH}, {58, MBE | PCH | POR | BAS | ARP}, {62, PSA | PCH | ARP | BAS | KIK},
  {64, MLE | ARP | PSA | BAS | KIK | DRU},
  {72, MOR | MCH | POR | PSA | PCH | BAS | KIK | DRU}, {76, MOR | MCH | MLE | MBE | POR | PSA | PCH | ARP | BAS | KIK | DRU},
  {84, MCH | MBE | POR | PCH | BAS | PEAL}, {99, 0}};

static float buf[MAXN * 2];
static unsigned pos, rng;
static const char *mp;
static int left_, mnote, on, chord, seci;
static float mf, menv, mgate, arpf, arpe, bassf, basse, kt, st, ht, ct;
static float osc[48], sv[24], lay[13];
static struct { float f, ph, e, p; } bell[12];
static int nbell, dip;
static float cf[4], ce, hp, h2;

S float osin(float t) { t -= __builtin_floorf(t) + .5f; float y = t * (16 * __builtin_fabsf(t) - 8); return y * (.775f + .225f * __builtin_fabsf(y)); }
static float hz(float n) { return expf_((n - 69) * .0577623f) * (440 / SR); } // cycles per sample
static float saw(int i, float f) { // band-limited step
  float t = osc[i] + f; if (t >= 1) t -= 1; osc[i] = t;
  float y = 2 * t - 1;
  if (t < f) { t /= f; y -= t + t - t * t - 1; } else if (t > 1 - f) { t = (t - 1) / f; y -= t * t + t + t + 1; }
  return y;
}
static float phase(int i, float f) { float t = osc[i] + f; t -= __builtin_floorf(t); return osc[i] = t; }
static float svf(int i, float x, float f, float q, int band) {
  f *= 6.2831853f / SR;
  sv[i] += f * sv[i + 1];
  sv[i + 1] += f * (x - sv[i] - q * sv[i + 1]);
  return sv[i + band];
}
static float organ(float p) {
  return osin(p) + .7f * osin(p * 2) + .3f * osin(p * 3) + .35f * osin(p * 4) + .12f * osin(p * 6) + .15f * osin(p * 8);
}
static void ding(float note, float vol, float pan) {
  nbell = (nbell + 1) % 12;
  bell[nbell].f = hz(note); bell[nbell].ph = 0; bell[nbell].e = vol; bell[nbell].p = pan;
}

// --- cathedral reverb and echo ---
static const short clen[] = {1687, 1931, 2053, 2251, 1709, 1949, 2083, 2269}, alen[] = {556, 341, 579, 361};
static float comb[8][2400], clp[8], apb[4][600], echo[2][16538];
static int ci[8], ai[4], ei;
static float verb(float x, int ch) {
  float s = 0;
  for (int k = ch * 4; k < ch * 4 + 4; k++) {
    float y = comb[k][ci[k]]; s += y;
    clp[k] += (y - clp[k]) * .62f;
    comb[k][ci[k]] = x + clp[k] * .885f;
    if (++ci[k] >= clen[k]) ci[k] = 0;
  }
  for (int k = ch * 2; k < ch * 2 + 2; k++) {
    float y = apb[k][ai[k]]; float v = s + y * .5f;
    apb[k][ai[k]] = v; s = y - v * .5f;
    if (++ai[k] >= alen[k]) ai[k] = 0;
  }
  return s;
}

EXPORT(audio_init) void audio_init(void) { mp = melody; pos = 0; rng = 1; left_ = 0; seci = 0; kt = st = ht = ct = 9; chord = -1; }
EXPORT(audio_ptr) void *audio_ptr(void) { return buf; }

static void tick(int s16) { // every sixteenth
  int e8 = s16 >> 1, bar = s16 >> 4, in = s16 & 15;
  while (mixer[seci + 1].bar <= bar) {
    seci++;
    if (mixer[seci].on & DRU || bar == 84 || bar == 50) ct = 0;
  }
  on = mixer[seci].on;
  if (!(s16 & 1)) {
    if (!left_) {
      if (*mp) { mnote = *mp == '.' ? 0 : *mp - 'A' + 60; left_ = mp[1] - '0'; mp += 2; } else mnote = 0, left_ = 8;
      if (mnote) {
        mf = hz(mnote); mgate = 1; dip = 700;
        if (on & MBE) ding(mnote + 12, .30f, .5f);
      } else mgate = 0;
    }
    left_--;
    if (on & PEAL) { // change ringing: seven bells, swapping order every row
      static const char row[] = "OMLJHGE";
      int k = (e8 + (e8 / 7) * 3) % 7;
      ding(row[k] - 'A' + 72, .16f, .15f + k * .11f);
      if (in == 0) ding(43, .6f, .5f);
    } else if ((bar == 38 || bar == 72 || bar == 50) && in == 0) ding(55, .6f, .5f);
  }
  if (!(in & 7)) {
    chord = -1;
    char c = chords[s16 >> 3];
    for (int i = 0; i < 7; i++) if (ckeys[i] == c) chord = i;
  }
  if (chord >= 0) {
    static const unsigned char pat[] = {0, 1, 2, 3, 2, 1, 2, 3};
    int k = pat[s16 & 7];
    arpf = hz(k == 3 ? cnote[chord][1] + 24 : cnote[chord][k + 1] + 12); arpe = 1;
    for (int i = 0; i < 4; i++) cf[i] = hz(cnote[chord][i]);
    bassf = hz(cnote[chord][0]);
    if (!(on & KIK) ? (in & 7) == 0 : (in & 3) != 0) basse = 1; // off-beat bass under the kick
  }
  if (on & KIK && !(in & 3)) kt = 0;
  if (on & DRU) {
    if (bar < 38 ? (bar == 37 || !(in & 3)) : (in & 7) == 4) st = 0;
    if (!(in & 1)) ht = in & 2 ? 0 : .03f;
  }
}
EXPORT(audio_render) void audio_render(int n) {
  for (int j = 0; j < n; j++, pos++) {
    // sixteenths alternate 5512 and 5513 samples, staying exactly on the beat
    unsigned r = pos % STEP;
    if (r == 0 || r == STEP / 2) tick(pos / STEP * 2 + (r != 0));
    for (int i = 0; i < 13; i++) lay[i] += ((float)(on >> i & 1) - lay[i]) * .00012f; // layers cross-fade
    float t = pos * (1 / SR);
    rng = rng * 1664525 + 1013904223;
    float ns = (int)rng * (1 / 2147483648.f);
    if (dip) { dip--; menv -= menv * .0016f; } else // breathe between notes, without a click
    menv += (mgate - menv) * (mgate > menv ? .0011f : .0003f);
    float vib = 1 + .0055f * osin(t * 5.3f) * menv, duck = 1 - .55f * lay[9] * expf_(-kt * 9);
    float dl = 0, dr = 0, wl = 0, wr = 0; // dry and wet busses

    // choir: detuned saws through vowel formants
    float v = 0, vr = 0;
    if (lay[0] > .001f) {
      float a = menv * lay[0] * .55f;
      v += (saw(0, mf * vib * .5f) + saw(1, mf * .5015f) + .6f * saw(2, mf * vib * 1.002f)) * a;
      vr += (saw(3, mf * .4988f) + saw(4, mf * vib * .5f) + .6f * saw(5, mf * .998f)) * a;
    }
    ce += ((chord >= 0) - ce) * .0002f;
    if (lay[5] > .001f) for (int i = 1; i < 4; i++) {
      float a = .3f * lay[5] * ce;
      v += saw(5 + i, cf[i] * 1.003f * vib) * a; vr += saw(8 + i, cf[i] * .997f) * a;
      v += saw(11 + i, cf[i] * 2.004f) * a * .5f; vr += saw(14 + i, cf[i] * 1.996f * vib) * a * .5f;
    }
    float oo = .5f + .5f * osin(t * .06f);
    float F1 = 520 + 200 * oo, F2 = 950 + 200 * oo;
    v += ns * .02f * menv * lay[0]; vr += ns * .02f * menv * lay[0];
    v = svf(0, v, F1, .13f, 1) * .30f + svf(2, v, F2, .11f, 1) * .2f + svf(4, v, 2650, .06f, 1) * .055f + svf(16, v, 260, 1, 0) * .45f;
    vr = svf(6, vr, F1, .13f, 1) * .30f + svf(8, vr, F2, .11f, 1) * .2f + svf(10, vr, 2650, .06f, 1) * .055f + svf(18, vr, 260, 1, 0) * .45f;
    dl += v * .5f; dr += vr * .5f; wl += v; wr += vr;

    // organ
    float o = 0;
    if (lay[1] > .001f) o += organ(phase(18, mf)) * menv * lay[1] * .11f;
    if (lay[4] > .001f) {
      for (int i = 1; i < 4; i++) o += organ(phase(18 + i, cf[i])) * .042f * lay[4] * ce;
      o += osin(phase(22, cf[0])) * .16f * lay[4] * ce;
    }
    // drone
    if (lay[11] > .001f) {
      float d = organ(phase(23, 41.2f / SR)) * .06f + osin(phase(24, 123.5f / SR)) * .05f + osin(phase(25, 82.5f / SR)) * .06f;
      o += d * lay[11] * sstf(0, 4, t);
    }
    dl += o * .6f; dr += o * .6f; wl += o * .5f; wr += o * .5f;

    // saw pad
    if (lay[6] > .001f) {
      float a = 0, b = 0;
      for (int i = 1; i < 4; i++) {
        a += saw(25 + i, cf[i] * 2.009f) + saw(28 + i, cf[i] * 1.004f); b += saw(31 + i, cf[i] * 1.991f) + saw(34 + i, cf[i] * .996f);
      }
      float c = 1500 + 900 * osin(t * .11f), g = .075f * lay[6] * ce * duck;
      a = svf(12, a, c, .7f, 0) * g; b = svf(14, b, c, .7f, 0) * g;
      dl += a; dr += b; wl += a * .35f; wr += b * .35f;
    }
    // lead
    if (lay[3] > .001f) {
      float a = saw(38, mf * vib) + saw(39, mf * 1.006f), b = saw(40, mf * vib * 2) * .5f + saw(41, mf * .994f);
      float x = svf(20, a + b, 1400 + 2600 * menv, .6f, 0) * .5f, g = menv * lay[3] * .19f;
      dl += (x + a * .15f) * g; dr += (x + b * .15f) * g; wl += x * g * .5f; wr += x * g * .5f;
    }
    // arpeggio plucks, feeding the echo
    arpe *= .99975f;
    float ar = lay[7] * arpe * arpe * .13f, p = phase(42, arpf);
    ar *= osin(p + .35f * arpe * osin(p * 2)) + .4f * osin(p * 3) * arpe;
    // bells
    for (int i = 0; i < 12; i++) if (bell[i].e > .0004f) {
      float q = bell[i].ph += bell[i].f, e = bell[i].e, l = q * (1 / bell[i].f) * (1 / SR);
      float hi = 1 / (1 + l * 6);
      float x = (osin(q) + .5f * osin(q * .5f) + (.55f * osin(q * 1.2f) + .4f * osin(q * 1.5f) + .5f * osin(q * 2.0f)) * hi + (.35f * osin(q * 2.74f) + .22f * osin(q * 4.07f)) * hi * hi * hi) * e * .5f;
      bell[i].e *= .99997f;
      dl += x * (1 - bell[i].p); dr += x * bell[i].p; wl += x * .45f; wr += x * .45f;
    }
    // bass
    basse *= on & KIK ? .9998f : .99996f;
    if (lay[8] > .001f) {
      float x = saw(43, bassf) * .5f + osin(phase(44, bassf)) * .8f;
      x = svf(22, x, 180 + 900 * basse * basse, .7f, 0) * basse * lay[8] * .34f * duck;
      dl += x; dr += x;
    }
    // drums
    float d = 0;
    if (kt < .6f) d += osin(47 * kt + 5.2f * (1 - expf_(-kt * 32))) * expf_(-kt * 7) * .62f;
    if (st < .5f) { float e = expf_(-st * 17); d += (ns * .30f + osin(st * 185) * .22f) * e; wl += ns * e * .10f; wr += ns * e * .10f; }
    hp += (ns - hp) * .55f; float hi = ns - hp; h2 += (hi - h2) * .5f;
    if (ht < .3f) d += hi * expf_(-ht * (ht > .03f ? 60 : 38)) * .13f;
    if (ct < 6) { float e = expf_(-ct * 1.1f) * .13f * sstf(0, .01f, ct); dl += hi * e; dr += h2 * e * 1.4f; wl += hi * e * .5f; wr += hi * e * .5f; }
    float up = sstf(68, 76, t) * (t < 76) + sstf(140, 144, t) * (t < 144) * .7f; // risers into the drops
    if (up > 0) { float x = ns * up * up * .07f; dl += x; dr += hi * up * up * .1f; wl += x * .4f; wr += x * .4f; }
    dl += d; dr += d;
    kt += 1 / SR; st += 1 / SR; ht += 1 / SR; ct += 1 / SR;

    // dotted-eighth ping-pong echo
    float el = echo[0][ei], er = echo[1][ei];
    echo[0][ei] = ar + er * .45f; echo[1][ei] = el * .6f;
    if (++ei >= 16537) ei = 0;
    dl += ar + el * .55f; dr += ar + er * .8f; wl += (el + ar) * .5f; wr += (er + ar) * .5f;

    float rv = .115f;
    dl += verb(wl, 0) * rv; dr += verb(wr, 1) * rv;
    float g = 1.1f * (1 - sstf(END - 5, END - .2f, t));
    dl *= g; dr *= g;
    dl = clampf(dl, -3, 3); dr = clampf(dr, -3, 3);
    buf[j * 2] = dl * (27 + dl * dl) / (27 + 9 * dl * dl);
    buf[j * 2 + 1] = dr * (27 + dr * dr) / (27 + 9 * dr * dr);
  }
}
