// Writes chunks and a short drive from the native build, for native.mjs to compare with the wasm.
#include <stdio.h>
#include "core.h"
#include "game.h"

static void put(const float *p, int n, int width) { fwrite(&n, 4, 1, stdout); fwrite(p, 4, (size_t)n * width, stdout); }
static void chunk(int i, int j) {
  gen_chunk(i, j);
  put(inst_ptr(), inst_count(), 12); put(light_ptr(), light_count(), 8); put(road_ptr(), road_count(), 5);
  put(block_ptr(), block_count(), 5); put(col_ptr(), col_count(), 4);
}
int main(void) {
  static const int at[][2] = {{0, 0}, {20000000, -20000000}};
  for (int s = 0; s < 3; s++) {
    set_seed((uint32_t[]){1, 7, 99}[s]);
    for (int a = 0; a < 2; a++) for (int j = -6; j <= 6; j++) for (int i = -6; i <= 6; i++) chunk(at[a][0] + i, at[a][1] + j);
  }
  // Ten seconds of driving, with the steering swinging from side to side.
  set_seed(1); sim_clear(); grid_begin(-512, -512);
  for (int j = -4; j <= 4; j++) for (int i = -4; i <= 4; i++) sim_add_chunk(i, j, 1);
  car_reset(0, 0, 1);
  for (int k = 0; k < 600; k++) { sim_step(1.0 / 60, .6, 0, k / 60 % 2 ? .15 : -.15, 0); if (k % 60 == 59) fwrite(car_ptr(), 8, 20, stdout); }
  // The same with the game's rules on top, including a crash or two.
  game_shuffle(5); game_want(30); stream_reset(); stream_update(0, 0, 380); game_go(0, 0, 1);
  for (int k = 0; k < 600; k++) {
    *game_controls() = (Controls){.gas = .8, .steer = k / 60 % 2 ? .1 : -.1}; game_step(1.0 / 60);
    stream_update(game_state()->car.x, game_state()->car.z, 380);
    if (k % 60 == 59) fwrite(game_state(), 8, game_size(), stdout);
  }
  return 0;
}
