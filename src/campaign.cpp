// Story pages, naming, missions and the progress map.
#include <stdio.h>
#include <string.h>

#include "scene.h"

using namespace gfx;
using namespace scene;

static constexpr float kNodeGap = 62, kNodeX0 = 42;
static constexpr int kOak = kMissions + 1;  // the stop after the last mission
static float nodeX(float i) { return kNodeX0 + i * kNodeGap; }
static float pathY(float w) {
  float y = 66 + fsin(w * 0.021f) * 13 + fsin(w * 0.047f + 1) * 5;
  return y + (87 - y) * clampf((w - nodeX(kMissions) - 12) / 50, 0, 1);  // down to the roots of the Oak
}

// ---------------------------------------------------------------- progress

int Game::cleared() const {
  if (unlocked_) return kMissions;
  int n = 0;
  while (n < kMissions && save_.stars[n]) n++;
  return n;
}

int Game::chapterSeason() const {
  int c = mission_ >= 0 ? mission_ : cleared();
  if (c >= kMissions) c = kMissions - 1;
  return kChapterList[c / kPerChapter].season;
}

int Game::goalTarget() const { return mission_ < 0 ? 0 : kMissionList[mission_].amount; }

int Game::goalNow() const {
  if (mission_ < 0) return 0;
  Goal g = kMissionList[mission_].goal;
  int n = g == Goal::Reach || g == Goal::Deliver ? (int)(runDist_ * 0.1f) : tally_;
  return n < goalTarget() ? n : goalTarget();
}

void Game::progress(Goal g) {
  if (mission_ < 0 || kMissionList[mission_].goal != g || mode_ != Mode::Play) return;
  tally_++;
  char s[12];
  snprintf(s, sizeof s, "%d/%d", goalNow(), goalTarget());
  showPopup(s);
}

void Game::checkGoal() {
  if (mission_ < 0 || mode_ != Mode::Play || goalNow() < goalTarget()) return;
  const Mission& m = kMissionList[mission_];
  if (m.goal == Goal::Deliver && carry_ < m.carry) return;
  mode_ = Mode::Won;
  sfx(Sfx::Win);
  modeTime_ = 0;
  rolling_ = false;
  stars_ = bumps_ == 0 ? 3 : bumps_ <= 2 ? 2 : 1;
  if (stars_ > save_.stars[mission_]) {
    save_.stars[mission_] = (uint8_t)stars_;
    dirty_ = true;
  }
  for (auto& t : things_)
    if (t.kind != Kind::None && t.kind != Kind::Post && t.x > kHogX + 10) t.kind = Kind::None;
  for (int i = 0; i < 24; i++) emit(Bit::Spark, kHogX, y_ - 12, rnd(-120, 120), rnd(-140, 40), rnd(0.3f, 0.8f));
}

// ---------------------------------------------------------------- story

void scene::expandName(const char* text, char* out, unsigned size, const char* name) {
  unsigned o = 0;
  for (const char* p = text; *p && o + 1 < size;) {
    if (!strncmp(p, "{name}", 6)) {
      for (const char* n = name; *n && o + 1 < size; n++) out[o++] = *n;
      p += 6;
    } else {
      out[o++] = *p++;
    }
  }
  out[o] = 0;
}

void Game::tell(const char* speaker, const char* text, Mode next) {
  speaker_ = speaker;
  expandName(text, story_, sizeof story_, save_.name);
  page_ = story_;
  pageTime_ = 0;
  storyNext_ = next;
}

void Game::briefMission() {
  const Mission& m = kMissionList[mission_];
  goalPage_ = true;
  tell(m.speaker, m.brief, Mode::Play);
}

void Game::tellGoal() {
  const Mission& m = kMissionList[mission_];
  char s[160];
  int n = 0;
  switch (m.goal) {
    case Goal::Gather: n = snprintf(s, sizeof s, "Gather %d pieces of food.", m.amount); break;
    case Goal::Reach: n = snprintf(s, sizeof s, "Run %d metres to the lantern post.", m.amount); break;
    case Goal::Deliver: n = snprintf(s, sizeof s, "Run %d metres and arrive with %d food on your spines.", m.amount, m.carry); break;
    case Goal::Piles: n = snprintf(s, sizeof s, "Roll through %d leaf piles.", m.amount); break;
    case Goal::Bounce: n = snprintf(s, sizeof s, "Land on %d toadstools.", m.amount); break;
    case Goal::Golden: n = snprintf(s, sizeof s, "Bounce up and catch %d golden apples.", m.amount); break;
  }
  if (m.rules & CHASE) snprintf(s + n, sizeof s - n, " Bumps let the Gloom catch up!");
  goalPage_ = false;
  tell("Your mission", s, Mode::Play);
}

// Lays out one page. Returns the start of the following page, or null after the last.
static constexpr int kLines = 3, kLineWidth = 214;
struct Line { const char* s; int n; };
static const char* layout(const char* p, Line out[kLines], int& lines) {
  lines = 0;
  while (lines < kLines) {
    while (*p == ' ') p++;
    if (!*p) return nullptr;
    if (*p == '\n') return p + 1;
    const char *end = p, *q = p;
    for (;;) {
      while (*q && *q != ' ' && *q != '\n') q++;
      if (proseWidth(p, (int)(q - p), 2) > kLineWidth && end != p) break;
      end = q;
      if (*q != ' ') break;
      q++;
    }
    out[lines++] = {p, (int)(end - p)};
    p = end;
  }
  while (*p == ' ') p++;
  if (*p == '\n') return p + 1;
  if (!*p) return nullptr;
  // The passage goes on: turn the page after a sentence, or at least a comma.
  for (const char* marks : {".!?", ","})
    for (int i = kLines - 1; i > 0; i--)
      for (int j = out[i].n - 1; j >= 0; j--) {
        const char* c = out[i].s + j;
        if (strchr(marks, *c) && c[1] == ' ') {
          out[i].n = j + 1;
          lines = i + 1;
          return c + 2;
        }
      }
  return p;
}

void Game::storyAdvance(bool skip) {
  sfx(Sfx::Blip);
  Line l[kLines];
  int n, total = 0;
  const char* next = layout(page_, l, n);
  for (int i = 0; i < n; i++) total += l[i].n;
  if (!skip && pageTime_ * 45 < total) {
    pageTime_ = 99;  // first press completes the page
  } else if (!skip && next) {
    page_ = next;
    pageTime_ = 0;
  } else if (goalPage_) {
    tellGoal();
  } else {
    go(storyNext_);
  }
}

void Game::drawStory() {
  Line l[kLines];
  int n;
  const char* next = layout(page_, l, n);
  int y = 24;
  roundRect(4, 12, 232, 72, 8, kInk, 0.85f);
  roundRect(6, 14, 228, 68, 7, kPaper);
  int w = proseWidth(speaker_, -1, 2);
  roundRect(12, 3, w + 14, 20, 6, kInk);
  roundRect(13, 4, w + 12, 18, 5, goalPage_ || storyNext_ != Mode::Play ? kOrange : 0x3F8F56);
  prose(19, 6, speaker_, -1, 0xFFFFFF, 2);
  int left = (int)(pageTime_ * 45);
  for (int i = 0; i < n && left > 0; i++) {
    prose(13, y + 5 + i * 17, l[i].s, l[i].n < left ? l[i].n : left, kBrown, 2);
    left -= l[i].n;
  }
  if (left > 0 && fmodf(time_, 0.8f) < 0.55f)
    textCenter(W / 2, 119, next || goalPage_ ? "SPACE: MORE" : storyNext_ == Mode::Play ? "SPACE: START" : "SPACE: MAP",
               kCream, kInk, 2);
}

// ---------------------------------------------------------------- naming

// - and + change the volume, 0 toggles mute. While naming, those keys type.
bool Game::volumeKey(char k) {
  if (mode_ == Mode::Name) return false;
  int v = save_.volume;
  if (k == '-') v--;
  else if (k == '=' || k == '+') v++;
  else if (k == '0') v = v ? 0 : unmuteTo_;
  else return false;
  v = v < 0 ? 0 : v > kMaxVolume ? kMaxVolume : v;
  if (k == '0' && !v && save_.volume) unmuteTo_ = save_.volume;
  if (v != save_.volume) dirty_ = true;
  save_.volume = (uint8_t)v;
  volumeShown_ = 1.5f;
  sfx(Sfx::Click);
  return true;
}

int Game::tune() const {
  if (paused_ || mode_ == Mode::Over || mode_ == Mode::Won) return -1;
  if (mode_ == Mode::Ending) return endingTune();
  return seasonNow;
}

void Game::drawVolume() {
  const int x = 62, y = 28;
  roundRect(x, y, 116, 26, 7, kInk, 0.88f);
  Col c = save_.volume ? kCream : 0xFF8A70;
  rect(x + 9, y + 10, 4, 6, c);
  tri(x + 11, y + 12.5f, x + 19, y + 5, x + 19, y + 20, c);
  if (!save_.volume) {
    prose(x + 30, y + 6, "Muted", -1, c, 2);
    line(x + 6, y + 21, x + 22, y + 4, 1.2f, 1.2f, 0xE8353F);
    return;
  }
  for (int i = 0; i < kMaxVolume; i++) {
    int h = 5 + i * 3;
    roundRect(x + 30 + i * 16, y + 21 - h, 11, h, 2, i < save_.volume ? kGold : 0x5A5468);
  }
}

// ---------------------------------------------------------------- battery

void Game::setBattery(int percent) {
  battery_ = percent > 100 ? 100 : percent;
  if (battery_ < 0) return;
  if (battery_ >= kLowBattery + 10) batteryStage_ = 0;  // charged again
  int stage = battery_ <= kEmptyBattery ? 2 : battery_ <= kLowBattery ? 1 : 0;
  if (stage > batteryStage_) {
    batteryStage_ = stage;
    batteryShown_ = 4;
    sfx(Sfx::Nope);
  }
}

void Game::drawBatteryIcon(int x, int y) {
  bool low = battery_ <= kLowBattery;
  roundRect(x - 1, y - 1, 23, 14, 3, kInk);
  rect(x + 21, y + 3, 3, 6, kInk);
  roundRect(x, y, 21, 12, 2, kCream);
  rect(x + 20, y + 4, 3, 4, kCream);
  rect(x + 2, y + 2, 17, 8, 0x3A3040);
  int w = (battery_ * 17 + 50) / 100;
  rect(x + 2, y + 2, w < 2 ? 2 : w, 8, low ? 0xF0483C : battery_ < 40 ? kGold : 0x6CCB4E);
}

void Game::drawBatteryWarning() {
  const char* s = battery_ <= kEmptyBattery ? "Battery empty!" : "Battery low!";
  int w = proseWidth(s, -1, 2) + 46, x = (W - w) / 2;
  roundRect(x - 1, 27, w + 2, 28, 8, 0xF0483C);
  roundRect(x, 28, w, 26, 7, kInk);
  drawBatteryIcon(x + 9, 35);
  prose(x + 38, 34, s, -1, kCream, 2);
}

// Forgets the name, stars, best score and volume. The caller stores the blank save.
void Game::eraseAll() {
  save_ = Save();
  dirty_ = true;
  draft_[0] = 0;
  node_ = mission_ = -1;
  advance_ = newBest_ = unlocked_ = false;
  unmuteTo_ = 2;
  notice("All erased");
}

// For testing: typing the word on the title or map opens every stop, typing it again closes them.
// Real progress is not touched.
void Game::cheatKey(char k) {
  static const char word[] = "gloom";
  cheatAt_ = k == word[cheatAt_] ? cheatAt_ + 1 : k == word[0];
  if (word[cheatAt_]) return;
  cheatAt_ = 0;
  unlocked_ = !unlocked_;
  if (node_ > cleared() + 1) node_ = cleared() + 1;
  notice(unlocked_ ? "All unlocked" : "Locked again");
  sfx(Sfx::Golden);
}

void Game::drawNotice() {
  int w = proseWidth(notice_, -1, 2);
  roundRect((W - w) / 2 - 12, 28, w + 24, 26, 7, kInk, 0.9f);
  prose((W - w) / 2, 34, notice_, -1, kGold, 2);
}

void Game::drawEraseQuestion() {
  rect(0, 0, W, H, kInk, 0.6f);
  roundRect(12, 14, 216, 104, 9, kInk);
  roundRect(14, 16, 212, 100, 8, kPaper);
  roundRect(14, 16, 212, 24, 8, 0x8C1424);
  rect(14, 30, 212, 10, 0x8C1424);
  textCenter(W / 2, 21, "ERASE ALL?", 0xFFFFFF, 0x2A0408, 2);
  const char* lines[] = {"Name, stars and", "scores will be lost."};
  for (int i = 0; i < 2; i++) prose((W - proseWidth(lines[i], -1, 2)) / 2, 45 + i * 18, lines[i], -1, kBrown, 2);
  textCenter(W / 2 - 52, 92, "Y: ERASE", 0xFF8A70, kInk, 2);
  textCenter(W / 2 + 56, 92, "ESC: NO", kCream, kInk, 2);
}

void Game::onKey(char k) {
  if (volumeKey(k)) return;
  if (fade_ > 0) return;
  if (erasing_) {  // only Y erases, any other key is a no
    erasing_ = false;
    quiet_ = 0.3f;
    if (k == 'y') {
      eraseAll();
      sfx(Sfx::Bump);
    } else {
      sfx(Sfx::Click);
    }
    return;
  }
  if (mode_ == Mode::Title || mode_ == Mode::Map) cheatKey(k);
  if (mode_ == Mode::Name) {
    size_t n = strlen(draft_);
    bool letter = (k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z');
    sfx(Sfx::Blip);
    if (k == '\b' && n) {
      draft_[n - 1] = 0;
    } else if (k == '\n') {
      snprintf(save_.name, sizeof save_.name, "%s", n ? draft_ : kDefaultName);
      dirty_ = true;
      tell(kIntroSpeaker, kIntro, Mode::Map);
      go(cleared() == 0 ? Mode::Story : Mode::Title);
    } else if ((letter || (k >= '0' && k <= '9') || k == '-') && n + 1 < sizeof draft_) {
      if (letter) k = (char)(n == 0 || draft_[n - 1] == '-' ? k & ~32 : k | 32);
      draft_[n] = k;
      draft_[n + 1] = 0;
    }
  } else if (mode_ == Mode::Title && k == 'n') {
    snprintf(draft_, sizeof draft_, "%s", save_.name);
    go(Mode::Name);
  } else if (mode_ == Mode::Title && k == 'r') {
    erasing_ = true;
    sfx(Sfx::Nope);
  } else if (mode_ == Mode::Play && paused_ && k == 'm') {
    go(Mode::Map);
  }
}

void Game::drawName() {
  roundRect(8, 6, 224, 78, 8, kInk, 0.85f);
  roundRect(10, 8, 220, 74, 7, kPaper);
  const char* q = "Name your hedgehog";
  prose((W - proseWidth(q, -1, 2)) / 2, 14, q, -1, kBrown, 2);
  bool empty = !draft_[0];
  const char* shown = empty ? kDefaultName : draft_;
  int w = textWidth(shown, 4), x = (W - w) / 2;
  if (empty) text(x, 40, shown, 0xDDC49C, 4);
  else textLogo(x, 40, shown, 0xF6B541, 0xE2602C, kBrown, 4);
  if (fmodf(time_, 0.8f) < 0.5f) rect(empty ? x - 6 : x + w + 5, 38, 3, 32, kBrown);
  textCenter(W / 2, 119, "TYPE, THEN ENTER", kCream, kInk, 2);
}

// ---------------------------------------------------------------- map

void Game::enterMap() {
  mission_ = -1;
  int n = cleared();
  if (node_ < 0) {  // first visit: stand at the next open mission
    node_ = n + 1;
    mapPos_ = (float)node_;
  } else if (advance_) {
    node_ = node_ < kOak ? node_ + 1 : node_;
  }
  advance_ = false;
}

void Game::stepMap(float dt, int dir, bool confirm) {
  int open = cleared() + 1;  // node 0 is the burrow (free run), kOak the ending
  float d = node_ - mapPos_;
  float s = dt * 3.2f;
  bool moving = fabsf(d) > 0.01f;
  mapPos_ = fabsf(d) <= s ? node_ : mapPos_ + (d > 0 ? s : -s);
  spin_ += (d > 0 ? 14 : -14) * dt * (moving ? 1 : 0);
  if (dir) {
    int to = node_ + dir;
    bool ok = to >= 0 && to <= open;
    if (ok) node_ = to;
    else nope_ = 0.3f;
    sfx(ok ? Sfx::Blip : Sfx::Nope);
  }
  if (nope_ > 0) nope_ -= dt;
  if (confirm && !moving) {
    sfx(Sfx::Click);
    if (node_ == kOak) {
      go(Mode::Ending);
      return;
    }
    mission_ = node_ - 1;
    if (mission_ < 0) {
      go(Mode::Play);
    } else {
      briefMission();
      go(Mode::Story);
    }
  }
}

void Game::drawMap() {
  static Palette ps[4];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < 4; i++) ps[i] = seasonPalette((float)kChapterList[i].season);
    ready = true;
  }
  const float worldW = nodeX(kMissions) + 122;
  float hogW = nodeX(mapPos_);
  float cam = clampf(hogW - 105, 0, worldW - W);
  const int done = cleared();
  // Seasons meet along a ragged line. Land that is not open yet lies pale under drifting mist.
  auto border = [](int k, float y) {  // where season k begins
    return nodeX(k * kPerChapter + 0.5f) + fsin(y * 0.085f + k * 2) * 9 + fsin(y * 0.23f + k) * 4 + fsin(y * 0.61f) * 1.5f;
  };
  auto seasonAt = [&](float w, float y) {
    int k = 0;
    while (k < kChapters - 1 && w > border(k + 1, y)) k++;
    return k;
  };
  const int reached = done / kPerChapter;
  const Col kFog = 0x9AA0B4;
  Col field[kChapters], deep[kChapters];
  for (int k = 0; k < kChapters; k++) {
    float f = k > reached ? 0.5f : 0;
    field[k] = mix(ps[k].grass, kFog, f);
    deep[k] = mix(mix(ps[k].grass, ps[k].grassDark, 0.55f), kFog, f);
  }
  for (int x = 0; x < W; x++) {
    float w = x + cam;
    int band = (int)(34 + fsin(w * 0.03f) * 5), low = (int)(94 + fsin(w * 0.04f + 2) * 4);
    int k = 0;
    while (k < kChapters - 1 && w > nodeX((k + 1) * kPerChapter + 0.5f)) k++;
    column(x, 0, band, deep[k]);
    column(x, band, low, field[k]);
    column(x, low, H, deep[k]);
    for (int n = 1; n < kChapters; n++) {
      if (fabsf(w - nodeX(n * kPerChapter + 0.5f)) > 17) continue;
      for (int y = 20; y < 108; y++) {  // the ragged part, with a soft rim
        const Col* c = y < band || y >= low ? deep : field;
        float d = w - border(n, y);
        pixel(x, y, mix(c[n - 1], c[n], d < -1.5f ? 0 : d < 0 ? 0.35f : d < 1.5f ? 0.7f : 1));
      }
    }
  }
  // Snow, grass and petals do not stop at the line: patches spill over, smaller with distance
  for (int n = 1; n < kChapters; n++) {
    float mid = nodeX(n * kPerChapter + 0.5f) - cam;
    if (mid < -70 || mid > W + 70) continue;
    for (int i = 0; i < 26; i++) {
      float y = 24 + hash01(i, 71 + n) * 82, far = hash01(i, 75 + n);
      int side = i & 1 ? 1 : -1;
      float d = 7 + far * far * 44, r = 6.2f - far * 4.6f;
      float w = border(n, y) + side * d, x = w - cam;
      bool dark = y < 34 + fsin(w * 0.03f) * 5 || y > 94 + fsin(w * 0.04f + 2) * 4;
      Col c = (dark ? deep : field)[side < 0 ? n : n - 1];
      ellipse(x, y, r, r * 0.5f, 0, c);
      if (r > 3) ellipse(x + r * 0.7f, y + r * 0.3f, r * 0.6f, r * 0.32f, 0, c);
    }
  }
  // Woods above and below the path
  for (int row = 0; row < 2; row++) {
    int first = (int)floorf(cam / 21) - 1;
    for (int i = first; i < first + 14; i++) {
      float w = i * 21 + hash01(i, 61 + row) * 12, x = w - cam, h = hash01(i, 63 + row);
      float y = row ? 101 + h * 5 : 31 + h * 11;
      if (row ? y - 16 < pathY(w) + 8 : y > pathY(w) - 12) continue;
      int k = seasonAt(w + (hash01(i, 67 + row) - 0.5f) * 44, y);  // a few trees stand on the wrong side
      const Palette& p = ps[k];
      float f = seasonAt(w, y) > reached ? 0.5f : 0;
      Col a = mix(p.leafA, kFog, f), b = mix(p.leafB, kFog, f), c = mix(p.leafC, kFog, f);
      ellipse(x, y + 1, 6, 1.6f, 0, kInk, 0.2f);
      if (h < 0.4f) {
        tri(x, y - 17, x - 6, y, x + 6, y, b);
        tri(x, y - 17, x - 6, y, x - 1, y, a);
        if (p.snow > 0) tri(x, y - 17, x - 2.6f, y - 10, x + 2.6f, y - 10, 0xFFFFFF, 1 - f);
      } else {
        line(x, y, x, y - 8, 1.3f, 1, mix(p.trunk, kFog, f));
        circle(x, y - 10, 6.4f, b);
        circle(x - 1, y - 11, 4.7f, a);
        circle(x - 2.4f, y - 12.6f, 1.6f, c);
      }
    }
  }
  if (reached + 1 < kChapters) {  // mist: thick along the edge, a few loose banks beyond
    for (int i = 0; i < 22; i++) {
      bool edge = i < 12;
      float y = edge ? 22 + i * 7.6f : 26 + hash01(i, 81) * 76;
      float w = border(reached + 1, y) + (edge ? 6 + hash01(i, 82) * 12 : 34 + (i - 12) * 24) + fsin(time_ * 0.5f + i * 1.9f) * 5;
      float x = w - cam, q = 8 + hash01(i, 83) * 5;
      if (x < -40 || x > W + 40) continue;
      for (int j = -1; j <= 1; j++)  // soft blobs side by side make a low, wide bank
        glow(x + j * q * 1.1f, y + (j ? 2 : 0), q * (j ? 1.3f : 1.7f), 0xF2F5FF, edge ? 0.5f : 0.38f);
    }
  }
  // Path: bright where walked, faint ahead
  float walked = nodeX(done < kMissions ? done + 1 : kMissions + 1);
  for (float w = nodeX(0) + 10; w < nodeX(kMissions) + 58; w += 8.9f) {
    float x = w - cam;
    if (x < -4 || x > W + 4) continue;
    bool on = w < walked;
    circle(x, pathY(w) + 0.6f, 2.6f, kInk, on ? 0.5f : 0.2f);
    circle(x, pathY(w), 2, on ? 0xFFE9B8 : 0xD8D8DC, on ? 1 : 0.6f);
  }
  // Lantern Oak at the end of the road
  int embers = done / kPerChapter;
  {
    float x = nodeX(kMissions) + 88 - cam, y = 90;
    if (x < W + 50) {
      if (done == kMissions) glow(x, y - 36, 44 + fsin(time_ * 3) * 4, 0xFFF0B0, 0.9f);
      line(x, y, x, y - 26, 6, 4, 0x4A3028);
      line(x, y - 16, x + 13, y - 32, 3, 2, 0x4A3028);
      line(x, y - 16, x - 13, y - 32, 3, 2, 0x4A3028);
      Col leaf = mix(0x4C5468, 0x4FA84A, embers / 4.0f), hi = mix(0x646E84, 0x9ADC5C, embers / 4.0f);
      circle(x - 15, y - 34, 12, leaf);
      circle(x + 15, y - 34, 12, leaf);
      circle(x, y - 43, 16, leaf);
      circle(x - 4, y - 46, 8, hi);
      static const float at[4][2] = {{-17, -30}, {-6, -40}, {8, -34}, {18, -40}};
      for (int i = 0; i < 4; i++)
        if (i < embers) art::ember(x + at[i][0], y + at[i][1], 3, kChapterList[i].season, time_ + i);
        else circle(x + at[i][0], y + at[i][1], 2, 0x3A4054);
    }
  }
  // Burrow (free run)
  {
    float x = nodeX(0) - cam, y = pathY(nodeX(0));
    if (x > -30) {
      ellipse(x, y + 1, 18, 13, 0, 0x4A3028);
      ellipse(x, y, 16, 11, 0, 0x9A6B44);
      ellipse(x, y - 5, 14, 5, 0, ps[0].grass);
      ellipse(x, y + 4, 7, 7, 0, 0x2A1A18);
    }
  }
  // Mission stops
  for (int i = 1; i <= kMissions; i++) {
    float x = nodeX(i) - cam, y = pathY(nodeX(i));
    if (x < -14 || x > W + 14) continue;
    bool won = save_.stars[i - 1] > 0, open = i <= done + 1;
    if (open && !won) glow(x, y, 17 + fsin(time_ * 4) * 3, 0xFFFFFF, 0.9f);
    circle(x, y + 1, 8.5f, kInk);
    circle(x, y, 7.2f, won ? kGold : open ? 0xFFFFFF : 0x80869A);
    if (won) {
      circle(x, y, 5, 0xF2A24A);
      for (int s = 0; s < 3; s++)
        art::star(x + (s - 1) * 8.0f, y + 13 - (s == 1 ? 0 : 1.5f), 3.8f, s < save_.stars[i - 1] ? kGold : 0x6A5A58);
    } else {
      char n[4];
      snprintf(n, sizeof n, "%d", i);
      text((int)x - textWidth(n, 1) / 2, (int)y - 3, n, open ? kBrown : 0x4A5064, 1);
    }
  }
  // The traveller rolls between stops
  {
    float shake = nope_ > 0 ? fsin(nope_ * 60) * 2 : 0;
    float x = hogW - cam + shake, y = pathY(hogW) - 5;
    bool moving = fabsf(node_ - mapPos_) > 0.01f;
    ellipse(x, y + 1, 10, 2, 0, kInk, 0.35f);
    if (moving) {
      art::ball(x, y - fabsf(fsin(mapPos_ * PI_F)) * 9, 0.85f, spin_, nullptr, 0);
    } else {
      art::HogPose p;
      p.gait = 0.3f;
      p.squash = fsin(time_ * 3) * 0.04f;
      p.blink = fmodf(time_, 3.1f) < 0.12f;
      art::hog(x - 1, y, 0.85f, p, nullptr, 0);
    }
  }
  // Header: chapter and embers
  int chapter = node_ > 0 ? (node_ - 1) / kPerChapter : 0;
  if (chapter >= kChapters) chapter = kChapters - 1;
  rect(0, 0, W, 20, 0x3A2E3C);
  prose(6, 3, node_ ? kChapterList[chapter].name : "Mossy Hollow", -1, kCream, 2);
  for (int i = 0; i < 4; i++) {
    float x = W - 62 + i * 16.0f;
    if (i < embers) art::ember(x, 11, 4, kChapterList[i].season, time_ + i);
    else circle(x, 11, 3, 0x5A5468);
  }
  // Footer: what is here
  rect(0, 108, W, H - 108, kInk);
  rect(0, 109, W, H - 109, kPaper);
  prose(8, 115, node_ == kOak ? kOakName : node_ ? kMissionList[node_ - 1].title : "Free Run", -1, kBrown, 2);
  if (node_ == kOak) {
    if (fmodf(time_, 1.2f) < 0.85f) text(W - 8 - textWidth("SPACE", 2), 115, "SPACE", kOrange, 2);
  } else if (node_) {
    for (int s = 0; s < 3; s++) art::star(W - 48 + s * 17.0f, 122, 7, s < save_.stars[node_ - 1] ? 0xF2A020 : 0xD9C4A0);
  } else {
    char s[16];
    snprintf(s, sizeof s, "%d", save_.best);
    text(W - 8 - textWidth(s, 2), 115, s, kOrange, 2);
  }
}

// ---------------------------------------------------------------- in-mission display

void Game::drawGoalHud() {
  const Mission& m = kMissionList[mission_];
  char s[16];
  if (m.goal == Goal::Reach || (m.goal == Goal::Deliver && goalNow() < goalTarget())) {
    const int x = 8, w = 104;
    float f = clampf(runDist_ * 0.1f / m.amount, 0, 1);
    roundRect(x - 3, 5, w + 6, 11, 5, kInk, 0.75f);
    roundRect(x, 8, w, 5, 2, 0x8A8494);
    if (f > 0.03f) roundRect(x, 8, (int)(w * f), 5, 2, kGold);
    circle(x + w, 10, 4, 0xFFFFFF);
    circle(x + w, 10, 2.6f, kOrange);
    art::ball(x + w * f, 16, 0.6f, spin_, nullptr, 0);
  } else {
    float x = 13, y = 11;
    switch (m.goal) {
      case Goal::Gather: art::food(seasonNow == 0 ? art::Acorn : seasonNow == 1 ? art::Blueberry : seasonNow == 2 ? art::Strawberry : art::Apple, x, y, 6); break;
      case Goal::Golden: art::food(art::GoldenApple, x, y, 6); break;
      case Goal::Bounce:
        line(x, y, x, y + 6, 2.4f, 2.4f, kInk);
        line(x, y, x, y + 5, 1.6f, 1.6f, 0xFFF0DA);
        ellipse(x, y - 1, 8, 5, 0, kInk);
        ellipse(x, y - 1, 7, 4, 0, 0xE8343C);
        circle(x - 2, y - 2, 1.3f, 0xFFFFFF);
        circle(x + 3, y - 1, 1.1f, 0xFFFFFF);
        break;
      case Goal::Piles:
        for (int i = 0; i < 5; i++)
          ellipse(x + (i - 2) * 2.6f, y + 3 - (i % 2) * 5, 4, 2.2f, i * 1.1f, i % 3 == 0 ? pal.leafC : i % 3 == 1 ? pal.leafB : pal.leafA);
        break;
      default: art::food(art::Blueberry, x, y, 6); break;
    }
    if (m.goal == Goal::Deliver) snprintf(s, sizeof s, "%d/%d", carry_, m.carry);
    else snprintf(s, sizeof s, "%d/%d", goalNow(), goalTarget());
    textShadow(25, 4, s, kCream, kInk, 2);
  }
}

void Game::drawWon() {
  if (modeTime_ < 0.9f) {
    textCenter(W / 2, 40, "HOORAY!", kGold, kInk, 4);
    return;
  }
  float t = clampf((modeTime_ - 0.9f) * 3, 0, 1);
  t = 1 - (1 - t) * (1 - t);
  int x = 88, y = (int)(-90 + t * 104);
  roundRect(x - 2, y - 2, 146, 88, 9, kInk, 0.85f);
  roundRect(x, y, 142, 84, 7, kPaper);
  roundRect(x, y, 142, 24, 7, 0x3F8F56);
  rect(x, y + 14, 142, 10, 0x3F8F56);
  textCenter(x + 71, y + 5, "WELL DONE!", 0xFFFFFF, 0x1E4A30, 2);
  for (int i = 0; i < 3; i++) {
    float pop = clampf((modeTime_ - 1.3f - i * 0.22f) * 6, 0, 1);
    float sx = x + 71 + (i - 1) * 40.0f, sy = y + 45 - (i == 1 ? 3 : 0);
    art::star(sx, sy, 16, 0xE0CBA4);
    if (i < stars_ && pop > 0) {
      art::star(sx, sy, 16 * pop, 0xB5651C);
      art::star(sx, sy, 13 * pop, kGold);
    }
  }
  char s[24];
  if (bumps_) snprintf(s, sizeof s, bumps_ == 1 ? "%d bump" : "%d bumps", bumps_);
  else snprintf(s, sizeof s, "No bumps!");
  prose(x + 71 - proseWidth(s, -1, 2) / 2, y + 65, s, -1, 0x9A6B4C, 2);
  if (modeTime_ > 1.9f) textCenter(W / 2, 119, "SPACE: GO ON", kCream, kInk, 2);
}
