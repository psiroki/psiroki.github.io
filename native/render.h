// The native renderer, a port of web/js/renderer.js: change both together.
#pragma once
#include <stdint.h>

typedef struct {
  const char *name;
  int lights, taps, ripples;             // compiled into the shaders, see web/shaders.glsl
  float scale; int msaa; float mirror;   // 3D resolution of the screen, samples, mirror of the 3D resolution
  float view; int rain, splash, traffic;
  // For the speed test: leave out a pass, or use 32 instead of 64 bits per pixel.
  // plain and raw are compiled into the shaders too.
  int no_mirror, no_bloom, small, no_city, no_glow, plain, raw;
} Quality;
enum { Q_LOW, Q_MEDIUM, Q_HIGH, Q_ULTRA, QUALITIES };
extern const Quality QUALITY[QUALITIES];

typedef struct { double x, y, z; float yaw, pitch, roll, fov; } Cam;
typedef struct { double x, z; float h, brake, signal, knocked; int kind; const float *color; } Vehicle;    // kind: 1 car, 2 van
typedef struct { double x, z, y, h, vx, vz, speed, steer, roll, pitch, spin, slip, wet, impact; float brake; } Car;
typedef struct {
  Cam cam; double time; Car car;
  const Vehicle *traffic; int n_traffic;
  const float *halos; int n_halos;       // 8 floats each
  const float *puffs; int n_puffs;
  float fog[3], flash, vel[3], drops, fade;
  int lights, show_car;
} Frame;

void render_init(void);
void render_quality(const Quality *q);   // compiles shaders the first time a set of numbers is used
void render_scale(float scale);          // 3D resolution relative to the screen; starts at the quality's
void render_frame(const Frame *f, int width, int height);
void render_size(int *w, int *h);        // of the 3D picture
int render_bad_pixels(void);             // how many pixels of the 3D picture aren't valid colours

int render_has_chunk(int i, int j);
void render_add_chunk(int i, int j);     // takes what gen_chunk() just made
void render_keep_chunks(int (*keep)(int i, int j));
void render_grid(double ox, double oz);  // takes the light grid
