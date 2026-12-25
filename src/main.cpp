#include "timeline.h"
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
constexpr int MAXW = 1280, MAXH = 720;
int W = 640, H = 360;
alignas(16) u8 frame[MAXW * MAXH * 4];

EXPORT(init) void init(int w, int h) { W = w < MAXW ? w & ~3 : MAXW; H = h < MAXH ? h : MAXH; }
EXPORT(frame_ptr) u8 *frame_ptr() { return frame; }
EXPORT(strip_ptr) u8 *strip_ptr(int y) { return frame + y * W * 4; }
EXPORT(duration) float duration() { return DURATION; }

// Draws rows y0..y1. A pure function of its arguments: no state survives between calls.
EXPORT(render) void render(float t, int y0, int y1) {
  bool old = t < T_ROOM || t >= T_GREETS;
  if (!old) setup3d(t);
  float s = 2.f / H;
  for (int y = y0; y < y1; y++) {
    int *out = (int *)(frame + y * W * 4);
    f4 v = F(1 - (y + .5f) * s);
    for (int x = 0; x < W; x += 4) {
      f4 u = ((f4){.5f, 1.5f, 2.5f, 3.5f} + (float)x - W * .5f) * s, glow;
      v3 c;
      if (old) {
        c = oldschool(u, v, t, 1);
        glow = sat(vmax(vmax(c.x, c.y), c.z) - .45f) * .8f;
      } else c = modern(u, v, glow);
      i4 r = toi(sat(c.x) * 255.f + .5f), g = toi(sat(c.y) * 255.f + .5f), b = toi(sat(c.z) * 255.f + .5f),
         a = toi(sat(glow) * 255.f + .5f);
      *(i4 *)(out + x) = r | g << 8 | b << 16 | a << 24;
    }
  }
}
