// The campaign as data. All wording and mission tuning lives in story.cpp.
#pragma once
#include <stdint.h>

#include <initializer_list>

enum class Goal : uint8_t {
  Gather,   // collect `amount` pieces of food
  Reach,    // run `amount` metres
  Deliver,  // run `amount` metres and arrive carrying `carry` food
  Piles,    // roll through `amount` leaf piles
  Bounce,   // bounce on `amount` toadstools
  Golden,   // catch `amount` golden apples
};

// Hazards that may appear (combine with |). Whatever a goal needs is added automatically.
enum : uint16_t {
  STUMP = 1, ROCK = 2, IVY = 4, THISTLE = 8, PUDDLE = 16, LEAVES = 32, TOADSTOOL = 64, OWL = 128,
  EVERYTHING = 255,
};

// Special rules (combine with |).
enum : uint8_t {
  DARK = 1,   // only a circle of lantern light
  CHASE = 2,  // the Gloom follows; every bump lets it closer, a clean stretch shakes it off
};

struct Mission {
  const char* title;  // up to about 18 letters
  Goal goal;
  int amount;
  int carry;  // Deliver only
  int speed;  // px per second; 78 is a gentle start, 155 is flat out
  uint16_t hazards;
  uint8_t rules;
  const char* speaker;  // who gives the mission
  const char* brief;
  const char* thanks;  // told by the same speaker afterwards; "" for nothing
};

struct Chapter {
  const char* name;
  int season;  // 0 autumn, 1 winter, 2 spring, 3 summer
};

constexpr int kChapters = 4;
constexpr int kPerChapter = 3;
constexpr int kMissions = kChapters * kPerChapter;

extern const char* const kIntroSpeaker;
extern const char* const kIntro;
extern const char* const kDefaultName;
extern const Chapter kChapterList[kChapters];
extern const Mission kMissionList[kMissions];

constexpr int kEndingLines = 6;
extern const char* const kOakName;
extern const char* const kEnding[kEndingLines];
