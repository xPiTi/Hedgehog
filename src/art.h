// Hand-drawn (in code) characters and props.
#pragma once
#include "gfx.h"

struct Palette {
  gfx::Col skyTop, skyLow, sun, far, mid, leafA, leafB, leafC, trunk, bush, grass, grassDark, dirt, dirtDark;
  float night;  // stars, moon
  float snow;   // snow caps
};

Palette seasonPalette(float season);  // 0 autumn, 1 winter, 2 spring, 3 summer; fractions blend

namespace art {

enum FoodType { Apple, Acorn, Blueberry, Strawberry, Mushroom, GoldenApple };

struct HogPose {
  float gait = 0;    // walk cycle, radians
  float squash = 0;  // >0 flattened, <0 stretched
  float tilt = 0;    // body angle, radians
  bool blink = false;
  bool airborne = false;
  bool limp = false;  // out cold: crossed eyes, tongue out, legs dangling
  bool scared = false;
};

// (x, y) is the point on the ground below the hedgehog.
void hog(float x, float y, float scale, const HogPose& pose, const uint8_t* carried, int carry);
void ball(float x, float y, float scale, float spin, const uint8_t* carried, int carry);

void sleepingHog(float x, float y, float scale, float time);

void food(int type, float x, float y, float r);
void stump(float x, float y, const Palette& p);
void rock(float x, float y, const Palette& p);
void thistle(float x, float y, const Palette& p, float time);
void puddle(float x, float y, const Palette& p, float time);
void ivy(float x, float bottom, const Palette& p, float time);
void owl(float x, float y, float time);
void leafPile(float x, float y, const Palette& p);
void toadstool(float x, float y, float squash);
void lanternPost(float x, float y, float time);
void ember(float x, float y, float r, int season, float time);
void star(float x, float y, float r, gfx::Col c);
void gloom(float x, float y, float time, bool eyesOnly, bool content = false);
// The Lantern Oak. lit: how awake each of its four boughs is, 0..1.
void oak(float x, float y, const float lit[4], float time);
void oakBranch(float x, float y, int i, float& bx, float& by);  // where an ember sits
void gloomFace(float x, float y, float scale, float open, float time);  // the Gloom, no longer hiding its teeth
void jaws(float open);  // the whole screen as a mouth: 1 wide open, 0 shut
void quill(float x, float y, float angle);

}  // namespace art
