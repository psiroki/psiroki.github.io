// Vehicle meshes, the same as web/js/models.js.
#pragma once
typedef struct { float *v; int n, room; } Mesh;       // n floats: x y z material nx ny nz per vertex
enum { M_PLAYER, M_CAR, M_VAN, M_WHEEL, MODELS };
extern const float WHEELS[4][2];                      // x, side
void build_model(int which, Mesh *out);               // free out->v when done
