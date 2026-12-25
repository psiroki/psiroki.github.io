#include "rt.h"
#define DECL(n) void setup_##n(void); f4 map_##n(V p); V shade_##n(V rd, f4 t);
DECL(advent) DECL(annunciation) DECL(road) DECL(gloria) DECL(nativity) DECL(magi) DECL(cathedral) DECL(finale)
void over_gloria(int, int);
Scene scenes[NSCENES] = {
  {0, setup_advent, map_advent, shade_advent, 0},
  {36, setup_annunciation, 0, shade_annunciation, 0},
  {56, setup_road, map_road, shade_road, 0},
  {76, setup_gloria, map_gloria, shade_gloria, over_gloria},
  {100, setup_nativity, map_nativity, shade_nativity, 0},
  {128, setup_magi, map_magi, shade_magi, 0},
  {144, setup_cathedral, map_cathedral, shade_cathedral, 0},
  {168, setup_finale, 0, shade_finale, 0},
};
