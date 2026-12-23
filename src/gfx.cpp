#include "gfx.h"

#include <string.h>

namespace gfx {

static uint16_t* fb;
static float sinTab[257];

void target(uint16_t* framebuffer) {
  fb = framebuffer;
  if (sinTab[64] == 0)
    for (int i = 0; i <= 256; i++) sinTab[i] = sinf(i * 2 * PI_F / 256);
}

float fsin(float r) {
  float t = r * (256 / (2 * PI_F));
  float f = floorf(t);
  int i = (int)f & 255;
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
  b.x0 = (int)clampf(floorf(x0), 0, W);
  b.y0 = (int)clampf(floorf(y0), 0, H);
  b.x1 = (int)clampf(ceilf(x1), -1, W - 1);
  b.y1 = (int)clampf(ceilf(y1), -1, H - 1);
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

void roundRect(int x, int y, int w, int h, int r, Col c, float a) {
  Ink ink(c, a);
  float hx = w * 0.5f - r, hy = h * 0.5f - r, cx = x + w * 0.5f - 0.5f, cy = y + h * 0.5f - 0.5f;
  Box b = clip((float)x, (float)y, (float)(x + w - 1), (float)(y + h - 1));
  for (int py = b.y0; py <= b.y1; py++) {
    float dy = fabsf(py - cy) - hy;
    if (dy < 0) dy = 0;
    float ext = hx + sqrtf(clampf(r * (float)r - dy * dy, 0, 1e6f));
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
    uint16_t* p = fb + y * W;
    for (int x = 0; x < W; x++) p[x] = pat[x & 3];
  }
}

void circle(float cx, float cy, float r, Col c, float a) {
  Ink ink(c, a);
  Box b = clip(cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1);
  float ro2 = (r + 0.5f) * (r + 0.5f), ri = r - 0.5f, ri2 = ri > 0 ? ri * ri : 0;
  for (int y = b.y0; y <= b.y1; y++) {
    float dy = y - cy, d2 = dy * dy;
    if (d2 >= ro2) continue;
    uint16_t* row = fb + y * W;
    float xo = sqrtf(ro2 - d2);
    float xi = d2 < ri2 ? sqrtf(ri2 - d2) : -1;
    int l = (int)ceilf(clampf(cx - xo, 0, W)), e = (int)floorf(clampf(cx + xo, -1, W - 1));
    int il = l, ie = l - 1;  // solid interior
    if (xi >= 0) {
      il = (int)ceilf(clampf(cx - xi, 0, W));
      ie = (int)floorf(clampf(cx + xi, -1, W - 1));
      if (ie < il) { il = l; ie = l - 1; }
    }
    auto edge = [&](int from, int to) {
      for (int x = from; x <= to; x++) {
        float dx = x - cx, cov = r + 0.5f - sqrtf(dx * dx + d2);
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
  float ex = sqrtf(rx * rx * ca * ca + ry * ry * sa * sa);
  float ey = sqrtf(rx * rx * sa * sa + ry * ry * ca * ca);
  Box b = clip(cx - ex - 1, cy - ey - 1, cx + ex + 1, cy + ey + 1);
  float ix = 1 / rx, iy = 1 / ry, m = rx < ry ? rx : ry;
  for (int y = b.y0; y <= b.y1; y++)
    for (int x = b.x0; x <= b.x1; x++) {
      float dx = x - cx, dy = y - cy;
      float u = (dx * ca + dy * sa) * ix, v = (dy * ca - dx * sa) * iy;
      float q = u * u + v * v;
      if (q > 4) continue;
      float cov;
      if (q < 0.25f) cov = 1;
      else {
        float gu = u * ix, gv = v * iy, l = sqrtf(q);
        cov = 0.5f - (l - 1) * l / sqrtf(gu * gu + gv * gv);
        if (m < 0.5f) cov *= m * 2;
      }
      if (cov > 0) ink.put(fb + y * W + x, cov > 1 ? 1 : cov);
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
      float cov = r - sqrtf(d2);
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
    float l = sqrtf(ex[i] * ex[i] + ey[i] * ey[i]);
    if (l < 1e-3f) return;
    ex[i] /= l;
    ey[i] /= l;
  }
  Box b = clip(fminf(x0, fminf(x1, x2)) - 1, fminf(y0, fminf(y1, y2)) - 1,
               fmaxf(x0, fmaxf(x1, x2)) + 1, fmaxf(y0, fmaxf(y1, y2)) + 1);
  for (int y = b.y0; y <= b.y1; y++)
    for (int x = b.x0; x <= b.x1; x++) {
      float cov = 1;
      for (int i = 0; i < 3 && cov > 0; i++) {
        float d = ex[i] * (y - oy[i]) - ey[i] * (x - ox[i]) + 0.5f;
        if (d < cov) cov = d;
      }
      if (cov > 0) ink.put(fb + y * W + x, cov);
    }
}

void glow(float cx, float cy, float r, Col c, float a) {
  Ink ink(c, a);
  Box b = clip(cx - r, cy - r, cx + r, cy + r);
  float inv = 1 / (r * r);
  for (int y = b.y0; y <= b.y1; y++)
    for (int x = b.x0; x <= b.x1; x++) {
      float dx = x - cx, dy = y - cy, q = 1 - (dx * dx + dy * dy) * inv;
      if (q > 0) {
        // Dither: 5-bit alpha would otherwise show rings.
        float d = ((x ^ y) & 1) * 0.5f + (y & 1) * 0.25f;
        blend(fb + y * W + x, ink.spread, (int)(q * q * ink.k + d));
      }
    }
}

// ---------------------------------------------------------------- text

static const char kChars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,!-+:/'?^_";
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

static void drawText(int x, int y, const char* s, Col top, Col bottom, int scale, float a) {
  static Glyph g;
  for (; *s; s++, x += 6 * scale) {
    const char* f = strchr(kChars, *s);
    if (*s == ' ' || !f || x > W || x < -5 * scale) continue;
    const uint8_t* bits = kFont[f - kChars];
    g.w = 5;
    g.h = 7;
    for (int r = 0; r < 7; r++)
      for (int c = 0; c < 5; c++) g.px[r][c] = bits[c] >> r & 1;
    for (int k = scale; k > 1; k /= 2) doubleGlyph(g);
    for (int r = 0; r < g.h; r++) {
      if (y + r < 0 || y + r >= H) continue;
      Ink ink(top == bottom ? top : mix(top, bottom, (float)r / g.h), a);
      for (int c = 0; c < g.w; c++)
        if (g.px[r][c] && (unsigned)(x + c) < (unsigned)W) ink.put(fb + (y + r) * W + x + c, 1);
    }
  }
}

void text(int x, int y, const char* s, Col c, int scale, float a) { drawText(x, y, s, c, c, scale, a); }

void textGrad(int x, int y, const char* s, Col top, Col bottom, int scale) {
  drawText(x, y, s, top, bottom, scale, 1);
}

void textShadow(int x, int y, const char* s, Col c, Col sh, int scale) {
  text(x + 1, y + 1, s, sh, scale);
  if (scale > 1) {
    text(x - 1, y, s, sh, scale);
    text(x + 1, y, s, sh, scale);
    text(x, y - 1, s, sh, scale);
    text(x, y + 2, s, sh, scale);
  }
  text(x, y, s, c, scale);
}

void textCenter(int cx, int y, const char* s, Col c, Col sh, int scale) {
  textShadow(cx - textWidth(s, scale) / 2, y, s, c, sh, scale);
}

}  // namespace gfx
