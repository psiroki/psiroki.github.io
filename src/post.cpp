// Runs once per finished frame on the full picture: captions, bloom, vignette, grain, flashes.
#include "timeline.h"
#include "text.h"
constexpr int BW = 320, BH = 180;
static f4 bloom[BW * BH], tmp[BW * BH];

// negative strength draws the drop shadow
static void caption(const char *s, float cy, float size, float a, float spacing) {
  if (a > 0) caption(s, cy + .008f, size, -a, spacing);
  if (a == 0) return;
  int n = 0; while (s[n]) n++;
  float px = maxf(1, floorf_(size * H / 8 + .5f)), adv = 8 * spacing, x0 = W * .5f - n * adv * px * .5f;
  int y0 = (int)(H * cy);
  for (int y = 0; y < (int)(8 * px); y++) {
    int yy = y0 + y;
    if (yy < 0 || yy >= H) continue;
    for (int x = 0; x < W; x++) {
      float fx = (x - x0) / px;
      if (fx < 0) continue;
      int c = (int)(fx / adv);
      float gx = fx - c * adv;
      if (c >= n || gx >= 8) continue;
      char one[2] = {s[c], 0};
      if (text(one, F(gx), F(y / px))[0] < .5f) continue;
      u8 *p = frame + (yy * W + x) * 4;
      for (int k = 0; k < 3; k++) p[k] = (u8)mixf(p[k], a < 0 ? 12 : k == 1 ? 232 : 255, absf(a));
      p[3] = (u8)(a < 0 ? 0 : a * 130);
    }
  }
}

static void blur(int w, int h, int r) {
  // horizontal then vertical, triangle kernel sampled at 9 taps
  static const float K[5] = {.2f, .16f, .12f, .08f, .04f};
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      f4 s = bloom[y * w + x] * K[0];
      for (int k = 1; k < 5; k++) {
        int a = x - k * r, b = x + k * r;
        s = s + (bloom[y * w + (a < 0 ? 0 : a)] + bloom[y * w + (b >= w ? w - 1 : b)]) * K[k];
      }
      tmp[y * w + x] = s;
    }
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      f4 s = tmp[y * w + x] * K[0];
      for (int k = 1; k < 5; k++) {
        int a = y - k * r, b = y + k * r;
        s = s + (tmp[(a < 0 ? 0 : a) * w + x] + tmp[(b >= h ? h - 1 : b) * w + x]) * K[k];
      }
      bloom[y * w + x] = s;
    }
}

I f4 load(const u8 *p) { return (f4){(float)p[0], (float)p[1], (float)p[2], (float)p[3]}; }

extern "C" __attribute__((export_name("post"))) void post(float t) {
  if (t > T_CITY && t < T_TEMPLE) {
    caption(CAPTION_CITY, .38f, .155f, smooth(66, 66.4f, t) - smooth(69, 70, t), 1.12f);
    caption(CAPTION_CITY2, .58f, .067f, smooth(67, 67.4f, t) - smooth(69, 70, t), 1.25f);
  }
  int w = W / 4, h = H / 4;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      f4 s = F(0);
      for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
          f4 c = load(frame + ((y * 4 + j) * W + x * 4 + i) * 4);
          s = s + c * c[3];
        }
      bloom[y * w + x] = s * (1 / (16 * 255.f));
    }
  blur(w, h, 1);
  blur(w, h, 3);

  // white flash on scene changes; black dips where a scene ends quietly
  static const float CUT[] = {T_COPPER, T_ROTO, T_TUNNEL, T_META, T_GLENZ, T_CITY, T_CORE};
  float flash = 0;
  for (float c : CUT) if (t >= c) flash = maxf(flash, expf_(-(t - c) * 5) * (c == T_CITY ? 1.f : .7f));
  flash = maxf(flash, smooth(63.5f, 64, t) * (t < T_CITY)); // dive into the tube
  float fade = 1;
  const float dips[] = {T_TEMPLE, T_GREETS};
  for (float d : dips) fade *= smooth(0, .5f, absf(t - d));
  bool old = t < T_ROOM || t >= T_GREETS;
  float grain = old ? 3 : 7, kb = old ? .55f : .62f;
  unsigned seed = (unsigned)(t * 60) * 7919u + 1;
  for (int y = 0; y < H; y++) {
    float by = clampf((y - 1.5f) / 4, 0, h - 1.001f), fy = by - (int)by, v = 2.f * y / H - 1;
    const f4 *b0 = bloom + (int)by * w, *b1 = b0 + ((int)by + 1 < h ? w : 0);
    for (int x = 0; x < W; x++) {
      float bx = clampf((x - 1.5f) / 4, 0, w - 1.001f), fx = bx - (int)bx, u = 2.f * x / W - 1;
      int i = (int)bx, j = i + 1 < w ? i + 1 : i;
      f4 b = mix(mix(b0[i], b0[j], F(fx)), mix(b1[i], b1[j], F(fx)), F(fy));
      u8 *p = frame + (y * W + x) * 4;
      seed = seed * 1664525u + 1013904223u;
      float n = ((seed >> 16) * (1 / 65536.f) - .5f) * grain;
      f4 c = (load(p) + b * kb) * (1 - .28f * (u * u + v * v) * (.4f + .6f * u * u)) + n;
      c = clamp((c + (255.f - c) * flash) * fade, 0, 255);
      p[0] = (u8)c[0]; p[1] = (u8)c[1]; p[2] = (u8)c[2]; p[3] = 255;
    }
  }
}
