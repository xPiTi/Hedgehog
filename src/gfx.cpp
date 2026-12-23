// Arduino builds with -Os; this file is all inner loops, so ask for speed.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
#include "gfx.h"

#include <string.h>

namespace gfx {

static uint16_t* fb;
static float sinTab[257];

// The ESP32-S3 FPU has no fast sqrt/floor instructions exposed through libm calls.
static inline float fsqrt(float v) {
  if (v <= 0) return 0;
  union { float f; uint32_t i; } u = {v};
  u.i = 0x5F3759DF - (u.i >> 1);
  u.f *= 1.5f - 0.5f * v * u.f * u.f;
  u.f *= 1.5f - 0.5f * v * u.f * u.f;
  return v * u.f;
}
static inline int ifloor(float v) {
  int i = (int)v;
  return i - (v < i);
}
static inline int iceil(float v) { return -ifloor(-v); }

void target(uint16_t* framebuffer) {
  fb = framebuffer;
  if (sinTab[64] == 0)
    for (int i = 0; i <= 256; i++) sinTab[i] = sinf(i * 2 * PI_F / 256);
}

float fsin(float r) {
  float t = r * (256 / (2 * PI_F));
  int f = ifloor(t), i = f & 255;
  return sinTab[i] + (sinTab[i + 1] - sinTab[i]) * (t - f);
}

Col mix(Col a, Col b, float t) {
  int k = (int)(clampf(t, 0, 1) * 256);
  int r = (a >> 16 & 255) + ((((int)(b >> 16 & 255)) - (int)(a >> 16 & 255)) * k >> 8);
  int g = (a >> 8 & 255) + ((((int)(b >> 8 & 255)) - (int)(a >> 8 & 255)) * k >> 8);
  int l = (a & 255) + ((((int)(b & 255)) - (int)(a & 255)) * k >> 8);
  return (Col)(r << 16 | g << 8 | l);
}

static inline uint16_t to565(Col c) {
  return (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F));
}

// k: 0..32
static inline void blend(uint16_t* p, uint32_t spread, int k) {
  uint32_t d = (*p | (uint32_t)*p << 16) & 0x07E0F81F;
  d = (d + ((spread - d) * k >> 5)) & 0x07E0F81F;
  *p = (uint16_t)(d | d >> 16);
}

struct Ink {
  uint16_t c;
  uint32_t spread;
  float k;
  bool solid;
  Ink(Col col, float a) {
    c = to565(col);
    spread = (c | (uint32_t)c << 16) & 0x07E0F81F;
    k = clampf(a, 0, 1) * 32;
    solid = a >= 0.99f;
  }
  inline void put(uint16_t* p, float coverage) const {
    if (coverage >= 0.99f && solid) *p = c;
    else blend(p, spread, (int)(coverage * k + 0.5f));
  }
  // Inclusive span, coordinates must already be clipped.
  inline void span(uint16_t* row, int x0, int x1) const {
    if (solid) for (int x = x0; x <= x1; x++) row[x] = c;
    else for (int x = x0; x <= x1; x++) blend(row + x, spread, (int)(k + 0.5f));
  }
};

struct Box { int x0, y0, x1, y1; };
static inline Box clip(float x0, float y0, float x1, float y1) {
  // Clamp as floats first so far off-screen values stay well-defined.
  Box b;
  b.x0 = (int)clampf(x0, 0, W);
  b.y0 = (int)clampf(y0, 0, H);
  b.x1 = iceil(clampf(x1, -1, W - 1));
  b.y1 = iceil(clampf(y1, -1, H - 1));
  return b;
}

void pixel(int x, int y, Col c, float a) {
  if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) Ink(c, a).put(fb + y * W + x, 1);
}

void rect(int x, int y, int w, int h, Col c, float a) {
  Ink ink(c, a);
  int x1 = x + w - 1, y1 = y + h - 1;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x1 > W - 1) x1 = W - 1;
  if (y1 > H - 1) y1 = H - 1;
  for (; y <= y1; y++) ink.span(fb + y * W, x, x1);
}

void column(int x, int y0, int y1, Col c) {
  if (y0 < 0) y0 = 0;
  if (y1 > H) y1 = H;
  uint16_t v = to565(c);
  for (uint16_t *p = fb + y0 * W + x, *e = fb + y1 * W; p < e; p += W) *p = v;
}

void roundRect(int x, int y, int w, int h, int r, Col c, float a) {
  Ink ink(c, a);
  float hx = w * 0.5f - r, hy = h * 0.5f - r, cx = x + w * 0.5f - 0.5f, cy = y + h * 0.5f - 0.5f;
  Box b = clip((float)x, (float)y, (float)(x + w - 1), (float)(y + h - 1));
  for (int py = b.y0; py <= b.y1; py++) {
    float dy = fabsf(py - cy) - hy;
    if (dy < 0) dy = 0;
    float ext = hx + fsqrt(clampf(r * (float)r - dy * dy, 0, 1e6f));
    for (int px = b.x0; px <= b.x1; px++) {
      float cov = ext + 0.5f - fabsf(px - cx);
      if (cov > 0) ink.put(fb + py * W + px, cov > 1 ? 1 : cov);
    }
  }
}

void vgrad(int y0, int y1, Col top, Col bottom) {
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  int n = y1 - y0;
  for (int y = y0; y < y1; y++) {
    if (y < 0 || y >= H) continue;
    int k = (y - y0) * 256 / n;
    int c[3];
    for (int i = 0; i < 3; i++) {
      int s = 16 - i * 8, a = top >> s & 255, b = bottom >> s & 255;
      c[i] = a * 256 + (b - a) * k;
    }
    uint16_t pat[4];
    for (int i = 0; i < 4; i++) {
      int d = bayer[y & 3][i] * 128;  // up to one 5-bit step (8/256)
      int r = c[0] + d, g = c[1] + d / 2, b = c[2] + d;
      if (r > 65535) r = 65535;
      if (g > 65535) g = 65535;
      if (b > 65535) b = 65535;
      pat[i] = (uint16_t)((r >> 11) << 11 | (g >> 10) << 5 | b >> 11);
    }
    uint32_t a, b, *p = reinterpret_cast<uint32_t*>(fb + y * W);  // rows are 4-byte aligned
    memcpy(&a, pat, 4);
    memcpy(&b, pat + 2, 4);
    for (int x = 0; x < W / 4; x++) {
      *p++ = a;
      *p++ = b;
    }
  }
}

void circle(float cx, float cy, float r, Col c, float a) {
  Ink ink(c, a);
  Box b = clip(cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1);
  float ro2 = (r + 0.5f) * (r + 0.5f), slope = 1 / (r > 0.5f ? 2 * r : r + 0.5f), ri = r - 0.5f, ri2 = ri > 0 ? ri * ri : 0;
  for (int y = b.y0; y <= b.y1; y++) {
    float dy = y - cy, d2 = dy * dy;
    if (d2 >= ro2) continue;
    uint16_t* row = fb + y * W;
    float xo = fsqrt(ro2 - d2);
    float xi = d2 < ri2 ? fsqrt(ri2 - d2) : -1;
    int l = iceil(clampf(cx - xo, 0, W)), e = ifloor(clampf(cx + xo, -1, W - 1));
    int il = l, ie = l - 1;  // solid interior
    if (xi >= 0) {
      il = iceil(clampf(cx - xi, 0, W));
      ie = ifloor(clampf(cx + xi, -1, W - 1));
      if (ie < il) { il = l; ie = l - 1; }
    }
    auto edge = [&](int from, int to) {
      for (int x = from; x <= to; x++) {
        float dx = x - cx, cov = (ro2 - dx * dx - d2) * slope;  // ~ r + 0.5 - distance
        if (cov > 0) ink.put(row + x, cov > 1 ? 1 : cov);
      }
    };
    edge(l, il - 1);
    if (ie >= il) ink.span(row, il, ie);
    edge(ie + 1, e);
  }
}

void ellipse(float cx, float cy, float rx, float ry, float ang, Col c, float a) {
  Ink ink(c, a);
  float ca = fcos(ang), sa = fsin(ang);
  float ex = fsqrt(rx * rx * ca * ca + ry * ry * sa * sa);
  float ey = fsqrt(rx * rx * sa * sa + ry * ry * ca * ca);
  Box b = clip(cx - ex - 1, cy - ey - 1, cx + ex + 1, cy + ey + 1);
  float ix = 1 / rx, iy = 1 / ry, m = rx < ry ? rx : ry;
  float in = m > 1 ? 1 - 0.75f / m : 0, inner = in * in;  // surely inside
  float out = 1 + 0.75f / m, limit = out * out;
  float ux = ca * ix, vx = -sa * iy;
  for (int y = b.y0; y <= b.y1; y++) {
    float dy = y - cy, dx = b.x0 - cx;
    float u = (dx * ca + dy * sa) * ix, v = (dy * ca - dx * sa) * iy;
    uint16_t* row = fb + y * W;
    for (int x = b.x0; x <= b.x1; x++, u += ux, v += vx) {
      float q = u * u + v * v;
      if (q > limit) continue;
      float cov;
      if (q < inner) cov = 1;
      else {
        float gu = u * ix, gv = v * iy, l = fsqrt(q);
        cov = 0.5f - (l - 1) * l / fsqrt(gu * gu + gv * gv);
        if (m < 0.5f) cov *= m * 2;
      }
      if (cov > 0) ink.put(row + x, cov > 1 ? 1 : cov);
    }
  }
}

void line(float x0, float y0, float x1, float y1, float r0, float r1, Col c, float a) {
  Ink ink(c, a);
  float m = (r0 > r1 ? r0 : r1) + 1;
  Box b = clip(fminf(x0, x1) - m, fminf(y0, y1) - m, fmaxf(x0, x1) + m, fmaxf(y0, y1) + m);
  float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, inv = l2 > 0 ? 1 / l2 : 0;
  for (int y = b.y0; y <= b.y1; y++)
    for (int x = b.x0; x <= b.x1; x++) {
      float px = x - x0, py = y - y0;
      float t = clampf((px * dx + py * dy) * inv, 0, 1);
      float ex = px - dx * t, ey = py - dy * t, r = r0 + (r1 - r0) * t + 0.5f;
      float d2 = ex * ex + ey * ey;
      if (d2 >= r * r) continue;
      float cov = r - fsqrt(d2);
      ink.put(fb + y * W + x, cov > 1 ? 1 : cov);
    }
}

void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c, float a) {
  if ((x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0) < 0) {
    float t = x1; x1 = x2; x2 = t;
    t = y1; y1 = y2; y2 = t;
  }
  Ink ink(c, a);
  float ex[3] = {x1 - x0, x2 - x1, x0 - x2}, ey[3] = {y1 - y0, y2 - y1, y0 - y2};
  float ox[3] = {x0, x1, x2}, oy[3] = {y0, y1, y2};
  for (int i = 0; i < 3; i++) {
    float l = fsqrt(ex[i] * ex[i] + ey[i] * ey[i]);
    if (l < 1e-3f) return;
    ex[i] /= l;
    ey[i] /= l;
  }
  Box b = clip(fminf(x0, fminf(x1, x2)) - 1, fminf(y0, fminf(y1, y2)) - 1,
               fmaxf(x0, fmaxf(x1, x2)) + 1, fmaxf(y0, fmaxf(y1, y2)) + 1);
  for (int y = b.y0; y <= b.y1; y++) {
    float d0 = ex[0] * (y - oy[0]) - ey[0] * (b.x0 - ox[0]) + 0.5f;
    float d1 = ex[1] * (y - oy[1]) - ey[1] * (b.x0 - ox[1]) + 0.5f;
    float d2 = ex[2] * (y - oy[2]) - ey[2] * (b.x0 - ox[2]) + 0.5f;
    uint16_t* row = fb + y * W;
    for (int x = b.x0; x <= b.x1; x++, d0 -= ey[0], d1 -= ey[1], d2 -= ey[2]) {
      if (d0 <= 0 || d1 <= 0 || d2 <= 0) continue;
      float cov = d0 < d1 ? d0 : d1;
      if (d2 < cov) cov = d2;
      ink.put(row + x, cov > 1 ? 1 : cov);
    }
  }
}

void glow(float cx, float cy, float r, Col c, float a) {
  Ink ink(c, a);
  Box b = clip(cx - r, cy - r, cx + r, cy + r);
  float inv = 1 / (r * r);
  for (int y = b.y0; y <= b.y1; y++) {
    float dy = y - cy, base = 1 - dy * dy * inv;
    uint16_t* row = fb + y * W;
    // Dither: 5-bit alpha would otherwise show rings.
    const float d[2] = {(y & 1) * 0.75f, (y & 1) ? 0.25f : 0.5f};
    for (int x = b.x0; x <= b.x1; x++) {
      float dx = x - cx, q = base - dx * dx * inv;
      if (q > 0) blend(row + x, ink.spread, (int)(q * q * ink.k + d[x & 1]));
    }
  }
}

void shift(int dy) {
  int n = W * H, by = dy * W;
  if (by > 0) memmove(fb + by, fb, (n - by) * sizeof *fb);
  else if (by < 0) memmove(fb, fb - by, (n + by) * sizeof *fb);
}

void lantern(float cx, float cy, float inner, float outer, Col dark, float a) {
  Ink ink(dark, a);
  float i2 = inner * inner, k = 1 / (outer * outer - i2);
  int full = (int)(ink.k + 0.5f);
  for (int y = 0; y < H; y++) {
    uint16_t* row = fb + y * W;
    float dy = y - cy, base = (dy * dy - i2) * k * ink.k + (y & 1) * 0.5f;
    for (int x = 0; x < W; x++) {
      float dx = x - cx;
      int v = (int)(base + dx * dx * k * ink.k + (x & 1) * 0.25f);
      if (v > 0) blend(row + x, ink.spread, v > full ? full : v);
    }
  }
}

// ---------------------------------------------------------------- text

static const char kChars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!-+:/'?^_abcdefghijklmnopqrstuvwxyz%";
static const uint8_t kFont[][5] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46},
    {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36},
    {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F},
    {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F},
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E},
    {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01},
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43},
    {0x00, 0x60, 0x60, 0x00, 0x00}, {0x00, 0x50, 0x30, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00},
    {0x08, 0x08, 0x08, 0x08, 0x08}, {0x08, 0x08, 0x3E, 0x08, 0x08}, {0x00, 0x36, 0x36, 0x00, 0x00},
    {0x20, 0x10, 0x08, 0x04, 0x02}, {0x00, 0x05, 0x03, 0x00, 0x00}, {0x02, 0x01, 0x51, 0x09, 0x06},
    {0x04, 0x02, 0x7F, 0x02, 0x04}, {0x10, 0x20, 0x7F, 0x20, 0x10},
    {0x20, 0x54, 0x54, 0x54, 0x78}, {0x7F, 0x48, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x28},
    {0x38, 0x44, 0x44, 0x48, 0x7F}, {0x38, 0x54, 0x54, 0x54, 0x18}, {0x08, 0x7E, 0x09, 0x01, 0x00},
    {0x0C, 0x52, 0x52, 0x52, 0x3E}, {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x00, 0x7D, 0x00, 0x00},
    {0x00, 0x20, 0x40, 0x3D, 0x00}, {0x00, 0x7F, 0x10, 0x28, 0x44}, {0x00, 0x00, 0x7F, 0x40, 0x00},
    {0x7C, 0x04, 0x78, 0x04, 0x78}, {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38},
    {0x7C, 0x14, 0x14, 0x14, 0x08}, {0x08, 0x14, 0x14, 0x14, 0x7C}, {0x00, 0x7C, 0x08, 0x04, 0x04},
    {0x48, 0x54, 0x54, 0x54, 0x24}, {0x04, 0x3F, 0x44, 0x40, 0x00}, {0x3C, 0x40, 0x40, 0x20, 0x7C},
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C}, {0x44, 0x28, 0x10, 0x28, 0x44},
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, {0x44, 0x64, 0x54, 0x4C, 0x44},
    {0x23, 0x13, 0x08, 0x64, 0x62},
};

int textWidth(const char* s, int scale) {
  int n = (int)strlen(s);
  return n ? (n * 6 - 1) * scale : 0;
}

struct Glyph {
  int w, h;
  uint8_t px[28][20];
  bool at(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h && px[y][x]; }
};

// EPX/Scale2x: doubles the bitmap and rounds staircase corners.
static void doubleGlyph(Glyph& g) {
  static Glyph o;
  o = g;
  g.w = o.w * 2;
  g.h = o.h * 2;
  for (int y = 0; y < o.h; y++)
    for (int x = 0; x < o.w; x++) {
      bool c = o.at(x, y), u = o.at(x, y - 1), d = o.at(x, y + 1), l = o.at(x - 1, y), r = o.at(x + 1, y);
      bool e = u != d && l != r;
      g.px[y * 2][x * 2] = e && l == u ? l : c;
      g.px[y * 2][x * 2 + 1] = e && r == u ? r : c;
      g.px[y * 2 + 1][x * 2] = e && l == d ? l : c;
      g.px[y * 2 + 1][x * 2 + 1] = e && r == d ? r : c;
    }
}

// Row bitmasks for every glyph at scales 1, 2 and 4, built on first use.
static uint32_t* glyphRows(int index, int scale) {
  static uint32_t cache[3][sizeof(kFont) / 5][28];
  static bool ready[3][sizeof(kFont) / 5];
  int level = scale >> 1;
  uint32_t* rows = cache[level][index];
  if (ready[level][index]) return rows;
  static Glyph g;
  g.w = 5;
  g.h = 7;
  for (int r = 0; r < 7; r++)
    for (int c = 0; c < 5; c++) g.px[r][c] = kFont[index][c] >> r & 1;
  for (int k = scale; k > 1; k /= 2) doubleGlyph(g);
  for (int r = 0; r < g.h; r++)
    for (int c = 0; c < g.w; c++)
      if (g.px[r][c]) rows[r] |= 1u << c;
  ready[level][index] = true;
  return rows;
}

static void drawText(int x, int y, const char* s, Col top, Col bottom, int scale, float a) {
  const int h = 7 * scale;
  Ink flat(top, a);
  for (; *s; s++, x += 6 * scale) {
    const char* f = strchr(kChars, *s);
    if (*s == ' ' || !f || x > W || x < -5 * scale) continue;
    const uint32_t* rows = glyphRows((int)(f - kChars), scale);
    for (int r = 0; r < h; r++) {
      if ((unsigned)(y + r) >= (unsigned)H) continue;
      Ink ink = top == bottom ? flat : Ink(mix(top, bottom, (float)r / h), a);
      uint16_t* row = fb + (y + r) * W;
      for (uint32_t m = rows[r]; m; m &= m - 1) {
        int px = x + __builtin_ctz(m);
        if ((unsigned)px < (unsigned)W) ink.put(row + px, 1);
      }
    }
  }
}

static_assert(sizeof(kFont) / 5 == sizeof(kChars) - 1, "one glyph per character");

// First used column and width of a glyph, for proportional spacing.
static int glyphSpan(int index, int& first) {
  int last = 4;
  first = 0;
  while (first < 4 && !kFont[index][first]) first++;
  while (last > first && !kFont[index][last]) last--;
  return last - first + 1;
}

int proseWidth(const char* s, int n, int scale) {
  int w = 0, first;
  for (; *s && n != 0; s++, n--) {
    const char* f = strchr(kChars, *s);
    w += f ? glyphSpan((int)(f - kChars), first) + 1 : 4;
  }
  return w ? (w - 1) * scale : 0;
}

void prose(int x, int y, const char* s, int n, Col c, int scale) {
  const uint16_t ink = to565(c);
  for (; *s && n != 0; s++, n--) {
    const char* f = strchr(kChars, *s);
    if (!f) {
      x += 4 * scale;
      continue;
    }
    int first, w = glyphSpan((int)(f - kChars), first);
    const uint32_t* rows = glyphRows((int)(f - kChars), scale);
    for (int r = 0; r < 7 * scale; r++) {
      if ((unsigned)(y + r) >= (unsigned)H) continue;
      for (uint32_t m = rows[r]; m; m &= m - 1) {
        int px = x + __builtin_ctz(m) - first * scale;
        if ((unsigned)px < (unsigned)W) fb[(y + r) * W + px] = ink;
      }
    }
    x += (w + 1) * scale;
  }
}

void text(int x, int y, const char* s, Col c, int scale, float a) { drawText(x, y, s, c, c, scale, a); }

void textGrad(int x, int y, const char* s, Col top, Col bottom, int scale) {
  drawText(x, y, s, top, bottom, scale, 1);
}

// Outline and glyph are merged per row as bitmasks, so each pixel is written once.
static void outlined(int x, int y, const char* s, Col top, Col bottom, Col outline, int scale) {
  const int h = 7 * scale, m = scale > 1 ? scale / 2 : 0;  // outline thickness
  const uint16_t edge = to565(outline);
  // Neighbouring outlines may overlap the previous letter, so all outlines go first.
  for (int pass = 0; pass < 2; pass++) {
    int gx = x;
    for (const char* q = s; *q; q++, gx += 6 * scale) {
      const char* f = strchr(kChars, *q);
      if (*q == ' ' || !f) continue;
      const uint32_t* rows = glyphRows((int)(f - kChars), scale);
      for (int r = pass ? 0 : -m; r < (pass ? h : h + m + 1); r++) {
        if ((unsigned)(y + r) >= (unsigned)H) continue;
        uint32_t bits = 0;
        uint16_t c = edge;
        int ox = gx;
        if (pass) {
          bits = rows[r];
          c = top == bottom ? to565(top) : to565(mix(top, bottom, (float)r / h));
        } else {
          for (int k = r - m - 1; k <= r + m; k++)  // one extra row below reads as a drop shadow
            if (k >= 0 && k < h) bits |= rows[k];
          uint32_t wide = bits;
          for (int i = 1; i <= 2 * m; i++) wide |= bits << i;
          bits = m ? wide : bits << 1;
          ox -= m;
        }
        uint16_t* row = fb + (y + r) * W;
        for (; bits; bits &= bits - 1) {
          int px = ox + __builtin_ctz(bits);
          if ((unsigned)px < (unsigned)W) row[px] = c;
        }
      }
    }
  }
}

void textShadow(int x, int y, const char* s, Col c, Col sh, int scale) { outlined(x, y, s, c, c, sh, scale); }

void textCenter(int cx, int y, const char* s, Col c, Col sh, int scale) {
  textShadow(cx - textWidth(s, scale) / 2, y, s, c, sh, scale);
}

void textLogo(int x, int y, const char* s, Col top, Col bottom, Col outline, int scale) {
  outlined(x, y, s, top, bottom, outline, scale);
}

}  // namespace gfx
