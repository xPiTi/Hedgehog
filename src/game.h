// Hedgehog game: rules and state. Hardware independent.
#pragma once
#include <stdint.h>

#include "sound.h"
#include "story.h"

struct Input {
  bool jump = false;   // held
  bool roll = false;   // held
  bool pause = false;  // held
  bool left = false, right = false, back = false;  // held, menus
  char key = 0;  // key that went down since the last call: a letter, '\b' or '\n'
};

enum class Mode : uint8_t { Title, Name, Story, Map, Play, Won, Over, Ending };

constexpr int kMaxVolume = 5;

// What survives a power cycle.
struct Save {
  int best = 0;                   // free run score
  char name[10] = "";             // empty until chosen
  uint8_t stars[kMissions] = {};  // 0 = not finished
  uint8_t volume = 0;             // 0 = muted, up to kMaxVolume
};

// Things the world scrolls past.
enum class Kind : uint8_t {
  None, Stump, Rock, Thistle, Puddle,  // jump over
  Ivy, Owl,                            // roll under
  Leaves, Toadstool,                   // roll through / bounce on for bonuses
  Food, Golden,
  Post  // end of the road
};

struct Thing {
  Kind kind = Kind::None;
  uint8_t variant = 0;
  bool used = false;
  float x = 0, y = 0, t = 0;
};

enum class Bit : uint8_t { None, Leaf, Dust, Splash, Snow, Food, Spark, Quill };

struct Particle {
  Bit bit = Bit::None;
  uint8_t variant = 0;
  float x, y, vx, vy, life, spin;
};

struct Popup {
  char text[12];
  float x, y, life = 0;
};

class Game {
 public:
  static constexpr float kGround = 110;
  static constexpr float kHogX = 54;
  static constexpr int kMaxCarry = 5;

  void begin(uint32_t seed, const Save& save);
  bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }  // true when save() should be stored
  const Save& save() const { return save_; }
  void update(float dt, const Input& in);
  void draw();

  // Sounds started since the last call, one bit per Sfx.
  uint32_t takeSounds() { uint32_t s = sounds_; sounds_ = 0; return s; }
  void setBattery(int percent);  // -1 when unknown
  int tune() const;  // season to play music for, -1 for none
  bool chased() const { return mode_ == Mode::Play && mission_ >= 0 && kMissionList[mission_].rules & CHASE; }

  int score() const { return (int)score_; }
  Mode mode() const { return mode_; }

  // Read-only peeks used by the desktop autoplayer.
  const Thing* things() const { return things_; }
  static constexpr int kThings = 40;
  float speed() const { return speed_; }
  float time() const { return time_; }
  bool airborne() const { return !grounded_; }
  int bumps() const { return bumps_; }
  void debugMission(int m);  // jump straight into a mission

 private:
  static constexpr int kParticles = 72;

  float rnd();
  float rnd(float a, float b) { return a + (b - a) * rnd(); }
  int irnd(int n) { return (int)(rnd() * n) % n; }

  // game.cpp
  void start();
  void resetHog();
  void tick(float dt, const Input& in);
  void go(Mode m) { if (fade_ <= 0) { next_ = m; fade_ = kFade; } }
  void enter(Mode m);
  void hurt(Kind by);
  void stepOver();
  float overReady() const;  // when the end animation makes way for the score
  void step(float dt, const Input& in);
  void spawn();
  void collide();
  Thing* add(Kind k, float x, float y, int variant = 0);
  void foodLine(float x, float y, int n);
  void foodArc(float x, float top, int n);
  void emit(Bit b, float x, float y, float vx, float vy, float life, int variant = 0);
  Popup* popup(float x, float y, const char* s);
  void award(int points);
  void ambient(float dt);
  void moveParticles(float dt);

  void showPopup(const char* s);

  // campaign.cpp
  int cleared() const;
  int chapterSeason() const;
  int goalTarget() const;
  int goalNow() const;
  void progress(Goal g);
  void checkGoal();
  void tell(const char* speaker, const char* text, Mode next);
  void briefMission();
  void tellGoal();
  void storyAdvance(bool skip);
  void onKey(char k);
  void eraseAll();
  void cheatKey(char k);
  void notice(const char* s) { notice_ = s; noticeShown_ = 1.8f; }
  void drawNotice();
  void drawEraseQuestion();
  bool volumeKey(char k);
  void drawVolume();
  void drawBatteryIcon(int x, int y);
  void drawBatteryWarning();
  void sfx(Sfx s) { sounds_ |= 1u << (int)s; }
  void enterMap();
  void stepMap(float dt, int dir, bool confirm);
  void drawStory();
  void drawName();
  void drawMap();
  void drawGoalHud();
  void drawWon();

  void updatePalette();
  void drawSky();
  void drawHills();
  void drawForest();
  void drawGround();
  void drawForeground();
  void drawThing(const Thing& t);
  void drawParticles(bool front);
  void drawHog();
  void drawHud();
  void drawTitle();
  void drawOver();
  void drawCaught();

  // ending.cpp
  void stepEnding(bool jump, bool back);
  void drawEnding();
  int endingTune() const;

  Mode mode_ = Mode::Title;
  bool paused_ = false;
  Input prev_;
  uint32_t rng_ = 1;
  Save save_;
  bool dirty_ = false;
  bool newBest_ = false;
  uint32_t sounds_ = 0;
  float volumeShown_ = 0;  // seconds the volume panel stays up
  uint8_t unmuteTo_ = 2;
  static constexpr int kLowBattery = 15, kEmptyBattery = 5;
  int battery_ = -1;
  int batteryStage_ = 0;    // 1 after the low warning, 2 after the last one
  float batteryShown_ = 0;  // seconds the warning stays up

  static constexpr float kFade = 0.36f;
  Mode next_ = Mode::Title;
  float fade_ = 0;

  bool erasing_ = false;       // asking whether to erase everything
  float quiet_ = 0;            // jump is ignored for a moment after answering
  bool unlocked_ = false;      // testing: every stop is open; never saved
  uint8_t cheatAt_ = 0;        // letters of the secret word typed so far
  const char* notice_ = "";
  float noticeShown_ = 0;

  int mission_ = -1;  // -1 is the free run
  int tally_ = 0;     // goal events so far
  int stars_ = 0;
  bool postUp_ = false;
  float gap_ = 3, gloomX_ = -40;  // how far behind the Gloom is

  char story_[640] = "";
  const char* page_ = story_;
  const char* speaker_ = "";
  float pageTime_ = 0;
  Mode storyNext_ = Mode::Map;
  bool goalPage_ = false;  // the mission goal follows this text
  char draft_[9] = "";     // name being typed

  int node_ = -1;     // selected stop on the map
  float mapPos_ = 0;  // where the hedgehog is, in stops
  bool advance_ = false;
  float nope_ = 0;

  float acc_ = 0;
  float sunY_ = 58;
  float time_ = 0;      // since boot, drives idle animation
  float modeTime_ = 0;  // since the current mode began
  float dist_ = 0;      // px scrolled in total
  float runDist_ = 0;   // px scrolled this run
  float speed_ = 60;
  float score_ = 0;
  int bumps_ = 0;
  float nextSpawn_ = 0;
  Kind lastKind_ = Kind::None;

  float y_ = kGround, vy_ = 0;
  bool grounded_ = true;
  bool rolling_ = false;
  float rollTime_ = 0, rollCool_ = 0;
  float jumpBuf_ = 0, coyote_ = 0;
  float gait_ = 0, spin_ = 0, squash_ = 0;
  float safe_ = 0;  // invulnerability after a bump
  float shake_ = 0;
  Kind felled_ = Kind::None;  // what ended the run
  bool caught_ = false;       // by the Gloom
  float crashY_ = 0, brake_ = 0.12f;
  int carry_ = 0;
  uint8_t carried_[kMaxCarry] = {};

  Thing things_[kThings];
  Particle bits_[kParticles];
  Popup pops_[4];
  Popup* comboPop_ = nullptr;
  int combo_ = 0;
  float ambientTimer_ = 0;
};
