// Everything the synth and the visuals must agree on. 120 BPM: 1 beat = .5 s, 1 bar = 2 s.
#pragma once
#include "simd.h"
constexpr float BAR = 2, BEAT = .5f, DURATION = 128;
constexpr float T_COPPER = 8, T_ROTO = 24, T_TUNNEL = 32, T_META = 40, T_GLENZ = 48, T_ROOM = 56,
                T_CITY = 64, T_TEMPLE = 88, T_CORE = 108, T_GREETS = 120, T_OFF = 126.6f;

// Is there a kick on this beat?
I bool kick_on(int beat) {
  int bar = beat >> 2;
  if (bar < 4 || (bar >= 28 && bar < 32) || bar >= 60) return false;
  if (bar >= 44 && bar < 52) return (beat & 1) == 0; // half-time in the temple
  return true;
}
// 1 at the hit, decaying to 0
I float kick_env(float t, float speed = 6) {
  int b = (int)(t / BEAT);
  return kick_on(b) ? expf_(-(t - b * BEAT) * speed) : 0;
}

// oldschool.cpp: screen coordinates, v in -1..1 (up), u in -16/9..16/9
v3 oldschool(f4 u, f4 v, float t, float scan);
f4 text(const char *s, f4 x, f4 y); // x,y in font pixels
// scenes3d.cpp
void setup3d(float t);
v3 modern(f4 u, f4 v, f4 &glow);
// main.cpp
extern int W, H;
extern u8 frame[];
