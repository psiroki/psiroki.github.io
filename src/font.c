// Uncial stroke font, "written" with a slanted broad nib.
#include "rt.h"
// Points are x,y digit pairs (y: baseline 2, top 8, ':' is 10). Two points make a
// line, more make a chain of quadratic curves. ' ' separates strokes, '|' glyphs.
static const char glyphs[] =
  "2872 45151312324263|1812 1858565525 2565636212|675848181512425263|"
  "481815124272757848 75791:|675848181512425263 1555|2820 2868 2555|"
  "675848181512426265 6545|1:12 1518487875 757362|1812|||1:12 1252|"
  "5852 5818151232 5898959272|1812 1872 7872|481815124272757848|1810 1868666414||"
  "1812 1858565525 2562|67583818161535656362322213|0868 383262|1811426274 7872|"
  "1842 4278||1872 7812|1845 7830";
static const char adv[] = "7667666710059776066677077";

typedef struct { float a, b, y, size; const char *s; } Line;
static const Line lines[] = {
#ifdef PREVIEW
  {0, 999, .03f, .026f, "LUX IN TENEBRIS"},
#else
  {8, 17, -.52f, .022f, "LUX IN TENEBRIS\nLUCET"},
  {40, 54.5f, -.80f, .019f, "AVE GRATIA PLENA"},
  {60, 74, -.82f, .017f, "ET TU BETHLEHEM EPHRATA"},
  {79, 88, -.82f, .021f, "GLORIA IN EXCELSIS DEO"},
  {89, 99, -.82f, .021f, "ET IN TERRA PAX HOMINIBUS"},
  {108, 124, -.80f, .018f, "ET VERBUM CARO FACTUM EST"},
  {131, 142.5f, -.84f, .018f, "AURUM THUS ET MYRRHAM"},
  {151, 165, -.80f, .019f, "VENITE ADOREMUS DOMINUM"},
  {169, 176, .02f, .018f, "NATUS EST VOBIS\nHODIE SALVATOR"},
  {177, 183, .0f, .019f, "SOLI DEO GLORIA\nMMXXVI"},
#endif
};
#define DROP (MAXH / 180) // shadow offset in pixels
static float cov[MAXW * MAXH];

static void stamp(float x, float y, float s) { // s: pixels per font unit
  const float c = .766f, n = .643f;            // 40 degree nib
  float hw = .62f * s, ht = fmax_(.13f * s, .35f), r = hw + 1;
  int a = (int)fmax_(y - r, 0), b = (int)fmin_(y + r + 1, H - 1);
  int p = (int)fmax_(x - r, 0), q = (int)fmin_(x + r + 1, W - 1);
  for (int j = a; j <= b; j++) for (int i = p; i <= q; i++) {
    float dx = i - x, dy = j - y;
    float u = __builtin_fabsf(dx * c - dy * n), v = __builtin_fabsf(dx * n + dy * c);
    float k = clampf(hw - u + .5f, 0, 1) * clampf(ht - v + .5f, 0, 1);
    if (k > cov[j * W + i]) cov[j * W + i] = k;
  }
}
static float width(const char *s) {
  float w = 0;
  for (; *s >= ' '; s++) w += *s == ' ' ? 5 : adv[*s - 'A'] - '0' + 1;
  return w;
}
void draw_text(void) {
  for (int li = 0; li < (int)(sizeof lines / sizeof *lines); li++) {
    const Line *l = lines + li;
    if (T < l->a || T > l->b) continue;
    __builtin_memset(cov, 0, sizeof cov);
    float s = fmin_(l->size, 3.1f / width(l->s)) * H * .5f, pen = (T - l->a) * 9; // letters written so far
    float y = H * .5f - l->y * H * .5f;
    const char *c = l->s;
    while (*c) {
      float x = W * .5f - width(c) * .5f * s;
      for (; *c >= ' '; c++) {
        if (*c == ' ') { x += 5 * s; continue; }
        const char *g = glyphs;
        for (int n = *c - 'A'; n; g++) n -= *g == '|';
        float done = pen--; if (done <= 0) goto blend;
        while (*g && *g != '|') {
          if (*g == ' ') { g++; continue; }
          float px = g[0] - '0', py = g[1] - '0'; g += 2;
          int first = 1;
          while (*g > ' ' && *g != '|') {
            float cx = g[0] - '0', cy = g[1] - '0', ex, ey;
            int line = first && (g[2] <= ' ' || g[2] == '|');
            if (line) ex = cx, ey = cy, cx = (px + ex) * .5f, cy = (py + ey) * .5f, g += 2;
            else ex = g[2] - '0', ey = g[3] - '0', g += 4;
            first = 0;
            int n = (int)(5 * s) + 2; float lim = done * n;
            for (int i = 0; i <= n && i < lim; i++) {
              float k = (float)i / n, m = 1 - k;
              stamp(x + (px * m * m + cx * 2 * k * m + ex * k * k) * s,
                    y - (py * m * m + cy * 2 * k * m + ey * k * k - 5) * s, s);
            }
            px = ex; py = ey;
          }
        }
        x += (adv[*c - 'A'] - '0' + 1) * s;
      }
      if (*c) c++;
      y += 13 * s;
    }
  blend:;
    float f = 1 - sstf(l->b - 1.2f, l->b, T);
    for (int j = DROP; j < H; j++) for (int i = DROP; i < W; i++) {
      float sh = cov[(j - DROP) * W + i - DROP], k = cov[j * W + i];
      if (sh + k <= 0) continue;
      f4 *p = acc + j * W + i;
      float sheen = 1.25f + .35f * sinf_((i + j) * 6.f / H - T * 2);
      *p = mix(*p * (1 - .85f * sh * f), (f4){1.5f, 1.0f, .42f, 0} * sheen, F(k * f));
    }
  }
}
