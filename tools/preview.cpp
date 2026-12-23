// Desktop harness: an autoplayer runs the real game code and writes frames as PPM.
//   preview shots <dir>            scripted screenshots of every screen and season
//   preview soak <first> <count>   play <count> seeded runs, print statistics
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/game.h"
#include "../src/gfx.h"

alignas(4) static uint16_t guarded[gfx::W * (gfx::H + 2)];
static uint16_t* fb = guarded + gfx::W;  // a guard row on each side

static void save(const char* dir, const char* name) {
  char path[512];
  snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  fprintf(f, "P6\n%d %d\n255\n", gfx::W, gfx::H);
  for (int i = 0; i < gfx::W * gfx::H; i++) {
    int r = fb[i] >> 11, g = fb[i] >> 5 & 63, b = fb[i] & 31;
    fputc(r * 255 / 31, f); fputc(g * 255 / 63, f); fputc(b * 255 / 31, f);
  }
  fclose(f);
}

// Reacts to the nearest hazard at a sensible distance.
static Input autoplay(const Game& g) {
  Input in;
  float v = g.speed();
  for (int i = 0; i < Game::kThings; i++) {
    const Thing& t = g.things()[i];
    float d = t.x - Game::kHogX;
    switch (t.kind) {
      case Kind::Stump: case Kind::Rock: case Kind::Thistle: case Kind::Puddle:
        if (d > 0 && d < v * 0.34f && !g.airborne()) in.jump = true;
        if (d > -10 && d < v * 0.34f && g.airborne()) in.jump = true;
        break;
      case Kind::Ivy: case Kind::Owl: case Kind::Leaves:
        if (d > -22 && d < 34) in.roll = true;
        break;
      default: break;
    }
  }
  return in;
}

int main(int argc, char** argv) {
  gfx::target(fb);
  const float dt = 1 / 60.0f;
  Input none, jump;
  jump.jump = true;
  if (argc >= 3 && !strcmp(argv[1], "shots")) {
    const char* dir = argv[2];
    Game g;
    g.begin(argc > 3 ? atoi(argv[3]) : 7, 1234);
    g.draw();
    for (int i = 0; i < 90; i++) g.update(dt, none);
    g.draw();
    save(dir, "00_title");
    g.update(dt, jump);
    char name[32];
    int n = 1;
    for (int i = 0; i < 60 * 130 && g.mode() == Mode::Play; i++) {
      g.update(dt, autoplay(g));
      if (i % 10 == 9) g.draw();
      if (i % 340 == 339) { snprintf(name, sizeof name, "%02d_play", n++); save(dir, name); }
    }
    Input p;
    p.pause = true;
    g.update(dt, p); g.draw(); save(dir, "90_pause");
    g.update(dt, none); g.update(dt, jump);
    for (int i = 0; i < 60 * 60 && g.mode() != Mode::Over; i++) g.update(dt, none);
    for (int i = 0; i < 80; i++) g.update(dt, none);
    g.draw();
    save(dir, "91_over");
    printf("score %d\n", g.score());
    return 0;
  }
  if (argc >= 4 && !strcmp(argv[1], "soak")) {
    int first = atoi(argv[2]), count = atoi(argv[3]);
    const int limit = 60 * 180;
    for (int s = first; s < first + count; s++) {
      Game g;
      g.begin(s * 7919 + 1, 0);
      g.draw();
      g.update(dt, none);
      g.update(dt, jump);
      g.update(dt, none);
      int i = 0;
      for (; i < limit && g.mode() == Mode::Play; i++) {
        g.update(dt, autoplay(g));
        if (i % 7 == 0) g.draw();
      }
      for (int k = 0; k < gfx::W; k++)
        if (guarded[k] || guarded[gfx::W * (gfx::H + 1) + k]) { printf("OUT OF BOUNDS WRITE\n"); return 1; }
      printf("seed %d: %.0fs score %d bumps %d speed %.0f%s\n", s, i / 60.0f, g.score(), g.bumps(), g.speed(), i == limit ? " (survived)" : "");
    }
    return 0;
  }
  puts("usage: preview shots <dir> [seed] | preview soak <first> <count>");
  return 2;
}
