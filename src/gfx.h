// Tiny anti-aliased software renderer for a 240x135 RGB565 framebuffer.
// Plain C++ with no hardware dependencies, so it also runs on a PC.
#pragma once
#include <math.h>
#include <stdint.h>

namespace gfx {

constexpr int W = 240;
constexpr int H = 135;
constexpr float PI_F = 3.14159265f;

using Col = uint32_t;  // 0xRRGGBB

void target(uint16_t* framebuffer);

Col mix(Col a, Col b, float t);
float fsin(float radians);  // table based, fast
inline float fcos(float r) { return fsin(r + PI_F / 2); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// Alpha is 0..1 everywhere.
void pixel(int x, int y, Col c, float a = 1);
void rect(int x, int y, int w, int h, Col c, float a = 1);
void column(int x, int y0, int y1, Col c);  // opaque, y1 exclusive
void roundRect(int x, int y, int w, int h, int r, Col c, float a = 1);
void vgrad(int y0, int y1, Col top, Col bottom);  // full width, dithered
void circle(float cx, float cy, float r, Col c, float a = 1);
void ellipse(float cx, float cy, float rx, float ry, float angle, Col c, float a = 1);
void line(float x0, float y0, float x1, float y1, float r0, float r1, Col c, float a = 1);
void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c, float a = 1);
void glow(float cx, float cy, float r, Col c, float a);  // soft radial falloff

// 5x7 font; scale 1, 2 or 4 (2 and 4 are smoothed). '^' and '_' are up/down arrows.
int textWidth(const char* s, int scale);
void text(int x, int y, const char* s, Col c, int scale, float a = 1);
void textShadow(int x, int y, const char* s, Col c, Col shadow, int scale);
void textCenter(int cx, int y, const char* s, Col c, Col shadow, int scale);
void textLogo(int x, int y, const char* s, Col top, Col bottom, Col outline, int scale);
// Proportional text for longer passages. n is a letter count, -1 for all.
int proseWidth(const char* s, int n, int scale);
void prose(int x, int y, const char* s, int n, Col c, int scale);
void textGrad(int x, int y, const char* s, Col top, Col bottom, int scale);

// Moves the finished picture down (or up), for shaking the camera.
void shift(int dy);

// Darkens everything outside a pool of light.
void lantern(float cx, float cy, float inner, float outer, Col dark, float a);

}  // namespace gfx
