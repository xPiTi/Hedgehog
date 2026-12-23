// Small software synth: sound effects and a gentle tune per season.
// Plain C++; the caller plays the samples it renders.
#pragma once
#include <stdint.h>

enum class Sfx : uint8_t {
  Click, Blip, Nope, Jump, Roll, Food, Golden, Bounce, Leaves, Bump, Splash, Win, Tumble, Caught, Nap, Count
};

class Synth {
 public:
  static constexpr int kRate = 16000;

  void play(Sfx s);
  void music(int season, bool chase);  // season 0..3, or -1 for silence
  void render(int16_t* out, int n);

 private:
  enum Wave : uint8_t { Soft, Reed, Noise };
  struct Voice {
    Wave wave = Soft;
    bool tune = false;  // belongs to the music
    int wait = 0, left = 0, total = 1;
    float phase = 0, step = 0, slide = 1, amp = 0, low = 0;
  };
  void note(Wave w, float from, float to, int ms, float amp, int delayMs = 0, bool tune = false);
  void beat();

  Voice voices_[12];
  uint32_t noise_ = 0x1234567;
  int season_ = -1;
  bool chase_ = false;
  int tick_ = 0, untilBeat_ = 0;
};
