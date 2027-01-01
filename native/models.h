/**
 * @file
 * Vehicle meshes, the same as in web/js/models.js: change both together.
 */
#pragma once

/** Triangles. 7 floats per vertex: x y z material nx ny nz. x is forward, y up, z right. */
typedef struct {
  float *v;
  int n;                            /**< floats in use */
  int room;                         /**< floats allocated */
} Mesh;
/** The player's car comes without wheels, which turn on their own. */
enum { M_PLAYER, M_CAR, M_VAN, M_WHEEL, MODELS };
/** Where the player's wheels go: x, and the side as 1 or -1. */
extern const float WHEELS[4][2];
/** Builds one of the models. Free out->v when done. */
void build_model(int which, Mesh *out);
