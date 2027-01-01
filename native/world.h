// The city around the player: streaming, the car and traffic as the renderer wants them, fog.
#pragma once
#include "render.h"

typedef struct { Frame f; Quality q; double refreshed[2]; int fresh; float fog_goal[3]; double since_fog; Vehicle traffic[160]; int fly; Cam fly_cam; } World;

void world_init(World *w, uint32_t seed);
void world_quality(World *w, const Quality *q);
void world_go(World *w, double x, double z, int fresh);              // see car_reset()
void world_step(World *w, double dt, double gas, double brake, double steer, double hand);
