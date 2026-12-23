// Shared by the files that implement Game.
#pragma once
#include "art.h"
#include "game.h"
#include "gfx.h"

namespace scene {

extern Palette pal;    // colours for the current frame
extern int seasonNow;  // 0..3, whichever dominates

constexpr gfx::Col kInk = 0x1E1420, kCream = 0xFFF4DC, kGold = 0xFFD24A, kPaper = 0xFFF1D2, kOrange = 0xE27A30,
                   kBrown = 0x5A3222;

void expandName(const char* text, char* out, unsigned size, const char* name);

inline uint32_t hash(int n) {
  uint32_t h = (uint32_t)n * 2654435761u;
  h ^= h >> 15;
  h *= 2246822519u;
  return h ^ h >> 13;
}
inline float hash01(int n, int salt) { return (hash(n * 7 + salt) & 1023) / 1023.0f; }

}  // namespace scene
