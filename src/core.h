// What the city and the simulation offer to native code. The web version calls the same
// functions as wasm exports. Pointers stay valid; their contents change with the next call.
#pragma once
#include <stdint.h>

// city.c: chunks of 240 m, positions relative to the chunk's corner
void set_seed(uint32_t s);
uint32_t hash(uint32_t p, uint32_t s);
double field(int ch, double x, double y);
void gen_chunk(int i, int j);
float *inst_ptr(void);  int inst_count(void);    // 12 each: x y z kind | sx sy sz seed | r g b param
float *light_ptr(void); int light_count(void);   // 8 each: x y z radius | r g b type
float *road_ptr(void);  int road_count(void);    // 5 each: axis centre lo hi width
float *block_ptr(void); int block_count(void);   // 5 each: x0 z0 x1 z1 kind
float *col_ptr(void);   int col_count(void);     // 4 each: x0 z0 x1 z1
float max_height(void);

// grid.c: the light grid, 128 x 128 cells of 8 m
void grid_begin(double x, double z);
uint16_t *grid_cells(void);                      // 8 light numbers per cell
float *grid_lights(void);                        // 8 each, up to 16384

// sim.c
void sim_clear(void);
void sim_add_chunk(int i, int j, int near);
void sim_step(double dt, double gas, double brake, double steer, double hand);
double puddle(double x, double z);
void traffic_want(int n);
double *traffic_ptr(void);                       // 160 cars, 9 each
double *car_ptr(void);                           // 20: x z h vx vz w steer roll pitch y spin slip wet impact speed ...
void car_reset(double x, double z, int fresh);   // 0 keep the heading, 1 prefer an avenue, 2 nearest street
void car_place(double x, double z, double h);
