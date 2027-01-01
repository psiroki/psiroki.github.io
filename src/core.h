/**
 * @file
 * What the city and the simulation offer to native code. The web version calls the same
 * functions as wasm exports. Pointers stay valid; their contents change with the next call.
 */
#pragma once
#include <stdint.h>

/** @name city.c
 * The city is made of chunks of 240 m. Positions are relative to the chunk's corner, which is at
 * (i * 240, j * 240). @{ */

/** Chooses the city. */
void set_seed(uint32_t s);
/** The hash behind every decision in the city. */
uint32_t hash(uint32_t p, uint32_t s);
/** Smooth noise from 0 to 1, a different one for every channel. MAP_GENERATION.md lists them. */
double field(int ch, double x, double y);
/** Generates a chunk. The functions below then return its parts, until the next call. */
void gen_chunk(int i, int j);
/** Boxes, 12 floats each: x y z kind | sx sy sz seed | r g b parameter. */
float *inst_ptr(void);
int inst_count(void);
/** Lights, 8 floats each: x y z radius | r g b type. */
float *light_ptr(void);
int light_count(void);
/** Roads, 5 floats each: axis (0 along x, 1 along z), centre, from, to, width. */
float *road_ptr(void);
int road_count(void);
/** Blocks, 5 floats each: x0 z0 x1 z1 kind. */
float *block_ptr(void);
int block_count(void);
/** Solid rectangles, 4 floats each: x0 z0 x1 z1. */
float *col_ptr(void);
int col_count(void);
/** The height of the chunk's tallest box. */
float max_height(void);
/** @} */

/** @name grid.c
 * Which lights reach which patch of street: 128 x 128 cells of 8 m. sim_add_chunk() fills it. @{ */

/** Empties the grid and puts its corner at (x, z). */
void grid_begin(double x, double z);
/** 8 light numbers per cell, strongest first, 65535 for none. */
uint16_t *grid_cells(void);
/** The lights, 8 floats each as in light_ptr(), up to 16384. Positions are relative to the corner. */
float *grid_lights(void);
int grid_count(void);
/** @} */

/** @name sim.c
 * The player's car and traffic. Forward is (cos h, sin h) in (x, z), and a larger h is further right. @{ */

/** Forgets all streets. What sim_add_chunk() adds next can be used at once. */
void sim_clear(void);
/** Starts a second set of streets. The car and traffic keep the current ones until sim_commit(). */
void sim_begin(void);
/** Switches to the set started with sim_begin(). */
void sim_commit(void);
/** Adds the streets and lights of a chunk, and if near is 1 also what the car can hit. */
void sim_add_chunk(int i, int j, int near);
/**
 * Advances the car and traffic.
 * @param dt seconds, split into steps of 1/120 s
 * @param gas,brake,hand 0 to 1
 * @param steer -1 left to 1 right
 */
void sim_step(double dt, double gas, double brake, double steer, double hand);
/** How deep the water is, 0 to 1. The ground shader draws the same puddles. */
double puddle(double x, double z);
/** How many cars there should be, up to 160. */
void traffic_want(int n);
/** 160 cars, 9 doubles each: x z heading speed brake kind (0 none, 1 car, 2 van) id knocked signal. */
double *traffic_ptr(void);
/** The player's car: x z heading vx vz turning steer roll pitch height spin slip wet impact speed, and a few more. */
double *car_ptr(void);
/**
 * Puts the car on the road nearest to (x, z).
 * @param fresh 0 keep the heading, 1 prefer an avenue, 2 take the nearest street however small
 */
void car_reset(double x, double z, int fresh);
/** Puts the car exactly at (x, z), standing still. */
void car_place(double x, double z, double h);
/** @} */
