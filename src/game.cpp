#include <stdio.h>
#include <string.h>

#include "scene.h"

using namespace gfx;
using namespace scene;

namespace scene {
Palette pal;
int seasonNow;
}  // namespace scene

#ifdef PROF
#include <Arduino.h>
uint32_t prof[10]; static uint32_t pt;
#define P(i) {uint32_t n=micros(); prof[i]+=n-pt; pt=n;}
#else
#define P(i)
#endif

namespace {

constexpr float kStep = 1.0f / 60;
constexpr float kGravity = 900, kJump = 310;
constexpr float kSeasonLength = 2600;  // px
constexpr float kHogHalf = 7, kHogFeet = 5, kStandH = 19, kBallH = 13;
// Moments in the two ways a run can end, in seconds
constexpr float kLand = 0.58f, kSettle = 0.82f;                             // tripped
constexpr float kLunge = 0.6f, kBite = 0.95f, kDark = 1.25f, kFed = 1.65f;  // caught
constexpr float kIvyBottom = Game::kGround - 17, kOwlY = Game::kGround - 25;

// Deliberately smaller than the artwork: near misses should feel lucky, not unfair.
struct HitBox { float half, h; };
HitBox hitBox(Kind k) {
  switch (k) {
    case Kind::Stump: return {6, 9};
    case Kind::Rock: return {8, 7};
    case Kind::Thistle: return {5, 12};
    default: return {0, 0};
  }
}
bool wantsJump(Kind k) {
  return k == Kind::Stump || k == Kind::Rock || k == Kind::Thistle || k == Kind::Puddle || k == Kind::Toadstool;
}
bool wantsRoll(Kind k) { return k == Kind::Ivy || k == Kind::Owl || k == Kind::Leaves; }

}  // namespace

float Game::rnd() {
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return (rng_ >> 8) / 16777216.0f;
}

void Game::begin(uint32_t seed, const Save& save) {
  rng_ = seed ? seed : 1;
  save_ = save;
  save_.name[sizeof save_.name - 1] = 0;
  if (save_.volume > kMaxVolume) save_.volume = 0;
  mode_ = Mode::Title;
  modeTime_ = 0;
  updatePalette();
}

void Game::resetHog() {
  y_ = kGround;
  vy_ = 0;
  grounded_ = true;
  rolling_ = false;
  rollTime_ = rollCool_ = jumpBuf_ = coyote_ = squash_ = 0;
  safe_ = 0;
  carry_ = 0;
  for (auto& t : things_) t.kind = Kind::None;
  for (auto& p : pops_) p.life = 0;
  comboPop_ = nullptr;
}

void Game::start() {
  resetHog();
  runDist_ = score_ = 0;
  newBest_ = false;
  bumps_ = tally_ = 0;
  postUp_ = false;
  gap_ = 3;
  gloomX_ = -40;
  speed_ = mission_ < 0 ? 78 : kMissionList[mission_].speed;
  nextSpawn_ = 60;
  lastKind_ = Kind::None;
}

void Game::enter(Mode m) {
  // Falling leaves would look wrong in another season.
  for (auto& b : bits_) b.bit = Bit::None;
  mode_ = m;
  modeTime_ = 0;
  paused_ = false;
  if (m == Mode::Play) start();
  else resetHog();
  if (m == Mode::Map) enterMap();
  if (m != Mode::Map && m != Mode::Play && speed_ < 45) speed_ = 45;
}

void Game::debugMission(int m) {
  mission_ = m;
  enter(Mode::Play);
  updatePalette();
}

// ---------------------------------------------------------------- rules

Thing* Game::add(Kind k, float x, float y, int variant) {
  for (auto& t : things_)
    if (t.kind == Kind::None) {
      t = Thing{};
      t.kind = k;
      t.x = x;
      t.y = y;
      t.variant = (uint8_t)variant;
      return &t;
    }
  return nullptr;
}

void Game::foodLine(float x, float y, int n) {
  int type = (seasonNow == 0 ? (irnd(2) ? art::Acorn : art::Mushroom) : seasonNow == 1 ? art::Blueberry
              : seasonNow == 2 ? art::Strawberry : art::Apple);
  for (int i = 0; i < n; i++) add(Kind::Food, x + i * 17, y, type);
}

void Game::foodArc(float x, float top, int n) {
  int type = seasonNow == 1 ? art::Blueberry : seasonNow == 2 ? art::Strawberry : art::Apple;
  for (int i = 0; i < n; i++) {
    float u = i - (n - 1) * 0.5f;
    add(Kind::Food, x + u * 18, top + u * u * 7, type);
  }
}

void Game::spawn() {
  // Same order as the hazard bits in story.h.
  static const Kind menu[] = {Kind::Stump, Kind::Rock, Kind::Ivy, Kind::Thistle, Kind::Puddle,
                              Kind::Leaves, Kind::Toadstool, Kind::Owl};
  uint16_t mask;
  Kind need = Kind::None;
  bool feast = false;
  if (mission_ < 0) {  // free run: new hazards join gradually
    int unlocked = 3 + (int)(runDist_ / 450);
    mask = (uint16_t)((1 << (unlocked > 8 ? 8 : unlocked)) - 1);
  } else {
    const Mission& m = kMissionList[mission_];
    mask = m.hazards ? m.hazards : (uint16_t)EVERYTHING;
    if (m.goal == Goal::Piles) need = Kind::Leaves;
    if (m.goal == Goal::Bounce || m.goal == Goal::Golden) need = Kind::Toadstool;
    feast = m.goal == Goal::Gather || m.goal == Goal::Deliver;
  }
  Kind k = need;
  if (need == Kind::None || lastKind_ == need || irnd(5) < 2)
    for (int tries = 0; tries < 60; tries++) {
      int i = irnd(8);
      k = menu[i];
      if ((mask >> i & 1) && k != lastKind_) break;
      k = need != Kind::None ? need : lastKind_ != Kind::None ? lastKind_ : Kind::Stump;
    }
  lastKind_ = k;

  const float x = 268;
  switch (k) {
    case Kind::Ivy:
      add(k, x, kIvyBottom);
      if (irnd(2)) foodLine(x - 17, kGround - 9, 3);
      break;
    case Kind::Owl:
      // Flies faster than the ground scrolls; start further out so it arrives on cue.
      add(k, kHogX + (x - kHogX) * (speed_ + 25) / speed_, kOwlY);
      break;
    case Kind::Leaves:
      add(k, x, kGround);
      break;
    case Kind::Toadstool:
      add(k, x, kGround);
      if (irnd(3) == 0 || (mission_ >= 0 && kMissionList[mission_].goal == Goal::Golden))
        add(Kind::Golden, x + speed_ * 0.45f, 22);
      else
        foodArc(x + speed_ * 0.45f, 24, 3);
      break;
    default:
      add(k, x, kGround);
      if (irnd(5) < 3) foodArc(x, kGround - 56, 3);
  }
  float hard = clampf(runDist_ / 9000, 0, 1);
  float gap = speed_ * rnd(1.25f - 0.2f * hard, 2.1f - 0.6f * hard) + 30;
  if (k == Kind::Toadstool) gap += speed_ * 0.5f;
  if (gap > (feast ? 120 : 150) && (feast || irnd(3))) foodLine(x + gap * 0.5f - 10, kGround - 9, 2 + irnd(2));
  nextSpawn_ = gap;
}

void Game::emit(Bit b, float x, float y, float vx, float vy, float life, int variant) {
  Particle* p = &bits_[0];
  for (auto& q : bits_) {
    if (q.bit == Bit::None) { p = &q; break; }
    if (q.life < p->life) p = &q;
  }
  p->bit = b;
  p->variant = (uint8_t)variant;
  p->x = x;
  p->y = y;
  p->vx = vx;
  p->vy = vy;
  p->life = life;
  p->spin = rnd() * 6;
}

Popup* Game::popup(float x, float y, const char* s) {
  Popup* p = &pops_[0];
  for (auto& q : pops_)
    if (q.life < p->life) p = &q;
  snprintf(p->text, sizeof p->text, "%s", s);
  p->x = x;
  p->y = y;
  p->life = 0.8f;
  return p;
}

void Game::showPopup(const char* s) {
  if (!comboPop_ || comboPop_->life <= 0.15f) {
    comboPop_ = popup(kHogX + 4, y_ - 50 < 22 ? 22 : y_ - 50, s);
  } else {
    snprintf(comboPop_->text, sizeof comboPop_->text, "%s", s);
    comboPop_->life = 0.8f;
  }
}

void Game::award(int points) {
  if (mission_ >= 0) return;  // missions count their goal instead
  points *= carry_ > 1 ? carry_ : 1;
  score_ += points;
  // Quick pickups add up in a single popup instead of piling on top of each other.
  if (comboPop_ && comboPop_->life > 0.15f) combo_ += points;
  else combo_ = points;
  char s[12];
  snprintf(s, sizeof s, "+%d", combo_);
  showPopup(s);
}

void Game::hurt(Kind by) {
  bumps_++;
  sfx(by == Kind::Puddle ? Sfx::Splash : Sfx::Bump);
  shake_ = 0.35f;
  if (by == Kind::Puddle)
    for (int i = 0; i < 12; i++) emit(Bit::Splash, kHogX + rnd(-8, 8), kGround, rnd(-60, 60), rnd(-150, -60), 0.6f);
  else
    for (int i = 0; i < 8; i++) emit(Bit::Spark, kHogX + 10, y_ - 10, rnd(-90, 90), rnd(-90, 60), 0.35f);

  bool chased = mission_ >= 0 && kMissionList[mission_].rules & CHASE;
  if (chased) gap_ -= 1;
  if (chased ? gap_ > 0.5f : carry_ > 0) {
    // The spines take the hit: everything carried goes flying.
    for (int i = 0; i < carry_; i++)
      emit(Bit::Food, kHogX - 4, y_ - 16, rnd(-70, 70), rnd(-190, -110), 1.6f, carried_[i]);
    carry_ = 0;
    safe_ = 1.7f;
    for (auto& p : pops_) p.life = 0;
    comboPop_ = nullptr;
    popup(kHogX - 14, y_ - 44, "OUCH!");
    return;
  }
  mode_ = Mode::Over;
  caught_ = chased;
  felled_ = by;
  sfx(caught_ ? Sfx::Caught : Sfx::Tumble);
  modeTime_ = 0;
  rolling_ = false;
  crashY_ = y_;
  // Tripping carries the hedgehog 56 px, clear over whatever it hit.
  brake_ = caught_ ? 0.12f : clampf(speed_ * kStep / 56, 0.01f, 0.12f);
  if (!caught_)
    for (int i = 0; i < 5; i++) emit(Bit::Quill, kHogX, y_ - 14, rnd(-20, 90), rnd(-170, -80), 2.5f);
  y_ = kGround;
  if (mission_ < 0 && score() > save_.best) {
    save_.best = score();
    newBest_ = dirty_ = true;
  }
}

float Game::overReady() const { return caught_ ? 2.2f : 1.2f; }

void Game::stepOver() {
  auto now = [&](float t) { return modeTime_ >= t && modeTime_ - kStep < t; };
  if (caught_) {
    if (now(kBite)) shake_ = 0.3f;
    return;
  }
  if (now(kLand) || now(kSettle)) {
    bool first = modeTime_ < kSettle;
    if (first) shake_ = 0.25f;
    for (int i = 0; i < (first ? 10 : 4); i++) {
      if (felled_ == Kind::Puddle) emit(Bit::Splash, kHogX + rnd(-10, 10), kGround, rnd(-60, 60), rnd(-110, -40), 0.5f);
      else emit(Bit::Dust, kHogX + rnd(-14, 14), kGround, rnd(-50, 50), rnd(-35, -5), 0.6f);
    }
  }
}

void Game::collide() {
  float h = rolling_ ? kBallH : kStandH;
  for (auto& t : things_) {
    if (t.kind == Kind::None || t.used) continue;
    float dx = t.x - kHogX, ax = fabsf(dx);
    if (ax > 40) continue;
    switch (t.kind) {
      case Kind::Food:
      case Kind::Golden: {
        float dy = t.y - (y_ - 10);
        if (dx * dx + dy * dy > 15 * 15) break;
        bool gold = t.kind == Kind::Golden;
        sfx(gold ? Sfx::Golden : Sfx::Food);
        for (int i = 0; i < 6; i++) emit(Bit::Spark, t.x, t.y, rnd(-60, 60), rnd(-60, 60), 0.3f);
        if (gold) {
          while (carry_ < kMaxCarry) carried_[carry_++] = art::GoldenApple;
          award(20);
        } else {
          if (carry_ < kMaxCarry) {
            carried_[carry_++] = t.variant;
          } else {  // full: the freshest find replaces the oldest
            memmove(carried_, carried_ + 1, kMaxCarry - 1);
            carried_[kMaxCarry - 1] = t.variant;
          }
          award(10);
        }
        t.kind = Kind::None;
        if (gold) progress(Goal::Golden);
        progress(Goal::Gather);
        break;
      }
      case Kind::Post: break;
      case Kind::Leaves:
        if (rolling_ && ax < 14 && y_ > kGround - 10) {
          for (int i = 0; i < 20; i++)
            emit(Bit::Leaf, t.x + rnd(-12, 12), kGround - rnd(0, 9), rnd(-30, 110), rnd(-150, -40), 1.3f, irnd(3));
          t.kind = Kind::None;
          sfx(Sfx::Leaves);
          award(25);
          progress(Goal::Piles);
        }
        break;
      case Kind::Toadstool:
        if (vy_ > 0 && ax < 17 && y_ > kGround - 17 && y_ < kGround - 3) {
          vy_ = -390;
          grounded_ = false;
          coyote_ = 0;
          squash_ = -0.25f;
          t.t = 0.35f;
          t.used = true;
          sfx(Sfx::Bounce);
          award(15);
          progress(Goal::Bounce);
        }
        break;
      default: {
        if (safe_ > 0 || mode_ != Mode::Play) break;
        bool hit;
        if (t.kind == Kind::Puddle) hit = grounded_ && ax < 11;
        else if (t.kind == Kind::Ivy) hit = ax < 8 + kHogHalf && y_ - h < kIvyBottom;
        else if (t.kind == Kind::Owl) hit = ax < 8 + kHogHalf && y_ - h < t.y + 8 && y_ > t.y - 6;
        else {
          HitBox b = hitBox(t.kind);
          hit = ax < b.half + kHogFeet && y_ > kGround - b.h;
        }
        if (hit) {
          t.used = true;
          hurt(t.kind);
          if (mode_ != Mode::Play) return;
        }
      }
    }
  }
}

void Game::step(float dt, const Input& in) {
  bool jumpHit = in.jump && !prev_.jump, rollHit = in.roll && !prev_.roll;

  jumpBuf_ = jumpHit ? 0.12f : jumpBuf_ - dt;
  coyote_ = grounded_ ? 0.08f : coyote_ - dt;
  if (jumpBuf_ > 0 && coyote_ > 0) {
    sfx(Sfx::Jump);
    vy_ = -kJump;
    grounded_ = rolling_ = false;
    jumpBuf_ = coyote_ = 0;
    squash_ = -0.22f;
    for (int i = 0; i < 4; i++) emit(Bit::Dust, kHogX - 6, kGround, rnd(-50, 0), rnd(-30, -5), 0.4f);
  }

  if (!grounded_) {
    if (rollHit) {  // dive
      if (!rolling_) sfx(Sfx::Roll);
      rolling_ = true;
      rollTime_ = 0;
      if (vy_ < 260) vy_ = 260;
    }
    float g = kGravity;
    if (vy_ < 0 && !in.jump && vy_ > -kJump) g *= 1.5f;  // lower hop on early release
    vy_ += g * dt;
    y_ += vy_ * dt;
    if (y_ >= kGround) {
      y_ = kGround;
      squash_ = 0.28f;
      grounded_ = true;
      vy_ = 0;
      for (int i = 0; i < 5; i++) emit(Bit::Dust, kHogX + rnd(-8, 8), kGround, rnd(-50, 30), rnd(-30, -5), 0.4f);
    }
  } else {
    rollCool_ -= dt;
    if (!rolling_ && rollCool_ <= 0 && in.roll && rollTime_ == 0) {
      sfx(Sfx::Roll);
      rolling_ = true;
      for (int i = 0; i < 4; i++) emit(Bit::Dust, kHogX - 6, kGround, rnd(-60, -10), rnd(-30, -5), 0.4f);
    }
  }
  if (!in.roll && !rolling_) rollTime_ = 0;
  if (rolling_) {
    rollTime_ += dt;
    bool done = rollTime_ > 0.4f && (!in.roll || rollTime_ > 1.3f);
    // Never uncurl directly beneath something.
    for (auto& t : things_)
      if ((t.kind == Kind::Ivy || t.kind == Kind::Owl) && fabsf(t.x - kHogX) < 24) done = false;
    if (done && grounded_) {
      rolling_ = false;
      rollCool_ = 0.18f;
      squash_ = -0.15f;
    }
    if (grounded_ && irnd(5) == 0) emit(Bit::Dust, kHogX - 8, kGround, rnd(-40, -10), rnd(-25, -5), 0.35f);
  }

  collide();
}

void Game::update(float frame, const Input& in) {
  if (in.key) onKey(in.key);
  // Fixed step keeps the feel identical whatever the frame rate.
  acc_ += frame > 0.1f ? 0.1f : frame;
  while (acc_ >= kStep) {
    acc_ -= kStep;
    tick(kStep, in);
    prev_ = in;
  }
  updatePalette();
}

void Game::tick(float dt, const Input& in) {
  bool jump = in.jump && !prev_.jump, roll = in.roll && !prev_.roll, pause = in.pause && !prev_.pause;
  bool back = in.back && !prev_.back;
  int dir = (in.right && !prev_.right) - (in.left && !prev_.left);
  time_ += dt;
  if (volumeShown_ > 0) volumeShown_ -= dt;
  if (batteryShown_ > 0) batteryShown_ -= dt;
  if (noticeShown_ > 0) noticeShown_ -= dt;
  if (quiet_ > 0) quiet_ -= dt;
  if (fade_ > 0) {  // screens change at the darkest moment; keys wait until it clears
    bool before = fade_ > kFade / 2;
    fade_ -= dt;
    if (before && fade_ <= kFade / 2) enter(next_);
    jump = roll = pause = back = false;
    dir = 0;
  }
  if (mode_ == Mode::Play && paused_) {
    if (jump || roll || pause) {
      paused_ = false;
      sfx(Sfx::Click);
    }
    return;
  }
  if (mode_ == Mode::Play && pause) {
    paused_ = true;
    sfx(Sfx::Click);
    return;
  }
  modeTime_ += dt;

  float want = 45;
  switch (mode_) {
    case Mode::Title:
      if (jump && !erasing_ && quiet_ <= 0) {
        sfx(Sfx::Click);
        if (save_.name[0]) go(Mode::Map);
        else {
          draft_[0] = 0;
          go(Mode::Name);
        }
      }
      break;
    case Mode::Name: break;  // typing arrives through onKey
    case Mode::Story:
      pageTime_ += dt;
      if (jump) storyAdvance(false);
      else if (back) storyAdvance(true);
      break;
    case Mode::Map:
      want = 0;
      stepMap(dt, dir, jump);
      if (back) go(Mode::Title);
      break;
    case Mode::Play:
      step(dt, in);
      want = mission_ < 0 ? clampf(78 + runDist_ * 0.0055f, 78, 155)
                          : kMissionList[mission_].speed + clampf(runDist_ * 0.002f, 0, 10);
      break;
    case Mode::Won:
      step(dt, Input());
      want = 70;
      if (jump && modeTime_ > 1.9f) {
        advance_ = node_ == mission_ + 1;
        const Mission& m = kMissionList[mission_];
        goalPage_ = false;
        tell(m.speaker, m.thanks, Mode::Map);
        go(m.thanks[0] ? Mode::Story : Mode::Map);
      }
      break;
    case Mode::Ending:
      want = 0;
      stepEnding(jump, back);
      break;
    case Mode::Over:
      want = 0;
      stepOver();
      if (modeTime_ > overReady()) {
        if (jump || back) sfx(Sfx::Click);
        if (jump) go(Mode::Play);
        else if (back) go(Mode::Map);
      }
      break;
  }

  speed_ += (want - speed_) * (mode_ == Mode::Over ? brake_ : want == 0 ? 0.12f : 0.05f);
  float dx = speed_ * dt;
  dist_ += dx;
  if (dist_ > 100000) dist_ -= 100000;  // keep float precision
  if (mode_ == Mode::Play) {
    runDist_ += dx;
    score_ += dx * 0.1f;
    float left = 1e9f;  // px to the end of the road
    if (mission_ >= 0) {
      const Mission& m = kMissionList[mission_];
      if (m.goal == Goal::Reach || (m.goal == Goal::Deliver && carry_ >= m.carry)) left = m.amount * 10 - runDist_;
      if (m.rules & CHASE) gap_ = clampf(gap_ + dt * 0.1f, 0, 3);
      if (m.goal == Goal::Reach && !postUp_ && left < W + 20 - kHogX) {
        postUp_ = true;
        add(Kind::Post, kHogX + left + 8, kGround);
      }
    }
    nextSpawn_ -= dx;
    if (nextSpawn_ <= 0 && left > 300) spawn();  // the last stretch is clear
  }
  gloomX_ += (50 - gap_ * 20 - gloomX_) * 0.06f;
  for (auto& t : things_) {
    if (t.kind == Kind::None) continue;
    t.x -= dx;
    if (t.kind == Kind::Owl) t.x -= dt * (mode_ == Mode::Play ? 25 : mode_ == Mode::Over ? 110 : 0);
    if (t.t > 0) t.t -= dt;
    if (t.x < -30) t.kind = Kind::None;
  }
  gait_ += dt * (4 + speed_ * 0.11f);
  if (gait_ > 200 * PI_F) gait_ -= 200 * PI_F;
  spin_ += dt * speed_ * 0.12f;
  if (spin_ > 2 * PI_F) spin_ -= 2 * PI_F;
  squash_ *= 0.86f;
  if (safe_ > 0) safe_ -= dt;
  if (shake_ > 0) shake_ -= dt;
  checkGoal();
  if (mode_ != Mode::Map) ambient(dt);
  moveParticles(dt);
}

void Game::ambient(float dt) {
  ambientTimer_ -= dt;
  if (ambientTimer_ > 0) return;
  switch (seasonNow) {
    case 0:
      ambientTimer_ = 0.32f;
      emit(Bit::Leaf, rnd(20, 330), -4, rnd(-25, -5), rnd(18, 30), 6, irnd(3));
      break;
    case 1:
      ambientTimer_ = 0.1f;
      emit(Bit::Snow, rnd(0, 330), -3, rnd(-20, 0), rnd(20, 42), 6, irnd(3));
      break;
    case 2:
      ambientTimer_ = 0.25f;
      emit(Bit::Leaf, rnd(20, 330), -4, rnd(-35, -10), rnd(14, 26), 7, 3);
      break;
    default:
      ambientTimer_ = 0.5f;
      emit(Bit::Leaf, rnd(120, 300), rnd(50, 95), rnd(-14, 4), rnd(-6, 2), 4, 4);
  }
}

void Game::moveParticles(float dt) {
  for (auto& p : bits_) {
    if (p.bit == Bit::None) continue;
    p.life -= dt;
    p.spin += dt * 3;
    float scroll = p.bit == Bit::Spark ? 0 : speed_ * (p.bit == Bit::Snow ? 0.5f : 0.85f);
    p.x += (p.vx - scroll) * dt;
    p.y += p.vy * dt;
    if (p.bit == Bit::Splash || p.bit == Bit::Food || p.bit == Bit::Quill) p.vy += 420 * dt;
    if (p.bit == Bit::Leaf) {
      if (p.vy < 24 && p.variant < 4) p.vy += 200 * dt;
      p.vx *= 0.99f;
      p.x += fsin(p.spin) * 14 * dt;
    }
    if (p.bit == Bit::Food && p.y > kGround - 3 && p.vy > 0) {
      p.y = kGround - 3;
      p.vy *= -0.55f;
    }
    if (p.bit == Bit::Quill && p.y > kGround - 1 && p.vy > 0) {  // stays where it falls
      p.y = kGround - 1;
      p.vx = p.vy = 0;
      p.spin = 0.2f;
    }
    if (p.life <= 0 || p.x < -10 || p.y > kGround + 12) p.bit = Bit::None;
  }
  for (auto& p : pops_)
    if (p.life > 0) {
      p.life -= dt;
      if (p.y > 20) p.y -= 12 * dt;
    }
}

// ---------------------------------------------------------------- scenery

void Game::updatePalette() {
  // Missions keep to their season; the free run travels through the year.
  if (mission_ >= 0 || (mode_ != Mode::Play && mode_ != Mode::Over)) {
    seasonNow = chapterSeason();
    pal = seasonPalette((float)seasonNow);
    if (mission_ >= 0 && kMissionList[mission_].rules & DARK && seasonNow != 1) {  // lantern missions are at night
      const Col night = 0x10183C;
      for (Col* c : {&pal.far, &pal.mid, &pal.bush}) *c = mix(*c, night, 0.55f);
      for (Col* c : {&pal.leafA, &pal.leafB, &pal.leafC, &pal.trunk, &pal.grass, &pal.grassDark, &pal.dirt, &pal.dirtDark})
        *c = mix(*c, night, 0.35f);
      pal.skyTop = 0x121A42;
      pal.skyLow = 0x4A689C;
      pal.sun = 0xF6F4E0;
      pal.night = 1;
    }
    return;
  }
  float s = runDist_ / kSeasonLength;
  int i = (int)s;
  float t = clampf((s - i - 0.84f) / 0.16f, 0, 1);
  pal = seasonPalette((float)(i & 3) + (t < 1 ? t : 0.999f));
  seasonNow = (t > 0.5f ? i + 1 : i) & 3;
}

void Game::drawSky() {
  vgrad(0, 104, pal.skyTop, pal.skyLow);
  rect(0, 104, W, 8, pal.skyLow);
  if (pal.night > 0.05f)
    for (int i = 0; i < 34; i++) {
      float tw = 0.55f + 0.45f * fsin(time_ * 2 + i * 1.9f);
      int x = (int)(hash(i) % W), y = (int)(hash(i + 99) % 62);
      pixel(x, y, 0xFFFFFF, pal.night * tw);
      if (i % 7 == 0) {
        pixel(x - 1, y, 0xCFE0FF, pal.night * tw * 0.5f);
        pixel(x + 1, y, 0xCFE0FF, pal.night * tw * 0.5f);
        pixel(x, y - 1, 0xCFE0FF, pal.night * tw * 0.5f);
        pixel(x, y + 1, 0xCFE0FF, pal.night * tw * 0.5f);
      }
    }
  // Low sun in autumn, high in summer; becomes a crescent moon at night.
  const float sx = 172, sy = seasonNow == 0 ? 58 : 38;
  float sunY = sunY_ += (sy - sunY_) * 0.02f;
  if (pal.night < 0.5f) glow(sx, sunY, 48, pal.sun, 0.55f);
  circle(sx, sunY, 12, pal.sun);
  if (pal.night > 0.05f) circle(sx + 5, sunY - 3, 10.5f, mix(pal.skyTop, pal.skyLow, (sunY - 3) / 104), pal.night);
  if (pal.night >= 0.5f) glow(sx, sunY, 48, pal.sun, 0.4f);  // over the cut-out, so no hard disc shows
  // Clouds
  Col cloud = mix(pal.skyLow, 0xFFFFFF, 0.55f * (1 - pal.night) + 0.08f);
  for (int i = 0; i < 4; i++) {
    float span = 320, x = fmodf(i * 87.0f + 900 - fmodf(dist_ * 0.06f + time_ * 2, span) , span) - 40;
    float y = 24 + (float)(hash(i + 5) % 30), k = 0.8f + (hash(i + 8) % 5) * 0.12f;
    float a = 0.75f - pal.night * 0.45f;
    ellipse(x, y + 3 * k, 22 * k, 4 * k, 0, cloud, a);
    circle(x - 7 * k, y, 6 * k, cloud, a);
    circle(x + 4 * k, y - 2 * k, 8 * k, cloud, a);
  }
}

void Game::drawHills() {
  // Two bands of rolling hills, the farther one fading into the sky.
  float o1 = dist_ * 0.08f, o2 = dist_ * 0.2f;
  Col far2 = mix(pal.far, pal.skyLow, 0.35f), ridge = mix(pal.mid, pal.leafC, 0.35f);
  for (int x = 0; x < W; x++) {
    float a = x + o1, b = x + o2;
    float h1 = 70 + fsin(a * 0.021f) * 9 + fsin(a * 0.047f + 1) * 5;
    float h2 = 87 + fsin(b * 0.026f + 2) * 7 + fsin(b * 0.061f) * 3;
    int y1 = (int)h1, y2 = (int)h2;
    pixel(x, y1, pal.far, 1 - (h1 - y1));
    int split = y1 + 9;
    if (split > y2) split = y2;
    column(x, y1 + 1, split, pal.far);
    if (y2 > split) column(x, split, y2, mix(pal.far, far2, (float)(y2 - split) / 20));
    pixel(x, y2, ridge, 1 - (h2 - y2));
    column(x, y2 + 1, y2 + 3, ridge);
    column(x, y2 + 3, 111, pal.mid);
  }
  // Tiny firs on the middle hills
  int first = (int)floorf(o2 / 13);
  Col fir = mix(pal.mid, pal.leafB, 0.45f), cap = mix(fir, 0xFFFFFF, 0.6f);
  for (int i = first; i < first + 21; i++) {
    if (hash01(i, 3) < 0.35f) continue;
    float b = i * 13 + hash01(i, 1) * 8, x = b - o2;
    float y = 89 + fsin(b * 0.026f + 2) * 7 + fsin(b * 0.061f) * 3, h = 9 + hash01(i, 2) * 6;
    tri(x, y - h, x - 3.6f, y, x + 3.6f, y, fir);
    if (pal.snow > 0.05f) tri(x, y - h, x - 1.6f, y - h * 0.5f, x + 1.6f, y - h * 0.5f, cap, pal.snow);
  }
}

void Game::drawForest() {
  float o = dist_ * 0.45f;
  const float pitch = 47;
  int first = (int)floorf(o / pitch) - 1;
  Col barkLit = mix(pal.trunk, pal.leafC, 0.25f);
  for (int i = first; i < first + 8; i++) {
    float x = i * pitch + hash01(i, 11) * 22 - o, k = 0.8f + hash01(i, 12) * 0.35f;
    float sway = fsin(time_ * 1.1f + i) * 0.8f;
    if (hash01(i, 13) < 0.4f) {  // fir
      float h = 58 * k;
      line(x, 112, x, 100, 2.2f, 2, pal.trunk);
      for (int j = 0; j < 3; j++) {
        float ty = 104 - j * h * 0.25f, w = (17 - j * 4) * k, th = h * 0.42f;
        tri(x + sway * (j + 1) * 0.4f, ty - th, x - w, ty, x + w, ty, mix(pal.leafB, pal.mid, 0.12f));
        tri(x + sway * (j + 1) * 0.4f, ty - th, x - w, ty, x - w * 0.15f, ty, pal.leafA);
        if (pal.snow > 0.05f)
          tri(x + sway * (j + 1) * 0.4f, ty - th, x - w * 0.5f, ty - th * 0.45f, x + w * 0.5f, ty - th * 0.45f, 0xF2F8FF, pal.snow);
      }
    } else {  // broadleaf
      float cy = 68 - 8 * (k - 0.8f) / 0.35f, r = 15 * k;
      line(x, 113, x, cy, 3.6f * k, 2.2f * k, pal.trunk);
      line(x - 1, 112, x - 1, cy, 1.2f * k, 0.8f * k, barkLit);
      line(x, cy + 18, x + 9 * k, cy + 6, 1.5f, 1, pal.trunk);
      x += sway;
      circle(x + 9 * k, cy + 4, r * 0.8f, pal.leafB);
      circle(x - 9 * k, cy + 5, r * 0.78f, pal.leafB);
      circle(x, cy - 4, r, pal.leafB);
      circle(x - 2, cy - 5, r * 0.82f, pal.leafA);
      circle(x - 10 * k, cy + 3, r * 0.55f, pal.leafA);
      circle(x + 7 * k, cy + 2, r * 0.5f, pal.leafA);
      circle(x - 5 * k, cy - 9 * k, r * 0.38f, pal.leafC);
      circle(x - 12 * k, cy, r * 0.22f, pal.leafC);
      circle(x + 5 * k, cy - 2, r * 0.2f, pal.leafC);
    }
  }
  // Hedge row hides the tree feet
  float ob = dist_ * 0.65f;
  first = (int)floorf(ob / 15) - 1;
  Col lit = mix(pal.bush, pal.leafC, 0.3f), deep = mix(pal.bush, pal.trunk, 0.3f);
  for (int i = first; i < first + 19; i++) {
    float x = i * 15 + hash01(i, 21) * 8 - ob, r = 7 + hash01(i, 22) * 5;
    circle(x, 110, r + 1, deep);
    circle(x - 1.5f, 109, r - 1.5f, pal.bush);
    circle(x - 3, 106, r * 0.35f, lit);
  }
}

void Game::drawGround() {
  int g = (int)kGround;
  rect(0, g, W, H - g, pal.dirt);
  rect(0, H - 6, W, 6, pal.dirtDark);
  // Pebbles and roots
  int first = (int)floorf(dist_ / 19);
  for (int i = first; i < first + 15; i++) {
    float x = i * 19 + hash01(i, 31) * 14 - dist_, y = g + 11 + hash01(i, 32) * 10;
    ellipse(x, y, 2 + hash01(i, 33) * 2, 1.4f, 0, pal.dirtDark);
    pixel((int)x, (int)y - 1, mix(pal.dirt, 0xFFFFFF, 0.25f));
  }
  // Turf with a scalloped lower edge
  rect(0, g, W, 5, pal.grass);
  first = (int)floorf(dist_ / 9);
  for (int i = first; i < first + 29; i++) {
    float x = i * 9 - dist_;
    circle(x, g + 5.5f, 4.4f, pal.grassDark);
    circle(x, g + 4, 4.4f, pal.grass);
  }
  rect(0, g, W, 1, mix(pal.grass, 0xFFFFFF, 0.45f));
  // Tufts and flowers
  first = (int)floorf(dist_ / 12);
  for (int i = first; i < first + 22; i++) {
    float x = i * 12 + hash01(i, 41) * 9 - dist_, q = hash01(i, 42);
    if (q < 0.6f) {
      Col c = q < 0.3f ? pal.grass : pal.grassDark;
      line(x, g + 1, x - 2, g - 3, 0.7f, 0.2f, c);
      line(x + 1, g + 1, x + 1, g - 5, 0.7f, 0.2f, c);
      line(x + 2, g + 1, x + 4, g - 3, 0.7f, 0.2f, c);
    } else if (q > 0.86f && pal.snow < 0.5f) {
      line(x, g + 1, x, g - 5, 0.5f, 0.4f, pal.grassDark);
      circle(x, g - 6, 1.9f, q > 0.93f ? 0xFFFFFF : pal.leafC, 1 - pal.snow);
      circle(x, g - 6, 0.7f, 0xFFC93C, 1 - pal.snow);
    }
  }
}

void Game::drawForeground() {
  // Out-of-focus blades sweep past at the very bottom for depth.
  float o = dist_ * 1.5f;
  int first = (int)floorf(o / 70) - 1;
  Col c = mix(pal.grassDark, kInk, 0.45f);
  for (int i = first; i < first + 6; i++) {
    float x = i * 70 + hash01(i, 51) * 50 - o;
    for (int j = -2; j <= 2; j++)
      line(x + j * 4, H + 2, x + j * 7.5f, H - 13 + (j < 0 ? -j : j) * 3.0f, 2.2f, 0.4f, c);
  }
}

void Game::drawThing(const Thing& t) {
  switch (t.kind) {
    case Kind::Stump: art::stump(t.x, kGround, pal); break;
    case Kind::Rock: art::rock(t.x, kGround, pal); break;
    case Kind::Thistle: art::thistle(t.x, kGround, pal, time_); break;
    case Kind::Puddle: art::puddle(t.x, kGround, pal, time_); break;
    case Kind::Ivy: art::ivy(t.x, kIvyBottom, pal, time_); break;
    case Kind::Leaves: art::leafPile(t.x, kGround, pal); break;
    case Kind::Toadstool: art::toadstool(t.x, kGround, t.t > 0 ? fsin(t.t * 18) * t.t * 2.8f : 0); break;
    case Kind::Post: art::lanternPost(t.x, kGround, time_); break;
    case Kind::Owl: {
      float dive = clampf((t.x - 110) * 0.3f, 0, 60);  // glides in from above
      art::owl(t.x, t.y - dive + fsin(time_ * 5) * 1.2f, time_);
      break;
    }
    case Kind::Food:
    case Kind::Golden: {
      float y = t.y + fsin(time_ * 4 + t.x * 0.04f) * 1.5f;
      bool gold = t.kind == Kind::Golden;
      glow(t.x, y, gold ? 15 : 10, gold ? kGold : 0xFFFFFF, gold ? 0.8f : 0.4f);
      art::food(gold ? (int)art::GoldenApple : t.variant, t.x, y, gold ? 6.0f : 4.8f);
      break;
    }
    default: break;
  }
}

void Game::drawParticles(bool front) {
  for (auto& p : bits_) {
    if (p.bit == Bit::None) continue;
    bool f = p.bit != Bit::Leaf && p.bit != Bit::Snow;
    if (f != front) continue;
    float a = clampf(p.life * 3, 0, 1);
    switch (p.bit) {
      case Bit::Leaf: {
        if (p.variant == 4) {  // drifting pollen
          glow(p.x, p.y, 4, 0xFFF6A0, a * 0.7f);
          pixel((int)p.x, (int)p.y, 0xFFFFE0, a);
          break;
        }
        Col c = p.variant == 0 ? pal.leafA : p.variant == 1 ? pal.leafB : pal.leafC;
        if (p.variant == 3) c = 0xFFC4DA;
        ellipse(p.x, p.y, 2.8f, 0.7f + fabsf(fsin(p.spin * 1.3f)) * 1.1f, p.spin, c, a);
        break;
      }
      case Bit::Snow: circle(p.x, p.y, 0.6f + p.variant * 0.45f, 0xFFFFFF, 0.9f * a); break;
      case Bit::Dust: circle(p.x, p.y, 3.2f - p.life * 4, mix(pal.grass, 0xFFFFFF, 0.5f), a * 0.55f); break;
      case Bit::Splash: circle(p.x, p.y, 1.4f, 0xBCE6FF, a); break;
      case Bit::Food: art::food(p.variant, p.x, p.y, 3.6f); break;
      case Bit::Quill: art::quill(p.x, p.y, p.spin * 2); break;
      case Bit::Spark: circle(p.x, p.y, 1 + p.life * 3, 0xFFF3B0, a); break;
      default: break;
    }
  }
}

void Game::drawHog() {
  if (mode_ == Mode::Over) {
    if (caught_) return;  // see drawCaught
    // Head over heels, one small bounce, then flat on its back.
    float t = modeTime_, x = kHogX, y = kGround - 3, tilt = PI_F;
    if (t < kLand) {
      float p = t / kLand;
      y = crashY_ + (y - crashY_) * p - 34 * 4 * p * (1 - p);
      tilt = 3 * PI_F * p;
    } else if (t < kSettle) {
      float p = (t - kLand) / (kSettle - kLand);
      y -= 7 * 4 * p * (1 - p);
      tilt += 0.3f * fsin(p * PI_F);
    } else {
      tilt += fsin((t - kSettle) * 7) * (0.05f + 0.3f * fmaxf(0, 1 - (t - kSettle)));
    }
    float lift = clampf((kGround - y) / 60, 0, 1);
    ellipse(x, kGround + 2, 15 * (1 - lift * 0.5f), 2.2f, 0, mix(pal.grassDark, kInk, 0.4f), 0.6f - lift * 0.35f);
    art::HogPose p;
    p.limp = true;
    p.tilt = tilt;
    // Mostly still, with a twitch now and then
    p.gait = t < kSettle ? t * 25 : fmodf(t, 1.9f) < 0.4f ? t * 38 : 0;
    float a = time_ * 3.2f;
    auto stars = [&](bool front) {
      for (int i = 0; t > kSettle && i < 4; i++) {
        float b = a + i * PI_F / 2, s = fsin(b);
        if ((s > 0) == front) art::star(x - 11 + fcos(b) * 14, 87 + s * 4, 3.6f + s * 0.9f, front ? kGold : 0xD9A23A);
      }
    };
    stars(false);
    art::hog(x, y, 1, p, nullptr, 0);
    stars(true);
    return;
  }
  float lift = (kGround - y_) / 60;
  ellipse(kHogX, kGround + 2, 13 * (1 - lift * 0.5f), 2.2f, 0, mix(pal.grassDark, kInk, 0.4f), 0.6f - lift * 0.35f);
  if (safe_ > 0 && fmodf(safe_, 0.16f) > 0.09f) return;  // blinking while safe
  if (rolling_) {
    art::ball(kHogX, y_, 1, spin_, carried_, carry_);
    return;
  }
  art::HogPose p;
  p.gait = gait_;
  p.squash = squash_;
  p.airborne = !grounded_;
  p.tilt = grounded_ ? 0 : clampf(vy_ * 0.0011f, -0.32f, 0.3f);
  p.blink = fmodf(time_, 3.1f) < 0.12f;
  art::hog(kHogX, y_, 1, p, carried_, carry_);
}

// ---------------------------------------------------------------- screens

void Game::drawHud() {
  char s[16];
  if (mission_ >= 0) drawGoalHud();
  else {
    snprintf(s, sizeof s, "%d", score());
    textShadow(5, 4, s, kCream, kInk, 2);
  }
  // Pantry: one slot per item carried; more items multiply points.
  for (int i = 0; i < kMaxCarry; i++) {
    float x = W - 9 - (kMaxCarry - 1 - i) * 14.0f;
    circle(x, 10, 6, kInk, 0.42f);
    if (i < carry_) art::food(carried_[i], x, 10.5f, 4.6f);
  }
  if (carry_ > 1 && mission_ < 0) {
    snprintf(s, sizeof s, "X%d", carry_);
    textShadow(W - 72 - textWidth(s, 2) - 6, 4, s, kGold, kInk, 2);
  }
  for (auto& p : pops_)
    if (p.life > 0) {
      int x = (int)p.x - textWidth(p.text, 2) / 2;
      textShadow(x < 2 ? 2 : x, (int)p.y, p.text, p.text[0] == 'O' ? 0xFF8A70 : kGold, kInk, 2);
    }
  // Coaching for the first stretch of each run
  if (runDist_ < 1500 && mission_ < kPerChapter) {
    const Thing* next = nullptr;
    for (auto& t : things_)
      if ((wantsJump(t.kind) || wantsRoll(t.kind)) && t.x > kHogX - 8 && t.x < 215 && (!next || t.x < next->x)) next = &t;
    if (next) textCenter(W / 2, 119, wantsJump(next->kind) ? "SPACE: JUMP" : "HOLD _: ROLL", kCream, kInk, 2);
  }
  // A reminder that stays in the corner while the battery is low
  if (battery_ >= 0 && battery_ <= kLowBattery && fmodf(time_, 1.4f) < 0.9f) drawBatteryIcon(W - 27, 119);
  if (paused_) {
    rect(0, 0, W, H, kInk, 0.5f);
    textCenter(W / 2, 28, "PAUSED", kCream, kInk, 4);
    textCenter(W / 2, 70, "SPACE: GO ON", kGold, kInk, 2);
    textCenter(W / 2, 92, "M: MAP", kGold, kInk, 2);
  }
}

void Game::drawTitle() {
  const char* name = "HEDGEHOG";
  int x = (W - textWidth(name, 4)) / 2, y = 28;
  // Quills bristling from the lettering
  for (int i = 0; i < 27; i++) {
    float u = i / 26.0f * 2 - 1, bx = W / 2 + u * 90;
    float len = 11 - u * u * 4 + fsin(time_ * 3 + i * 0.8f) * 1.3f;
    line(bx, y + 6, bx + u * 7, y - len, 3.4f, 0.4f, 0x35211C);
    line(bx, y + 4, bx + u * 6, y - len + 3, 1.3f, 0.3f, 0xC9976A);
  }
  textLogo(x, y, name, 0xFFF3CF, 0xF2A24A, 0x35211C, 4);

  if (fmodf(time_, 1.2f) < 0.85f) textCenter(W / 2 + 22, 74, "PRESS SPACE", 0xFFFFFF, kInk, 2);
  char s[24];
  if (battery_ >= 0) {
    snprintf(s, sizeof s, "%d%%", battery_);
    textShadow(W - 30 - textWidth(s, 2), 2, s, battery_ <= kLowBattery ? 0xFF8A70 : kCream, kInk, 2);
    drawBatteryIcon(W - 26, 3);
  }
  switch ((int)(time_ / 2.6f) % (save_.name[0] ? 7 : 4)) {
    case 0: snprintf(s, sizeof s, "SPACE OR ^: JUMP"); break;
    case 1: snprintf(s, sizeof s, "HOLD _: ROLL UP"); break;
    case 2: snprintf(s, sizeof s, "CARRY FOOD = SAFE"); break;
    case 3: snprintf(s, sizeof s, "- +: SOUND"); break;
    case 4: snprintf(s, sizeof s, "HELLO, %s!", save_.name); break;
    case 5: snprintf(s, sizeof s, "N: CHANGE NAME"); break;
    default: snprintf(s, sizeof s, "R: ERASE ALL");
  }
  textCenter(W / 2, 119, s, kCream, kInk, 2);
}

void Game::drawOver() {
  float t = clampf((modeTime_ - overReady() + 0.3f) * 3, 0, 1);
  if (t <= 0) return;
  t = 1 - (1 - t) * (1 - t);
  int x = 88, y = (int)(-90 + t * 104);
  const Col band = caught_ ? 0x8C1424 : 0xE27A30;
  roundRect(x - 2, y - 2, 146, 88, 9, kInk, 0.85f);
  roundRect(x, y, 142, 84, 7, 0xFFF1D2);
  roundRect(x, y, 142, 24, 7, band);
  rect(x, y + 14, 142, 10, band);
  const char* title = caught_ ? "DEVOURED!" : felled_ == Kind::Puddle ? "SPLAT!" : felled_ == Kind::Ivy ? "TANGLED!"
                      : felled_ == Kind::Owl ? "CLAWED!" : "TRIPPED!";
  textCenter(x + 71, y + 5, title, 0xFFFFFF, caught_ ? 0x2A0408 : 0x7E3414, 2);
  char s[20];
  if (mission_ >= 0) snprintf(s, sizeof s, "%d/%d", goalNow(), goalTarget());
  else snprintf(s, sizeof s, "%d", score());
  int w = textWidth(s, 4) > 134 ? 2 : 4;
  textGrad(x + 71 - textWidth(s, w) / 2, y + 30, s, 0x8A4A2A, 0x4A2418, w);
  if (newBest_) {
    if (fmodf(time_, 0.6f) < 0.42f) textCenter(x + 71, y + 65, "NEW BEST!", kGold, 0x7E3414, 2);
  } else {
    if (mission_ >= 0) snprintf(s, sizeof s, goalNow() * 10 >= goalTarget() * 7 ? "SO CLOSE!" : "TRY AGAIN!");
    else snprintf(s, sizeof s, "BEST %d", save_.best);
    text(x + 71 - textWidth(s, 2) / 2, y + 65, s, 0x9A6B4C, 2);
  }
  if (modeTime_ > overReady())
    textCenter(W / 2, 119, fmodf(modeTime_, 4) < 2.4f ? "SPACE: RUN AGAIN" : "ESC: MAP", kCream, kInk, 2);
}

void Game::drawCaught() {
  const float t = modeTime_;
  if (t < kBite) {
    // The light dies, something rises behind, and then it is everywhere.
    float dread = clampf(t / kLunge, 0, 1), rush = clampf((t - kLunge) / (kBite - kLunge), 0, 1);
    rush *= rush;
    lantern(kHogX, 92, 60 - dread * 34, 150 - dread * 72, 0x040208, 0.97f);
    float k = 1 + dread * 0.8f + rush * 5.5f;
    auto face = [&] {
      art::gloomFace(26 + rush * 94 + fsin(t * 60) * dread, 88 - dread * 32 - rush * 4, k, dread * 0.35f + rush * 0.65f, time_);
    };
    if (rush <= 0) face();
    art::HogPose p;
    p.scared = true;
    art::hog(kHogX + fsin(t * 75) * 0.9f, kGround, 1, p, carried_, carry_);
    if (rush > 0) face();
    if (t > kBite - 0.13f) art::jaws((kBite - t) / 0.13f);
    return;
  }
  if (t < kDark) {
    float a = (t - kBite) / (kDark - kBite);
    art::jaws(0);
    rect(0, 0, W, H, t < kBite + 0.05f ? 0xFF2010 : 0x040208, t < kBite + 0.05f ? 0.6f : clampf(a * 1.6f, 0, 1));
    return;
  }
  // Fed and pleased. Its supper is still looking around in there.
  lantern(46, 78, 34, 104, 0x040208, 0.96f);
  float kick = fmodf(t, 1.7f) < 0.35f ? fsin(fmodf(t, 1.7f) * 18) : 0, breath = fsin(t * 2.2f);
  for (int i = 0; i < 6; i++)
    circle(46 + (i - 2.5f) * 13, 106 + fsin(time_ * 2 + i) * 2, 9, 0x3A2560, 0.6f);
  ellipse(46, 88, 34 + breath, 25 + breath, 0, 0x3A2560);
  ellipse(46, 88, 32.5f + breath, 23.5f + breath, 0, 0x120A22);
  if (kick != 0) circle(64, 86, 15 + kick * 5, 0x120A22);
  float chew = t < 3.4f ? 0.16f + 0.16f * fsin(t * 13) : 0.04f;
  art::gloomFace(46, 58 + breath, 1.5f, chew, time_);
  if (fmodf(t, 2.3f) > 0.16f)
    for (int i = 0; i < 2; i++) {
      float x = 41 + i * 9 + kick * 2, look = fsin(t * 1.9f) * 1.3f;
      circle(x, 95 - kick * 2, 3.3f, 0xFFFFFF);
      circle(x + look, 95 - kick * 2, 1.4f, kInk);
    }
  for (int i = 0; i < 5; i++) art::quill(12 + i * 16.0f, 113 + (i & 1) * 3, 0.3f + i * 2.1f);
  rect(0, 0, W, H, 0x040208, 1 - clampf((t - kDark) / (kFed - kDark), 0, 1));
}

void Game::draw() {
  P(9)
  if (mode_ == Mode::Map) {
    drawMap();
  } else if (mode_ == Mode::Ending) {
    drawEnding();
  } else {
    drawSky();
    P(0)
    drawHills();
    P(1)
    drawForest();
    P(2)
    drawParticles(false);
    drawGround();
    P(3)
    for (auto& t : things_)
      if (t.kind != Kind::None && t.kind != Kind::Food && t.kind != Kind::Golden) drawThing(t);
    for (auto& t : things_)
      if (t.kind == Kind::Food || t.kind == Kind::Golden) drawThing(t);
    P(4)
    const uint8_t rules = mission_ >= 0 && (mode_ == Mode::Play || mode_ == Mode::Won || mode_ == Mode::Over)
                              ? kMissionList[mission_].rules : 0;
    if (rules & CHASE && mode_ == Mode::Play) art::gloom(gloomX_, kGround, time_, false);
    drawHog();
    drawParticles(true);
    P(5)
    drawForeground();
    if (rules & DARK && mode_ == Mode::Play) {
      lantern(kHogX + 26, y_ * 0.4f + 50, 62 + fsin(time_ * 9) * 1.5f, 122, 0x070818, 0.93f);
      if (rules & CHASE) art::gloom(gloomX_, kGround, time_, true);
    }
    P(6)
    switch (mode_) {
      case Mode::Title: drawTitle(); break;
      case Mode::Name: drawName(); break;
      case Mode::Story: drawStory(); break;
      case Mode::Play: drawHud(); break;
      case Mode::Won: drawWon(); break;
      default:
        if (caught_) drawCaught();
        if (shake_ > 0) shift((int)(shake_ * 18 * fsin(shake_ * 70)));
        drawOver();
    }
  }
  if (mode_ == Mode::Title && erasing_) drawEraseQuestion();
  if (volumeShown_ > 0) drawVolume();
  else if (noticeShown_ > 0) drawNotice();
  else if (batteryShown_ > 0) drawBatteryWarning();
  if (fade_ > 0) rect(0, 0, W, H, 0x120C18, 1 - fabsf(fade_ - kFade / 2) / (kFade / 2));
  P(7)
}
