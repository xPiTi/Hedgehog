#include "sound.h"

#include <math.h>

namespace {

constexpr int8_t R = 99;  // rest
struct Song {
  int key;        // MIDI note of the tonic
  int beatMs;     // length of one step
  int8_t root[4]; // one chord per 8 steps, semitones from the key
  bool minor[4];
  int8_t melody[32];
};

const Song kSongs[4] = {
    // Autumn: a walking tune
    {72, 215, {0, -3, -7, -5}, {false, true, false, false},
     {4, R, 7, R, 9, 7, 4, R, 0, R, 4, R, 2, 0, -3, R, -3, R, 0, R, 5, 4, 2, 0, 2, R, -1, R, -5, R, 2, R}},
    // Winter: slow and glassy
    {76, 290, {0, -4, -9, -2}, {true, false, false, false},
     {0, R, R, 7, R, R, 3, R, R, 0, R, R, 3, R, R, R, 7, R, R, 10, R, R, 7, R, 5, R, 3, R, 2, R, R, R}},
    // Spring: skipping
    {74, 170, {0, -7, 0, -5}, {false, false, false, false},
     {0, 4, 7, R, 4, 7, 12, R, 9, R, 5, R, 9, 12, 9, R, 7, R, 4, 7, 4, R, 0, R, 2, 4, 2, -1, -5, R, R, R}},
    // Summer: lazy and bright
    {67, 200, {0, -5, -3, -7}, {false, false, true, false},
     {7, R, 9, 7, 4, R, R, 4, 7, R, 11, R, 14, R, R, R, 12, R, 9, R, 4, R, 7, 9, 5, R, 9, R, 7, R, R, R}},
};

float pitch(float midi) { return 440.0f * powf(2.0f, (midi - 69) / 12); }

}  // namespace

void Synth::note(Wave w, float from, float to, int ms, float amp, int delayMs, bool tune) {
  Voice* v = &voices_[0];
  for (auto& c : voices_) {
    if (!c.left) { v = &c; break; }
    if (c.left < v->left) v = &c;
  }
  v->wave = w;
  v->tune = tune;
  v->wait = delayMs * (kRate / 1000);
  v->total = v->left = ms * (kRate / 1000);
  v->phase = 0;
  v->step = from / kRate;
  v->slide = powf(to / from, 1.0f / v->total);
  v->amp = amp;
  v->low = 0;
}

void Synth::play(Sfx s) {
  switch (s) {
    case Sfx::Click: note(Soft, 880, 1100, 45, 0.30f); break;
    case Sfx::Blip: note(Soft, 1250, 1250, 28, 0.20f); break;
    case Sfx::Nope:
      note(Reed, 330, 300, 80, 0.22f);
      note(Reed, 262, 240, 110, 0.22f, 90);
      break;
    case Sfx::Jump: note(Soft, 420, 900, 130, 0.40f); break;
    case Sfx::Roll:
      note(Noise, 900, 2600, 170, 0.28f);
      note(Soft, 620, 330, 130, 0.22f);
      break;
    case Sfx::Food:  // heard constantly, so always the same soft, low pluck
      note(Soft, pitch(67), pitch(67), 55, 0.26f);
      note(Soft, pitch(72), pitch(72), 100, 0.24f, 45);
      break;
    case Sfx::Golden:
      for (int i = 0; i < 5; i++) {
        static const int up[] = {0, 4, 7, 12, 16};
        float f = pitch(79 + up[i]);
        note(Soft, f, f, 180, 0.30f, i * 60);
      }
      break;
    case Sfx::Bounce:
      note(Soft, 260, 1150, 220, 0.42f);
      note(Reed, 520, 1700, 120, 0.12f, 30);
      break;
    case Sfx::Leaves:
      for (int i = 0; i < 4; i++) note(Noise, 2400 + i * 500, 1500, 110, 0.26f, i * 45);
      break;
    case Sfx::Bump:
      note(Reed, 420, 150, 200, 0.42f);
      note(Noise, 900, 400, 130, 0.35f);
      break;
    case Sfx::Splash:
      note(Noise, 3200, 900, 280, 0.42f);
      note(Soft, 900, 380, 140, 0.25f, 40);
      break;
    case Sfx::Win: {
      static const int up[] = {0, 4, 7, 12, 7, 12, 16};
      for (int i = 0; i < 7; i++) {
        float f = pitch(72 + up[i]);
        note(Soft, f, f, i == 6 ? 500 : 170, 0.32f, i * 105);
      }
      break;
    }
    case Sfx::Tumble:  // up, over, down, and a head full of birds
      note(Soft, 300, 760, 260, 0.30f, 60);
      note(Soft, 760, 240, 260, 0.30f, 320);
      note(Noise, 700, 250, 200, 0.55f, 570);
      note(Reed, 190, 80, 220, 0.45f, 570);
      note(Noise, 600, 250, 110, 0.30f, 800);
      for (int i = 0; i < 4; i++) note(Soft, i & 1 ? 780 : 930, i & 1 ? 700 : 990, 120, 0.13f, 1050 + i * 190);
      break;
    case Sfx::Caught:  // timed to the bite, see kBite in game.cpp
      note(Reed, 70, 150, 950, 0.50f);
      note(Reed, 74, 161, 950, 0.40f);
      note(Noise, 300, 2400, 900, 0.45f, 50);
      note(Reed, 1100, 1500, 300, 0.22f, 620);
      note(Noise, 3000, 500, 200, 0.80f, 940);
      note(Reed, 260, 50, 350, 0.60f, 940);
      note(Soft, 330, 110, 190, 0.45f, 1500);
      note(Soft, 210, 80, 260, 0.45f, 1690);
      break;
    case Sfx::Nap: {
      static const int down[] = {7, 4, 2, 0};
      for (int i = 0; i < 4; i++) {
        float f = pitch(69 + down[i]);
        note(Soft, f, f * 0.985f, i == 3 ? 600 : 260, 0.32f, i * 210);
      }
      break;
    }
    default: break;
  }
}

void Synth::music(int season, bool chase) {
  if (season == season_ && chase == chase_) return;
  season_ = season;
  chase_ = chase;
  tick_ = 0;
  untilBeat_ = kRate / 6;
  // Let the old tune's last notes go quickly.
  for (auto& v : voices_)
    if (v.tune && v.wait) v.left = 0;
}

void Synth::beat() {
  const Song& s = kSongs[season_];
  int t = tick_++ & 31, bar = t / 8;
  float root = (float)(s.key + s.root[bar]);
  untilBeat_ = s.beatMs * (kRate / 1000);
  if (chase_) {
    // A nervous heartbeat under a few notes of the tune
    untilBeat_ = 150 * (kRate / 1000);
    if (t % 4 != 3) note(Reed, pitch(root - 19 + (t & 1)), pitch(root - 19), 120, 0.15f, 0, true);
    if (t % 8 == 0) note(Soft, pitch(root + 3), pitch(root + 2), 500, 0.10f, 0, true);
    return;
  }
  static const int order[8] = {0, 2, 1, 2, 3, 2, 1, 2};
  const int chord[4] = {0, s.minor[bar] ? 3 : 4, 7, 12};
  float a = pitch(root - 12 + chord[order[t & 7]]);
  note(Soft, a, a, s.beatMs * 2, 0.075f, 0, true);
  if (s.melody[t] != R) {
    float m = pitch((float)(s.key + s.melody[t]));
    note(Soft, m, m, s.beatMs * 3, 0.13f, 0, true);
  }
}

void Synth::render(int16_t* out, int n) {
  for (int i = 0; i < n; i++) {
    if (season_ >= 0 && --untilBeat_ <= 0) beat();
    float mix = 0;
    for (auto& v : voices_) {
      if (!v.left) continue;
      if (v.wait) { v.wait--; continue; }
      float life = (float)v.left / v.total;
      int age = v.total - v.left;
      float env = life * life * v.amp;
      if (age < 64) env *= age / 64.0f;  // no clicks at the start
      float s;
      if (v.wave == Noise) {
        noise_ ^= noise_ << 13;
        noise_ ^= noise_ >> 17;
        noise_ ^= noise_ << 5;
        float white = (int32_t)noise_ / 2147483648.0f;
        float k = v.step * 5;  // brighter for higher "pitch"
        v.low += (white - v.low) * (k > 0.9f ? 0.9f : k);
        s = v.low;
      } else {
        float p = v.phase;
        float tri = p < 0.5f ? 4 * p - 1 : 3 - 4 * p;
        s = v.wave == Soft ? tri * (1.5f - 0.5f * tri * tri)      // nearly a sine
                           : (p < 0.35f ? 0.7f : -0.38f) + tri * 0.3f;  // buzzy
        v.phase += v.step;
        if (v.phase >= 1) v.phase -= 1;
      }
      v.step *= v.slide;
      mix += s * env;
      v.left--;
    }
    mix = mix / (1 + 0.35f * fabsf(mix));  // soft limit
    if (mix > 0.99f) mix = 0.99f;
    if (mix < -0.99f) mix = -0.99f;
    out[i] = (int16_t)(mix * 32000);
  }
}
