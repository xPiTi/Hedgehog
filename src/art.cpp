#include "art.h"

using namespace gfx;

static const Palette kSeasons[4] = {
    // Autumn: golden sunset
    {0x5B6FAE, 0xFFCB8C, 0xFFF0B8, 0xDCA48E, 0xB9735E, 0xE27A30, 0xBE4526, 0xF6B541, 0x573630, 0x7E4636,
     0xDDAA45, 0x9A6E2C, 0x6E4530, 0x523122, 0, 0},
    // Winter: moonlit night
    {0x121A42, 0x6488C2, 0xF6F4E0, 0x5470AA, 0x3D5389, 0x7FA6CF, 0x5478A8, 0xB4D4EC, 0x272C4C, 0x4A6696,
     0xF0F7FF, 0xB2CAE8, 0x4C587E, 0x394365, 1, 1},
    // Spring: pink dawn
    {0x78B4EA, 0xFFDDE2, 0xFFF6DC, 0xBAC4E6, 0x93C3A0, 0xF59DBE, 0xDB739F, 0xFFCFDF, 0x64454A, 0x63AC68,
     0x98DC5C, 0x559F48, 0x8A5E44, 0x6B4734, 0, 0},
    // Summer: bright day
    {0x2A88DE, 0xC2EEFF, 0xFFFBD0, 0x8AC2DE, 0x5BAE80, 0x4CA640, 0x2B7A38, 0x8CD04C, 0x65432F, 0x3A8C46,
     0xA6E040, 0x559E2E, 0x966442, 0x74492F, 0, 0},
};

Palette seasonPalette(float s) {
  int i = (int)floorf(s);
  float t = s - i;
  const Palette &a = kSeasons[i & 3], &b = kSeasons[(i + 1) & 3];
  if (t <= 0) return a;
  Palette p;
#define MIX(f) p.f = mix(a.f, b.f, t)
  MIX(skyTop); MIX(skyLow); MIX(sun); MIX(far); MIX(mid); MIX(leafA); MIX(leafB); MIX(leafC);
  MIX(trunk); MIX(bush); MIX(grass); MIX(grassDark); MIX(dirt); MIX(dirtDark);
#undef MIX
  p.night = a.night + (b.night - a.night) * t;
  p.snow = a.snow + (b.snow - a.snow) * t;
  return p;
}

namespace art {

static const Col kSpineDark = 0x35211C;
static const Col kSpineMid = 0x6B4630;
static const Col kSpineTip = 0xD9B384;
static const Col kFace = 0xF6D9AE;
static const Col kFaceShade = 0xDDB283;
static const Col kInk = 0x1C1214;

// Maps hedgehog-local coordinates (facing right, y up is negative) to the screen.
struct Xf {
  float x, y, sx, sy, ca, sa, s;
  Xf(float px, float py, float scale, float squash, float tilt)
      : x(px), y(py), sx(scale * (1 + squash * 0.5f)), sy(scale * (1 - squash)), ca(fcos(tilt)), sa(fsin(tilt)), s(scale) {}
  float X(float u, float v) const { return x + u * sx * ca - (v + 9) * sy * sa; }
  float Y(float u, float v) const { return y + u * sx * sa + (v + 9) * sy * ca - 9 * sy; }
};

void hog(float px, float py, float k, const HogPose& pose, const uint8_t* carried, int carry) {
  float bob = pose.airborne || pose.limp ? 0 : fabsf(fsin(pose.gait)) * 1.2f;
  Xf t(px, py - bob * k, k, pose.squash, pose.tilt);
  auto dot = [&](float u, float v, float r, Col c, float a = 1) { circle(t.X(u, v), t.Y(u, v), r * k, c, a); };
  auto stroke = [&](float u0, float v0, float u1, float v1, float r0, float r1, Col c) {
    line(t.X(u0, v0), t.Y(u0, v0), t.X(u1, v1), t.Y(u1, v1), r0 * k, r1 * k, c);
  };
  auto leg = [&](float u, float phase, Col c) {
    float sw = pose.airborne ? (u > 0 ? 3.0f : -3.0f) : fsin(pose.gait + phase) * 2.6f;
    float up = pose.airborne ? -1.2f : fmaxf(0, fcos(pose.gait + phase)) * -1.8f;
    if (pose.limp) {
      sw = (u > 0 ? 1.6f : -1.6f) + fsin(pose.gait + phase) * 1.3f;
      up = 0.6f;
    }
    stroke(u, -4, u + sw, -0.8f + up + bob, 1.6f, 1.4f, c);
    stroke(u + sw, -0.8f + up + bob, u + sw + 1.4f, -0.7f + up + bob, 1.2f, 1.0f, c);
  };

  leg(-5, PI_F, 0x9A6B4C);
  leg(5, PI_F, 0x9A6B4C);

  // Spiky silhouette: quills fan from the rump over the back to the brow.
  for (int i = 0; i < 15; i++) {
    float a = 2.72f + i * 0.243f;  // from rear-low, over the top, to the front
    float c = fcos(a), s = fsin(a);
    float sway = fsin(pose.gait * 2 + i) * 0.4f;
    stroke(-2 + c * 9.5f, -9.5f + s * 7.5f, -3.6f + c * 15 + sway, -9.5f + s * 12.2f, 2.3f, 0.35f, kSpineDark);
  }
  ellipse(t.X(-2, -9), t.Y(-2, -9), 12 * t.sx, 8.6f * t.sy, pose.tilt, kSpineDark);
  // Belly and head
  ellipse(t.X(1, -5.2f), t.Y(1, -5.2f), 9.5f * t.sx, 4.4f * t.sy, pose.tilt, kFaceShade);
  dot(8.2f, -7.6f, 5.4f, kFace);
  stroke(9, -6.6f, 16, -5.2f, 4.0f, 1.5f, kFace);
  // Coat with rows of light quill tips
  ellipse(t.X(-2.6f, -10), t.Y(-2.6f, -10), 10.4f * t.sx, 7.2f * t.sy, pose.tilt, kSpineMid);
  static const float rows[3][3] = {{9.0f, 6.0f, 9}, {5.8f, 3.6f, 6}, {2.2f, 1.0f, 3}};
  for (int r = 0; r < 3; r++) {
    int n = (int)rows[r][2];
    for (int i = 0; i < n; i++) {
      float a = 2.95f + (i + (r & 1) * 0.5f) * (3.5f / n);
      float u = -2.4f + fcos(a) * rows[r][0], v = -10 + fsin(a) * rows[r][1];
      stroke(u, v, u - 1.6f + fcos(a) * 1.4f, v + fsin(a) * 2.0f, 0.75f, 0.2f, kSpineTip);
    }
  }
  // Ear, cheek, eye, nose
  dot(4.6f, -12.4f, 2.6f, 0x8A5A40);
  dot(4.9f, -12.1f, 1.5f, 0xE9A08C);
  dot(8.4f, -5.4f, 1.6f, 0xF08C7C, 0.55f);
  if (pose.limp) {
    stroke(9.2f, -10.8f, 12.6f, -7.4f, 0.6f, 0.6f, kInk);
    stroke(12.6f, -10.8f, 9.2f, -7.4f, 0.6f, 0.6f, kInk);
  } else if (pose.scared) {
    dot(10.6f, -9.4f, 3.3f, kInk);
    dot(10.6f, -9.4f, 2.7f, 0xFFFFFF);
    dot(10.1f, -9.3f, 0.95f, kInk);
  } else if (pose.blink) stroke(9.4f, -8.8f, 12, -8.6f, 0.45f, 0.45f, kInk);
  else {
    dot(10.8f, -9, 1.65f, kInk);
    dot(11.4f, -9.7f, 0.6f, 0xFFFFFF);
  }
  dot(17, -5.6f, 1.75f, kInk);
  dot(16.7f, -6.3f, 0.5f, 0xA9A0A8);
  stroke(12, -3.2f, 13.8f, -3.3f, 0.35f, 0.35f, 0x8A5540);
  if (pose.limp) stroke(13, -3.2f, 14.6f, -0.4f, 1.2f, 1.5f, 0xE8607A);
  if (pose.scared) dot(13, -3, 1.5f, 0x5A1A20);

  leg(-7, 0, 0xC98F66);
  leg(4, 0, 0xC98F66);

  static const float slot[5][2] = {{-4, -20}, {-10.5f, -17.5f}, {2, -18.5f}, {-14.5f, -12.5f}, {-7, -24.5f}};
  for (int i = 0; i < carry; i++) food(carried[i], t.X(slot[i][0], slot[i][1]), t.Y(slot[i][0], slot[i][1]), 3.3f * k);
}

void ball(float x, float y, float k, float spin, const uint8_t* carried, int carry) {
  float cy = y - 8 * k;
  for (int i = 0; i < 16; i++) {
    float a = spin + i * (2 * PI_F / 16);
    float b = a - 0.18f;  // quills lean back against the spin
    line(x + fcos(a) * 6 * k, cy + fsin(a) * 6 * k, x + fcos(b) * 10.6f * k, cy + fsin(b) * 10.6f * k, 1.9f * k,
         0.3f * k, kSpineDark);
  }
  circle(x, cy, 7.8f * k, kSpineDark);
  circle(x, cy, 6.6f * k, kSpineMid);
  for (int ring = 0; ring < 2; ring++) {
    int n = ring ? 5 : 9;
    float r = (ring ? 2.4f : 5.2f) * k;
    for (int i = 0; i < n; i++) {
      float a = spin + i * (2 * PI_F / n) + ring;
      line(x + fcos(a) * r, cy + fsin(a) * r, x + fcos(a - 0.15f) * (r + 2.2f * k), cy + fsin(a - 0.15f) * (r + 2.2f * k),
           0.75f * k, 0.2f * k, kSpineTip);
    }
  }
  // A tucked-in nose makes the spin readable.
  float a = spin + 0.5f;
  circle(x + fcos(a) * 4.6f * k, cy + fsin(a) * 4.6f * k, 2.7f * k, kFace);
  circle(x + fcos(a) * 6.4f * k, cy + fsin(a) * 6.4f * k, 1.3f * k, kInk);
  for (int i = 0; i < carry; i++) {
    float b = spin + 1.6f + i * 1.05f;
    food(carried[i], x + fcos(b) * 9 * k, cy + fsin(b) * 9 * k, 2.8f * k);
  }
}

void sleepingHog(float x, float y, float k, float time) {
  float br = 1 + fsin(time * 2) * 0.03f;
  for (int i = 0; i < 17; i++) {
    float a = PI_F * 0.94f + i * (PI_F * 1.12f / 16);
    line(x + fcos(a) * 9 * k, y - 6 * k + fsin(a) * 6 * k, x + fcos(a) * 14.5f * k * br,
         y - 6 * k + fsin(a) * 11.5f * k * br, 2.3f * k, 0.3f * k, kSpineDark);
  }
  ellipse(x, y - 6.5f * k, 11.5f * k, 7.5f * k * br, 0, kSpineDark);
  ellipse(x - k, y - 7.3f * k, 10 * k, 6 * k * br, 0, kSpineMid);
  for (int r = 0; r < 2; r++)
    for (int i = 0; i < 7 - r * 2; i++) {
      float a = 3.35f + i * (r ? 0.62f : 0.45f), q = r ? 4.5f : 8;
      float u = x + (fcos(a) * q - 1) * k, v = y + (-6.5f + fsin(a) * q * 0.62f) * k;
      line(u, v, u + fcos(a) * 1.6f * k, v + fsin(a) * 2 * k, 0.75f * k, 0.2f * k, kSpineTip);
    }
  ellipse(x + 7 * k, y - 4 * k, 5.4f * k, 3.8f * k, 0.15f, kFace);
  line(x + 8 * k, y - 3.6f * k, x + 12.5f * k, y - 2.4f * k, 2.6f * k, 1.3f * k, kFace);
  circle(x + 13.4f * k, y - 2.7f * k, 1.6f * k, kInk);
  line(x + 7.4f * k, y - 5 * k, x + 10 * k, y - 4.6f * k, 0.5f * k, 0.5f * k, kInk);
  circle(x + 6.6f * k, y - 2.8f * k, 1.4f * k, 0xF08C7C, 0.6f);
  circle(x + 3 * k, y - 8 * k, 2.4f * k, 0x8A5A40);
  circle(x + 3.3f * k, y - 7.7f * k, 1.4f * k, 0xE9A08C);
}

void food(int type, float x, float y, float r) {
  switch (type) {
    case Acorn:
      ellipse(x, y + r * 0.25f, r * 0.8f, r * 1.05f, 0, 0x6A3A1C);
      ellipse(x, y + r * 0.25f, r * 0.62f, r * 0.88f, 0, 0xD58A3C);
      circle(x - r * 0.2f, y + r * 0.2f, r * 0.22f, 0xFFD08A);
      ellipse(x, y - r * 0.45f, r, r * 0.52f, 0, 0x6B4526);
      line(x, y - r * 0.8f, x + r * 0.2f, y - r * 1.3f, r * 0.14f, r * 0.14f, 0x4A2E1A);
      break;
    case Blueberry:
      circle(x, y, r, 0x232B66);
      circle(x, y, r * 0.8f, 0x4F63C8);
      circle(x - r * 0.3f, y - r * 0.25f, r * 0.28f, 0xB5C4FF);
      circle(x + r * 0.2f, y - r * 0.5f, r * 0.28f, 0x232B66);
      break;
    case Strawberry:
      line(x, y - r * 0.3f, x, y + r * 0.7f, r * 0.95f, r * 0.3f, 0x8C1626);
      line(x, y - r * 0.25f, x, y + r * 0.55f, r * 0.75f, r * 0.25f, 0xF03E48);
      circle(x - r * 0.3f, y - r * 0.1f, r * 0.15f, 0xFFE08A);
      circle(x + r * 0.3f, y + r * 0.05f, r * 0.15f, 0xFFE08A);
      line(x - r * 0.7f, y - r * 0.9f, x + r * 0.7f, y - r * 0.9f, r * 0.24f, r * 0.24f, 0x55B045);
      line(x, y - r * 0.9f, x, y - r * 1.4f, r * 0.15f, r * 0.15f, 0x55B045);
      break;
    case Mushroom:
      line(x, y, x, y + r * 0.7f, r * 0.42f, r * 0.5f, 0xF3E3C8);
      ellipse(x, y - r * 0.2f, r * 1.1f, r * 0.8f, 0, 0x6E3F22);
      ellipse(x, y - r * 0.28f, r * 0.9f, r * 0.6f, 0, 0xB9743F);
      circle(x - r * 0.35f, y - r * 0.45f, r * 0.22f, 0xEBBE8A);
      break;
    default: {
      bool g = type == GoldenApple;
      circle(x, y, r, g ? 0x9A5A10 : 0x7E1420);
      circle(x, y, r * 0.82f, g ? 0xFFC62E : 0xE83A3A);
      circle(x - r * 0.32f, y - r * 0.28f, r * 0.27f, g ? 0xFFF6C0 : 0xFFB3A6);
      line(x, y - r * 0.8f, x + r * 0.15f, y - r * 1.4f, r * 0.16f, r * 0.12f, 0x4A2E1A);
      ellipse(x + r * 0.6f, y - r * 1.15f, r * 0.5f, r * 0.24f, -0.4f, 0x6CC24A);
    }
  }
}

void stump(float x, float y, const Palette& p) {
  Col bark = 0x7A4E34, dark = 0x3E251C, wood = 0xE8BF86;
  line(x - 5, y, x - 9.5f, y + 1, 3, 1.4f, dark);
  line(x + 5, y, x + 9.5f, y + 1, 3, 1.4f, dark);
  rect((int)x - 8, (int)y - 12, 17, 14, dark);
  rect((int)x - 7, (int)y - 12, 15, 13, bark);
  rect((int)x - 4, (int)y - 8, 1, 7, dark, 0.6f);
  rect((int)x + 1, (int)y - 7, 1, 8, dark, 0.6f);
  rect((int)x + 5, (int)y - 9, 1, 6, dark, 0.6f);
  ellipse(x, y - 12, 8.6f, 3.4f, 0, dark);
  ellipse(x, y - 12.4f, 7.4f, 2.5f, 0, mix(wood, 0xFFFFFF, p.snow * 0.9f));
  ellipse(x, y - 12.4f, 4, 1.3f, 0, 0xB98552, 1 - p.snow);
  ellipse(x, y - 12.4f, 2.4f, 0.7f, 0, wood, 1 - p.snow);
  ellipse(x + 9, y - 7, 2, 1.2f, 0.5f, 0x7DBB4A, 1 - p.snow);
}

void rock(float x, float y, const Palette& p) {
  Col dark = 0x33333F, body = 0x7C7F90, hi = 0xB4B8C6;
  ellipse(x - 1, y - 4, 10.5f, 7.5f, 0, dark);
  ellipse(x + 5, y - 2.5f, 7, 5, 0, dark);
  ellipse(x + 5, y - 2.5f, 5.8f, 3.9f, 0, 0x636678);
  ellipse(x - 1, y - 4, 9.2f, 6.2f, 0, body);
  ellipse(x - 3, y - 6.5f, 5, 2.5f, -0.3f, mix(hi, 0xFFFFFF, p.snow));
  line(x + 1, y - 5, x + 3, y - 1, 0.5f, 0.3f, dark);
  rect((int)x - 12, (int)y + 2, 26, 3, p.grass);
}

void thistle(float x, float y, const Palette& p, float time) {
  float sw = fsin(time * 2 + x * 0.02f) * 0.8f;
  Col stem = mix(0x3C7A3E, 0x5A8A92, p.snow), dark = 0x1E4030;
  for (int i = -1; i <= 1; i++) {
    float tx = x + i * 6 + sw, ty = y - (i ? 10 : 16);
    line(x + i * 2, y + 1, tx, ty, 1.7f, 1.4f, dark);
    line(x + i * 2, y + 1, tx, ty, 0.8f, 0.6f, stem);
  }
  for (int i = 0; i < 4; i++) {
    float s = i & 1 ? 1.0f : -1.0f, ly = y - 1 - i * 2.6f;
    tri(x, ly - 2, x, ly + 2, x + s * 8, ly - 4, dark);
    tri(x, ly - 1, x, ly + 1, x + s * 6, ly - 3, stem);
  }
  for (int i = -1; i <= 1; i++) {
    float tx = x + i * 6 + sw, ty = y - (i ? 10 : 16);
    for (int q = -2; q <= 2; q++) line(tx, ty, tx + q * 1.7f, ty - 5 + (q < 0 ? -q : q) * 0.7f, 1.1f, 0.4f, 0x8E2C8C);
    for (int q = -1; q <= 1; q++) line(tx, ty - 1, tx + q * 1.5f, ty - 4.4f, 0.6f, 0.3f, 0xF07CE0);
    circle(tx, ty, 2.7f, dark);
    circle(tx, ty, 1.7f, stem);
  }
}

void puddle(float x, float y, const Palette& p, float time) {
  Col water = mix(0x3E8FD0, p.skyLow, 0.25f);
  ellipse(x, y + 4, 18, 5, 0, p.dirtDark);
  ellipse(x, y + 4.4f, 16.6f, 4, 0, mix(water, 0x1E4A80, 0.45f));
  ellipse(x, y + 5, 14.5f, 2.8f, 0, water);
  float w = fsin(time * 3) * 2;
  line(x - 8 + w, y + 4, x - 1 + w, y + 4, 0.5f, 0.5f, 0xFFFFFF, 0.8f);
  line(x + 3 - w, y + 6, x + 8 - w, y + 6, 0.5f, 0.5f, 0xFFFFFF, 0.6f);
}

void ivy(float x, float bottom, const Palette& p, float time) {
  Col dark = mix(0x17351F, 0x24406A, p.snow), a = mix(0x2F6B34, 0x4C7CAE, p.snow), b = mix(0x5FA046, 0xB9DDF2, p.snow);
  float sw = fsin(time * 1.6f) * 1.5f;
  int n = 0;
  for (float y = -4; y < bottom - 6; y += 8.5f, n++) {
    float off = (n & 1 ? 4 : -4) + sw * y / bottom;
    circle(x + off, y, 9.5f, dark);
  }
  float tx = x + sw;
  for (int i = -1; i <= 1; i++) tri(tx + i * 6 - 3.5f, bottom - 9, tx + i * 6 + 3.5f, bottom - 9, tx + i * 6, bottom, dark);
  n = 0;
  for (float y = -4; y < bottom - 6; y += 8.5f, n++) {
    float off = (n & 1 ? 4 : -4) + sw * y / bottom;
    circle(x + off, y - 0.5f, 7.6f, a);
    ellipse(x + off - 3, y - 2.5f, 3, 1.7f, 0.6f, b);
    ellipse(x + off + 3, y + 1, 2.6f, 1.5f, -0.6f, b);
  }
  // Warning berries at the tip
  circle(tx - 6, bottom - 8, 2, 0xE8353F);
  circle(tx, bottom - 6, 2.2f, 0xE8353F);
  circle(tx + 6, bottom - 8, 2, 0xE8353F);
  circle(tx - 0.6f, bottom - 6.7f, 0.6f, 0xFFD0C8);
}

void owl(float x, float y, float time) {
  float f = fsin(time * 11);
  Col dark = 0x3A2A30, body = 0x9C7350, wing = 0x74523E, pale = 0xF2DDB8;
  float wy = -8 * f;
  tri(x - 1, y - 4, x + 9, y - 2, x + 15, y - 3 + wy, dark);
  tri(x + 1, y - 3, x + 8, y - 2, x + 13, y - 3 + wy, wing);
  line(x + 5, y, x + 11, y + 1, 3.5f, 1.8f, dark);
  ellipse(x, y, 9, 7.6f, 0.1f, dark);
  ellipse(x, y, 7.8f, 6.4f, 0.1f, body);
  ellipse(x - 1, y + 2.6f, 5.4f, 3.4f, 0, pale);
  tri(x - 9, y - 9, x - 7, y - 3, x - 3, y - 5, dark);
  tri(x + 3, y - 10, x - 2, y - 5, x + 3, y - 3, dark);
  circle(x - 5.6f, y - 2, 3.4f, pale);
  circle(x + 0.8f, y - 2.4f, 3.4f, pale);
  circle(x - 5.8f, y - 2, 2.3f, 0xFFB42E);
  circle(x + 0.4f, y - 2.4f, 2.3f, 0xFFB42E);
  circle(x - 6.2f, y - 1.8f, 1.2f, kInk);
  circle(x, y - 2.2f, 1.2f, kInk);
  tri(x - 4, y - 0.5f, x - 1.4f, y - 0.5f, x - 3, y + 2.8f, 0xF08A24);
  tri(x + 1, y - 1, x + 8, y - 1, x + 11, y + 2 + wy * 1.2f, dark);
  tri(x + 2, y, x + 7, y, x + 9.5f, y + 1 + wy * 1.1f, 0xB98A62);
}

void leafPile(float x, float y, const Palette& p) {
  Col c[3] = {p.leafA, p.leafB, p.leafC};
  Col dark = mix(p.leafB, 0x201018, 0.5f);
  ellipse(x, y - 2, 15, 9, 0, dark);
  rect((int)x - 15, (int)y - 1, 31, 3, dark);
  for (int i = 0; i < 24; i++) {
    float u = ((i * 37) % 27) - 13.0f;
    float h = 9 * sqrtf(fmaxf(0, 1 - u * u / 196));
    float v = ((i * 53) % 17) / 16.0f;
    ellipse(x + u, y + 0.5f - v * h, 3, 1.7f, i * 1.3f, c[i % 3]);
  }
}

void toadstool(float x, float y, float q) {
  float h = 11 * (1 - q * 0.45f), w = 11 * (1 + q * 0.25f);
  line(x, y + 1, x, y - h + 2, 4.4f, 3.4f, 0x5A3A36);
  line(x, y + 1, x, y - h + 2, 3.3f, 2.4f, 0xFFF0DA);
  ellipse(x, y - h, w, 6.2f, 0, 0x5E1420);
  ellipse(x, y - h - 0.4f, w - 1.3f, 5, 0, 0xE8343C);
  ellipse(x, y - h + 3.4f, w - 3, 1.7f, 0, 0xF7D9BE);
  ellipse(x - 5, y - h - 1.2f, 2.1f, 1.4f, -0.3f, 0xFFFFFF);
  ellipse(x + 1, y - h - 3, 2.4f, 1.4f, 0, 0xFFFFFF);
  ellipse(x + 6.4f, y - h - 0.6f, 1.6f, 1.2f, 0.3f, 0xFFFFFF);
}

void lanternPost(float x, float y, float time) {
  line(x, y + 2, x, y - 34, 2.4f, 2.2f, 0x33211C);
  line(x, y + 1, x, y - 33, 1.3f, 1.1f, 0x8A5A3C);
  line(x, y - 33, x + 11, y - 35, 1.8f, 1.4f, 0x33211C);
  float s = fsin(time * 2.4f) * 1.2f;
  line(x + 10, y - 34, x + 10 + s, y - 28, 0.6f, 0.6f, 0x33211C);
  glow(x + 10 + s, y - 23, 24, 0xFFD070, 0.8f);
  roundRect((int)(x + 5 + s), (int)y - 29, 11, 13, 3, 0x33211C);
  roundRect((int)(x + 7 + s), (int)y - 27, 7, 9, 2, 0xFFD24A);
  circle(x + 10 + s, y - 22.5f, 2, 0xFFFFE8);
}

void ember(float x, float y, float r, int season, float time) {
  static const Col outer[4] = {0xE8501E, 0x3F8FE8, 0xE8559A, 0xF0A010}, inner[4] = {0xFFD060, 0xD4F2FF, 0xFFE0EE, 0xFFF8B0};
  float f = fsin(time * 7) * 0.12f + 1;
  glow(x, y, r * 2.6f, outer[season], 0.7f);
  tri(x - r * 0.85f, y - r * 0.2f, x + r * 0.85f, y - r * 0.2f, x + fsin(time * 5) * r * 0.25f, y - r * 1.9f * f, outer[season]);
  circle(x, y + r * 0.1f, r, outer[season]);
  circle(x, y + r * 0.3f, r * 0.55f, inner[season]);
}

void star(float x, float y, float r, Col c) {
  // Five arms whose bases overlap in the middle, so there are no seams.
  const float w = r * 0.42f;
  for (int i = 0; i < 5; i++) {
    float a = i * 2 * PI_F / 5, u = fsin(a), v = -fcos(a);
    tri(x + u * r, y + v * r, x - v * w, y + u * w, x + v * w, y - u * w, c);
  }
}

void gloom(float x, float y, float time, bool eyesOnly, bool content) {
  if (!eyesOnly) {
    for (int i = 0; i < 9; i++) {
      float a = i * 0.7f + time * (i & 1 ? 0.9f : -0.7f);
      circle(x + fcos(a) * 13 - 4, y - 19 + fsin(a) * 11, 10 + fsin(time * 3 + i) * 2, 0x2A1E46, 0.75f);
    }
    for (int i = 0; i < 4; i++) line(x - 6, y - 14 + i * 4, x - 26 - fsin(time * 5 + i) * 6, y - 22 + i * 7, 5, 0.5f, 0x2A1E46, 0.7f);
    circle(x, y - 19, 15, 0x17102C);
    circle(x - 3, y - 9, 11, 0x17102C);
  }
  bool blink = fsin(time * 1.3f) > 0.98f;
  for (int i = 0; i < 2; i++) {
    float ex = x + 1 + i * 9.0f;
    if (content) {  // eyes shut in a smile
      line(ex - 2.6f, y - 19, ex, y - 21.4f, 0.8f, 0.8f, 0xF2ECFF);
      line(ex, y - 21.4f, ex + 2.6f, y - 19, 0.8f, 0.8f, 0xF2ECFF);
    } else if (blink) line(ex - 2, y - 20, ex + 2, y - 20, 0.6f, 0.6f, 0xE8E0FF);
    else {
      ellipse(ex, y - 20, 2.9f, 4, 0, 0xF2ECFF);
      circle(ex + 1.1f, y - 19.4f, 1.6f, 0x17102C);
    }
  }
}

static const float kBough[4][2] = {{-38, -50}, {-19, -78}, {19, -78}, {38, -50}};

void oakBranch(float x, float y, int i, float& bx, float& by) {
  bx = x + kBough[i][0];
  by = y + kBough[i][1] + 3;
}

void oak(float x, float y, const float lit[4], float time) {
  float all = (lit[0] + lit[1] + lit[2] + lit[3]) / 4;
  Col edge = mix(0x120E1C, 0x33211C, all), bark = mix(0x2C2838, 0x7A5238, all), light = mix(0x3C384C, 0xB07C50, all);
  for (int s = -1; s <= 1; s += 2) {
    line(x + s * 5, y - 6, x + s * 21, y + 2, 6, 1.5f, edge);
    line(x, y - 32, x + s * 36, y - 52, 6, 3, edge);
    line(x, y - 36, x + s * 18, y - 74, 6, 3, edge);
  }
  line(x, y, x, y - 50, 13, 8.5f, edge);
  for (int s = -1; s <= 1; s += 2) {
    line(x + s * 5, y - 6, x + s * 19, y + 1, 4.4f, 0.8f, bark);
    line(x, y - 32, x + s * 35, y - 52, 4.4f, 2, bark);
  }
  line(x, y, x, y - 50, 11.4f, 7, bark);
  for (int i = 0; i < 4; i++) line(x - 7 + i * 4.2f, y - 2 - i % 2 * 5, x - 4.6f + i * 2.8f, y - 28 - i % 2 * 9, 0.8f, 0.4f, i ? edge : light);
  ellipse(x + 2, y - 21, 4.4f, 6, 0, edge);  // a hollow, warm once somebody is home
  ellipse(x + 2, y - 20, 3, 4.4f, 0, mix(0x08060E, 0xFFC860, all));
  // One bough for each season
  static const float puff[5][3] = {{0, 0, 17}, {-13, 6, 11}, {13, 6, 11}, {-7, -10, 11}, {8, -9, 11}};
  auto bough = [&](float cx, float cy, Col a, Col b, Col c) {
    for (auto& p : puff) circle(cx + p[0], cy + p[1], p[2] + 1.4f, mix(b, 0x0C0A18, 0.6f));
    for (auto& p : puff) circle(cx + p[0], cy + p[1], p[2], b);
    for (auto& p : puff) circle(cx + p[0] - 1.6f, cy + p[1] - 2, p[2] * 0.72f, a);
    for (int i = 0; i < 6; i++) circle(cx - 15 + (i * 11) % 29, cy - 11 + (i * 7) % 19, 1.7f, c);
  };
  const Col ga = 0x2A3048, gb = 0x1E2338, gc = 0x363E5A;
  for (int i = -1; i < 4; i++) {
    float w = i < 0 ? all : lit[i], sway = fsin(time * 0.9f + i * 1.7f) * 1.2f;
    const Palette& p = kSeasons[i < 0 ? 3 : i];
    bough(x + sway + (i < 0 ? 0 : kBough[i][0]), y + (i < 0 ? -58 : kBough[i][1]), mix(ga, p.leafA, w), mix(gb, p.leafB, w), mix(gc, p.leafC, w));
  }
}

void gloomFace(float x, float y, float k, float open, float time) {
  const Col skin = 0x120A22, gum = 0x6E0C1C;
  for (int i = 0; i < 9; i++) {
    float a = i * 0.7f + time * (i & 1 ? 0.9f : -0.7f);
    circle(x + fcos(a) * 11 * k, y + fsin(a) * 11 * k, (8 + fsin(time * 3 + i) * 1.5f) * k, 0x3A2560, 0.6f);
  }
  circle(x, y, 15.5f * k, skin);
  // Slanted, burning eyes
  for (int s = -1; s <= 1; s += 2) {
    float ex = x + s * 6.2f * k, ey = y - 5.5f * k;
    glow(ex, ey, 9 * k, 0xFF3010, 0.65f);
    ellipse(ex, ey, 4.3f * k, 2.5f * k, s * -0.45f, 0xFF4A1C);
    ellipse(ex, ey, 3 * k, 1.6f * k, s * -0.45f, 0xFFD24A);
    line(ex, ey - 1.7f * k, ex, ey + 1.7f * k, 0.55f * k, 0.55f * k, skin);
  }
  // A mouth that is far too wide, with two rows of teeth
  float my = y + 5 * k, rx = 11.5f * k, ry = (1.6f + open * 6.5f) * k;
  ellipse(x, my, rx + 0.9f * k, ry + 0.9f * k, 0, gum);
  ellipse(x, my, rx, ry, 0, 0x240208);
  if (open > 0.3f) ellipse(x, my + ry * 0.55f, rx * 0.5f, ry * 0.32f, 0, 0xA82038);
  float len = (2.6f + open * 1.6f) * k, half = 1.35f * k;
  for (int i = 0; i < 8; i++) {
    float u = (i - 3.5f) / 4.2f, v = ry * sqrtf(1 - u * u), tx = x + u * rx;
    float l = len * (i & 1 ? 1 : 0.72f);
    tri(tx - half, my - v, tx + half, my - v, tx, my - v + l, 0xF4EAD0);
    tx += half;
    if (i < 7) tri(tx - half, my + v, tx + half, my + v, tx, my + v - l * 0.85f, 0xDCCDA8);
  }
}

void jaws(float open) {
  const Col gum = 0x5A0A18, tooth = 0xF4EAD0, shade = 0xB9A67E;
  const float mid = H * 0.5f, gap = open * (mid + 30);
  for (int side = -1; side <= 1; side += 2) {
    float root = mid + side * (gap + 14);  // gum line
    int edge = (int)clampf(root, 0, H);
    if (side < 0) rect(0, 0, W, edge, gum);
    else rect(0, edge, W, H - edge, gum);
    for (int i = -1; i < 9; i++) {
      float x = i * 30 + (side < 0 ? 0 : 15.0f), tip = root - side * (i & 1 ? 32.0f : 26.0f);
      circle(x, root + side * 3, 14, 0x7E1224);
      tri(x - 14, root, x + 14, root, x, tip, shade);
      tri(x - 12, root, x + 6, root, x - 1, tip - side * -4, tooth);
    }
  }
}

void quill(float x, float y, float a) {
  float u = fcos(a) * 4, v = fsin(a) * 4;
  line(x - u, y - v, x + u, y + v, 1.3f, 0.5f, kSpineDark);
  line(x, y, x + u, y + v, 0.7f, 0.3f, kSpineTip);
}

}  // namespace art
