// Hedgehog game: rules and state. Hardware independent.
#pragma once
#include <stdint.h>

struct Input {
  bool jump = false;   // held
  bool roll = false;   // held
  bool pause = false;  // held
};

enum class Mode : uint8_t { Title, Play, Over };

// Things the world scrolls past.
enum class Kind : uint8_t {
  None, Stump, Rock, Thistle, Puddle,  // jump over
  Ivy, Owl,                            // roll under
  Leaves, Toadstool,                   // roll through / bounce on for bonuses
  Food, Golden
};

struct Thing {
  Kind kind = Kind::None;
  uint8_t variant = 0;
  bool used = false;
  float x = 0, y = 0, t = 0;
};

enum class Bit : uint8_t { None, Leaf, Dust, Splash, Snow, Food, Spark };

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

  void begin(uint32_t seed, int best);
  void update(float dt, const Input& in);
  void draw();

  int score() const { return (int)score_; }
  int best() const { return best_; }
  Mode mode() const { return mode_; }

  // Read-only peeks used by the desktop autoplayer.
  const Thing* things() const { return things_; }
  static constexpr int kThings = 40;
  float speed() const { return speed_; }
  float time() const { return time_; }
  bool airborne() const { return !grounded_; }
  int bumps() const { return bumps_; }

 private:
  static constexpr int kParticles = 72;

  float rnd();
  float rnd(float a, float b) { return a + (b - a) * rnd(); }
  int irnd(int n) { return (int)(rnd() * n) % n; }

  void start();
  void hurt(Kind by);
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

  Mode mode_ = Mode::Title;
  bool paused_ = false;
  Input prev_;
  uint32_t rng_ = 1;
  int best_ = 0;
  bool newBest_ = false;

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
  int carry_ = 0;
  uint8_t carried_[kMaxCarry] = {};

  Thing things_[kThings];
  Particle bits_[kParticles];
  Popup pops_[4];
  Popup* comboPop_ = nullptr;
  int combo_ = 0;
  float ambientTimer_ = 0;
};
