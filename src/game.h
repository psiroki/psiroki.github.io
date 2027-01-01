/**
 * @file
 * The game's rules, shared by the web and the native version: camera, fog, lightning, spray,
 * glows, echoes, and which chunks to load. The simulation of the car and traffic is in sim.c.
 *
 * Each frame: game_step() advances everything, stream_update() says whether chunks have to be
 * loaded, and the renderer then draws what game_state() describes.
 */
#pragma once
#include <stdint.h>

/** Where the picture is taken from. Angles in radians; yaw 0 looks along +x, pitch is up. */
typedef struct { double x, y, z, yaw, pitch, roll, fov; } Cam;

/** The player's car. Positions and speeds in metres and seconds, `h` is the heading. */
typedef struct {
  double x, z, y, h, vx, vz;
  double speed;                     /**< forward speed, negative in reverse */
  double steer, roll, pitch, spin;  /**< front wheels, body tilt, wheel rotation */
  double slip, wet;                 /**< 0 to 1: how much the tyres slide, how deep the puddle is */
  double impact;                    /**< strength of the latest collision, fading */
  double brake, gas;                /**< brake lights 0 or 1, accelerator 0 to 1 */
} Car;

/** One car or van in traffic. */
typedef struct {
  double x, z, h;
  double brake;                     /**< brake lights, 0 or 1 */
  double kind;                      /**< 1 car, 2 van */
  double knocked;                   /**< hit by the player, hazard lights on */
  double signal;                    /**< -1 left, 1 right */
  double color[3];
} Vehicle;

/** What the player asks for in this frame. */
typedef struct {
  double gas, brake, steer, hand;   /**< pedals 0 to 1, steering -1 to 1, handbrake 0 or 1 */
  double look_x, look_y, look_idle; /**< looking around: angles, and seconds since last touched. game_step() recentres them */
  double fly_ahead, fly_side, fly_up, fly_fast;   /**< only while flying: -1 to 1 each, and 0 or 1 */
} Controls;

/** What is wall on one side of the car, for echoes. */
typedef struct { double near; /**< 0 open to 1 walled in */ double dist; /**< metres */ } Wall;

/**
 * Everything the renderer, the sound and the HUD need to know about the current frame.
 * All doubles, because the web version reads it as one array: web/js/wasm.js lists the
 * members in this order.
 */
typedef struct {
  double time;
  Cam cam;
  Car car;
  double fog[3];
  double flash;                     /**< lightning, 0 to about .5 */
  double fade;                      /**< 0 black to 1, after a jump to another place */
  double drops;                     /**< water on the lens */
  double show_car;
  double flying;
  double mode;                      /**< camera: 0 behind, 1 further behind, 2 bonnet */
  double wind[3];                   /**< what the rain moves against: the speed of the camera */
  Wall walls[2];                    /**< left, right */
  double zone;                      /**< district name: first word * 16 + second word */
  double crash;                     /**< the car has just hit something this hard, else 0 */
  double thunder;                   /**< lightning has just struck, heard after this many seconds, else 0 */
  double vehicles, halos, puffs;    /**< how many of each, see below */
} Game;

/** Camera modes. */
enum { CAM_NEAR, CAM_FAR, CAM_BONNET, CAMERAS };

/** The current state. The pointer never changes. */
Game *game_state(void);
/** The name of the district in game_state()->zone, such as "Velvet Quarter". */
const char *game_zone_name(void);
/** How many doubles Game has, so that the web version can check its list of members. */
int game_size(void);
/** Write the player's wishes here before game_step(). */
Controls *game_controls(void);
/** game_state()->vehicles vehicles. */
Vehicle *game_vehicles(void);
/** Glows of traffic, 8 floats each: x y z radius (relative to the camera) | r g b type. */
float *game_halos(void);
/** Spray and sparks, 8 floats each: x y z radius (relative to the camera) | r g b opacity. */
float *game_puffs(void);

/** Seeds what differs between two drives: spray, sparks, shaking, lightning. Not the city. */
void game_shuffle(uint32_t seed);
/** How many cars and vans there should be around the player, up to 160. */
void game_want(int n);
/** Advances everything by dt seconds. */
void game_step(double dt);
/**
 * Puts the car on a road near (x, z). Load the chunks there first, with stream_reset() and
 * stream_update().
 * @param fresh as in car_reset()
 */
void game_go(double x, double z, int fresh);
/** Chooses a camera mode and stops flying. */
void game_camera(int mode);
/** Lets the camera fly freely from the given place. The car waits with its handbrake on. */
void game_fly(double x, double y, double z, double yaw, double pitch);
/** Back to the car. */
void game_land(void);

/** Makes the next stream_update() load everything again, after a jump or a change of view distance. */
void stream_reset(void);
/**
 * Loads the simulation's streets and the light grid around (x, z), if that is far enough from
 * the last time. The work is spread over several frames, except after stream_reset() or a jump:
 * call it in a loop every frame, until it returns 0.
 * @param view how far chunks are needed, in metres
 * @param all 1 to finish a load at once
 * @return n > 0: chunk number n - 1 of stream_chunks() has just been generated, and city.c still
 *   holds it, so the renderer can take it. -1: everything is in, so drop the chunks that aren't
 *   listed and take over the light grid. 0: nothing more to do in this frame.
 */
int stream_next(double x, double z, double view, int all);
/**
 * Does all of stream_next() at once, for when nothing is drawn.
 * @return the number of chunks that should now be loaded, or 0 if nothing has changed
 */
int stream_update(double x, double z, double view);
/** The chunks that should be loaded: i, j for each. */
int *stream_chunks(void);
int stream_count(void);
/** The corner of the light grid: x, z. */
double *stream_origin(void);

/** Forgets earlier measurements, after a change of quality. */
void adapt_reset(void);
/** Sets the lowest resolution adapt() may choose, relative to the screen's. 0.35 unless changed. */
void adapt_least(double resolution);
/**
 * Automatic resolution. Call it once per frame. It judges the median of 90 frames or 2 seconds,
 * so a single hitch never lowers the resolution.
 * @param ms how long the frame took
 * @param goal how long it should take at most, such as 1000 / 60
 * @param scale the current resolution relative to the quality level's
 * @param full the quality level's resolution relative to the screen's
 * @param may_lower 1 if the quality level may be lowered when the device is far too slow for it
 * @return the new scale, the same scale, or -1 to ask for the lower quality level
 */
double adapt(double ms, double goal, double scale, double full, int may_lower);
