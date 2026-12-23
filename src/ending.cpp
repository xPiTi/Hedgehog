// The Lantern Oak: the closing scene, reached from the last stop on the map.
// Everything on screen follows from modeTime_, so skipping ahead is just a jump in time.
#include <stdio.h>

#include "scene.h"

using namespace gfx;
using namespace scene;

// When each caption begins. The last beat is THE END.
static constexpr float kBeat[kEndingLines + 1] = {0, 4.5f, 10.6f, 14.5f, 19, 24, 29};
static constexpr float kFlight = 1.1f;
static constexpr float kStartled = 16.4f, kCalm = 18, kThrow = 19.6f, kEaten = 20.6f, kAsleep = 24.8f;
static constexpr float kOakX = 170, kStopX = 92;
static float launch(int i) { return 5 + i * 1.3f; }
static float ramp(float t, float from, float to) {
  t = clampf((t - from) / (to - from), 0, 1);
  return t * t * (3 - 2 * t);
}

void Game::stepEnding(bool jump, bool back) {
  const float t = modeTime_;
  auto now = [&](float at) { return t >= at && t - 1.0f / 60 < at; };
  for (int i = 0; i < kChapters; i++)
    if (now(launch(i) + kFlight)) {
      sfx(Sfx::Golden);
      float x, y;
      art::oakBranch(kOakX, kGround, i, x, y);
      for (int k = 0; k < 10; k++) emit(Bit::Spark, x, y, rnd(-80, 80), rnd(-80, 80), 0.5f);
    }
  if (now(kBeat[2])) {
    sfx(Sfx::Win);
    for (int k = 0; k < 30; k++) emit(Bit::Spark, kOakX, 50, rnd(-170, 170), rnd(-130, 130), rnd(0.4f, 0.9f));
  }
  if (t > kBeat[2] && irnd(24) == 0) emit(Bit::Leaf, kOakX + rnd(-55, 55), rnd(25, 60), rnd(-22, 4), 12, 4, irnd(4));
  if (now(kStartled)) sfx(Sfx::Jump);
  if (now(kThrow)) sfx(Sfx::Roll);
  if (now(kEaten)) sfx(Sfx::Food);
  if (now(kAsleep)) sfx(Sfx::Nap);

  if (back || (jump && t > kBeat[kEndingLines] + 0.5f)) {
    sfx(Sfx::Click);
    go(Mode::Map);
  } else if (jump) {
    for (float b : kBeat)
      if (b > t) {
        sfx(Sfx::Blip);
        modeTime_ = b - 0.001f;
        break;
      }
  }
}

int Game::endingTune() const { return modeTime_ < kBeat[2] ? 1 : 3; }

void Game::drawEnding() {
  const float t = modeTime_, bloom = ramp(t, kBeat[2], kBeat[2] + 1.2f);
  float lit[kChapters];
  int landed = 0;
  for (int i = 0; i < kChapters; i++) {
    lit[i] = ramp(t, launch(i) + kFlight, launch(i) + kFlight + 0.6f);
    landed += lit[i] > 0;
  }

  // A summer night that brightens as the Oak wakes
  pal = seasonPalette(3);
  const float dim = 0.72f - bloom * 0.42f;
  for (Col* c : {&pal.far, &pal.mid, &pal.bush, &pal.leafA, &pal.leafB, &pal.leafC, &pal.trunk, &pal.grass,
                 &pal.grassDark, &pal.dirt, &pal.dirtDark})
    *c = mix(*c, 0x10183C, dim);
  pal.skyTop = mix(0x080C24, 0x1A2256, bloom);
  pal.skyLow = mix(0x26365E, 0x7A6AA8, bloom);
  pal.sun = 0xF6F4E0;
  pal.night = 1;
  drawSky();
  drawHills();
  if (bloom > 0) glow(kOakX, 52, 100, 0xFFD890, bloom * (0.55f + 0.06f * fsin(t * 2)));
  drawGround();
  art::oak(kOakX, kGround, lit, t);
  drawParticles(false);

  const float hogX = -6 + (kStopX + 6) * clampf(t / kBeat[1], 0, 1);
  float dark = 0.8f * (1 - bloom) * (1 - landed * 0.12f);
  if (dark > 0.02f) lantern(hogX + 8, 90, 46, 165, 0x060818, dark);

  // The embers ride along, then fly up into the branches
  for (int i = 0; i < kChapters; i++) {
    float bx, by, a = t * 1.6f + i * PI_F / 2;
    art::oakBranch(kOakX, kGround, i, bx, by);
    float x = hogX - 3 + fcos(a) * 15, y = 78 + fsin(a) * 5, p = ramp(t, launch(i), launch(i) + kFlight);
    x += (bx - x) * p;
    y += (by - y) * p - fsin(p * PI_F) * 16;
    art::ember(x, y, 3.4f + p, kChapterList[i].season, time_ + i);
  }

  // Something shy comes out of the dark
  const bool asleep = t >= kAsleep;
  if (t > kBeat[3]) {
    float x = -34 + 82 * ramp(t, kBeat[3], kStartled) + 14 * ramp(t, kBeat[5], kAsleep);
    float hush = asleep ? fsin(t * 2) * 0.8f : 0;
    glow(x, kGround - 18, 34, 0x8A78E0, 0.45f);
    art::gloom(x, kGround + hush, time_, false, t > kEaten + 0.2f);
  }
  const float k = 1.15f;
  ellipse(hogX, kGround + 2, 15, 2.2f, 0, kInk, 0.45f);
  if (asleep) {
    art::sleepingHog(hogX + 2, kGround, k, t);
    for (int i = 0; i < 4; i++) {
      float z = fmodf(t * 0.4f + i * 0.25f, 1);
      text((int)((i & 1 ? 66 : hogX + 14) + z * 12 + fsin(z * 7) * 3), (int)(kGround - (i & 1 ? 38 : 20) - z * 26), "Z", 0xFFFFFF,
           z > 0.45f ? 2 : 1, 1 - z);
    }
  } else {
    art::HogPose p;
    float hop = clampf((t - kStartled) / 0.35f, 0, 1);
    p.gait = t < kBeat[1] ? t * 11 : 0.3f;
    p.scared = t > kStartled && t < kCalm;
    p.airborne = hop > 0 && hop < 1;
    p.blink = fmodf(t, 2.7f) < 0.13f;
    p.squash = t > kBeat[1] ? fsin(t * 3) * 0.03f : 0;
    const uint8_t apple = art::Apple;
    art::hog(hogX, kGround - fsin(hop * PI_F) * 14, k, p, &apple, t < kThrow ? 1 : 0);
  }
  if (t >= kThrow && t < kEaten) {  // one saved for the Gloom
    float p = (t - kThrow) / (kEaten - kThrow);
    art::food(art::Apple, hogX - 5 - p * 38, 87 + p * 10 - fsin(p * PI_F) * 26, 4);
  }
  for (int i = 0; i < 3; i++) {  // hearts
    float p = (t - kEaten - 0.3f - i * 0.8f) / 1.6f;
    if (p <= 0 || p >= 1) continue;
    float x = 58 + i * 9 + fsin(p * 6 + i) * 3, y = 72 - p * 30, a = clampf((1 - p) * 3, 0, 1);
    circle(x - 2.1f, y, 2.7f, 0xFF6A8A, a);
    circle(x + 2.1f, y, 2.7f, 0xFF6A8A, a);
    tri(x - 4.6f, y + 1, x + 4.6f, y + 1, x, y + 6, 0xFF6A8A, a);
  }
  drawParticles(true);
  float flash = t > kBeat[2] ? 1 - ramp(t, kBeat[2], kBeat[2] + 0.5f) : 0;
  if (flash > 0) rect(0, 0, W, H, 0xFFF4D0, flash * 0.7f);

  // Letterbox and caption
  rect(0, 0, W, 7, 0x0A0812);
  rect(0, 115, W, H - 115, 0x0A0812);
  if (t < kBeat[kEndingLines]) {
    int beat = 0;
    while (beat + 1 < kEndingLines && t >= kBeat[beat + 1]) beat++;
    char s[80];
    expandName(kEnding[beat], s, sizeof s, save_.name);
    float a = clampf((t - kBeat[beat]) * 3, 0, 1) * clampf((kBeat[beat + 1] - t) * 4, 0, 1);
    int size = proseWidth(s, -1, 2) <= W - 8 ? 2 : 1;
    prose((W - proseWidth(s, -1, size)) / 2, size == 2 ? 117 : 121, s, -1, mix(0x0A0812, kCream, a), size);
    return;
  }
  float in = ramp(t, kBeat[kEndingLines], kBeat[kEndingLines] + 0.7f);
  const char* end = "THE END";
  textLogo((W - textWidth(end, 4)) / 2, (int)(-34 + in * 52), end, 0xFFF3CF, 0xF2A24A, 0x35211C, 4);
  if (in >= 1) {
    int total = 0;
    for (uint8_t n : save_.stars) total += n;
    char s[24];
    snprintf(s, sizeof s, "%d/%d", total, kMissions * 3);
    int w = textWidth(s, 2);
    art::star(W / 2 - w / 2 - 6, 61, 8, kInk);
    art::star(W / 2 - w / 2 - 6, 61, 6.5f, kGold);
    textShadow(W / 2 - w / 2 + 6, 54, s, kCream, kInk, 2);
    if (fmodf(t, 1.2f) < 0.85f) textCenter(W / 2, 118, "SPACE: MAP", kCream, kInk, 2);
  }
}
