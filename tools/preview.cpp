// Desktop harness: an autoplayer runs the real game code and writes frames as PPM.
//   preview shots <dir>            scripted screenshots of every screen and season
//   preview soak <first> <count>   play <count> seeded free runs, print statistics
//   preview fuzz <seed>            random keys on every screen
//   preview sound <dir>            effects and tunes as WAV files
//   preview missions <seeds>       play every mission <seeds> times, fail if one cannot be finished
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/game.h"
#include "../src/gfx.h"

alignas(4) static uint16_t guarded[gfx::W * (gfx::H + 2)];
static uint16_t* fb = guarded + gfx::W;  // a guard row on each side

static void save(const char* dir, const char* name) {
  char path[512];
  snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  fprintf(f, "P6\n%d %d\n255\n", gfx::W, gfx::H);
  for (int i = 0; i < gfx::W * gfx::H; i++) {
    int r = fb[i] >> 11, g = fb[i] >> 5 & 63, b = fb[i] & 31;
    fputc(r * 255 / 31, f); fputc(g * 255 / 63, f); fputc(b * 255 / 31, f);
  }
  fclose(f);
}

// Reacts to the nearest hazard at a sensible distance.
static Input autoplay(const Game& g) {
  Input in;
  float v = g.speed();
  for (int i = 0; i < Game::kThings; i++) {
    const Thing& t = g.things()[i];
    float d = t.x - Game::kHogX;
    switch (t.kind) {
      case Kind::Stump: case Kind::Rock: case Kind::Thistle: case Kind::Puddle:
        if (d > 0 && d < v * 0.34f && !g.airborne()) in.jump = true;
        if (d > -10 && d < v * 0.34f && g.airborne()) in.jump = true;
        break;
      case Kind::Toadstool:  // land on it
        if (d > 0 && d < v * 0.63f) in.jump = true;
        break;
      case Kind::Ivy: case Kind::Owl: case Kind::Leaves:
        if (d > -22 && d < 34) in.roll = true;
        break;
      default: break;
    }
  }
  return in;
}

int main(int argc, char** argv) {
  gfx::target(fb);
  const float dt = 1 / 60.0f;
  Input none, jump;
  jump.jump = true;
  if (argc >= 3 && !strcmp(argv[1], "shots")) {
    // Walks through every screen the way a player would.
    const char* dir = argv[2];
    Game g;
    g.begin(argc > 3 ? atoi(argv[3]) : 7, Save());
    auto wait = [&](float s) { for (int i = 0; i < (int)(s * 60); i++) g.update(dt, none); };
    auto snap = [&](const char* name) { g.draw(); save(dir, name); };
    auto tap = [&](Input in) { g.update(dt, in); g.update(dt, none); };
    auto type = [&](const char* s) { for (; *s; s++) { Input k; k.key = *s; tap(k); } };
    g.setBattery(100); wait(1.5f); snap("00_title");
    tap(jump); wait(0.5f); snap("01_name_empty");
    type("bramblex\b"); snap("02_name");
    type("\n"); wait(1); snap("03_story_typing"); wait(3); snap("04_story");
    for (int i = 0; i < 40 && g.mode() != Mode::Map; i++) { tap(jump); wait(0.3f); }
    wait(1); snap("05_map_start");
    type("-"); snap("05b_muted"); type("==="); snap("05c_volume"); type("0"); wait(2);
    tap(jump); wait(5); snap("06_brief");
    tap(jump); wait(3); snap("07_brief2");
    tap(jump); wait(3); snap("07_goal");
    for (int i = 0; i < 9 && g.mode() != Mode::Play; i++) { tap(jump); wait(0.3f); }
    auto play = [&](float until) {
      for (int i = 0; i < 60 * until && g.mode() == Mode::Play; i++) g.update(dt, autoplay(g));
    };
    play(6); snap("08_play");
    g.setBattery(14); wait(0.1f); snap("08b_low"); wait(0.02f); play(4.5f); snap("08c_low_icon"); g.setBattery(4); play(0.2f); snap("08d_empty");
    play(200); wait(0.4f); snap("09_hooray"); wait(2.2f); snap("10_won");
    tap(jump); wait(4); snap("11_thanks");
    for (int i = 0; i < 40 && g.mode() != Mode::Map; i++) { tap(jump); wait(0.3f); }
    wait(0.35f); snap("12_map_rolling"); wait(1.5f); snap("13_map_next");
    // Mission looks and later map states
    char name[32];
    for (int m = 1; m < kMissions; m++) {
      Save s;
      snprintf(s.name, sizeof s.name, "Bramble");
      for (int i = 0; i < m; i++) s.stars[i] = (uint8_t)(1 + i % 3);
      Game q;
      q.begin(m, s);
      q.debugMission(m);
      for (int i = 0; i < 60 * 9; i++) q.update(dt, autoplay(q));
      q.draw(); snprintf(name, sizeof name, "2%c_mission", 'a' + m); save(dir, name);
      if (m == 11) {
        for (int i = 0; i < 60 * 60 && q.mode() == Mode::Play; i++) { q.update(dt, none); if (i == 200) { q.draw(); save(dir, "30_chase"); } }
        for (int i = 0; i < 80; i++) q.update(dt, none);
        q.draw(); save(dir, "31_over");
      }
    }
    for (int done : {2, 5, 8, 12})
      for (int at = done < 12 ? done : 3; at <= (done < 12 ? done : 9); at += 3) {  // season borders, closed and open
        Save s;
        snprintf(s.name, sizeof s.name, "Bramble");
        for (int i = 0; i < done; i++) s.stars[i] = 3;
        Game q;
        q.begin(1, s);
        q.update(dt, none); q.update(dt, jump);
        for (int i = 0; i < 90; i++) q.update(dt, none);
        Input left;
        left.left = true;
        for (int i = done + 1; i > at + (done < 12); i--) { q.update(dt, left); q.update(dt, none); }
        for (int i = 0; i < 300; i++) q.update(dt, none);
        q.draw(); snprintf(name, sizeof name, "8%c_border_%02d", done < 12 ? 'a' : 'b', at); save(dir, name);
      }
    {
      // Secret word and erasing
      Save s;
      snprintf(s.name, sizeof s.name, "Bramble");
      s.stars[0] = 2; s.best = 321; s.volume = 3;
      Game q;
      q.begin(1, s);
      auto pass = [&](float sec) { for (int i = 0; i < sec * 60; i++) q.update(dt, none); };
      auto keys = [&](const char* k) {
        for (; *k; k++) { Input in; in.key = *k; in.jump = *k == ' '; q.update(dt, in); q.update(dt, none); }
      };
      auto need = [&](bool ok, const char* what) { if (!ok) { printf("FAILED: %s\n", what); exit(1); } };
      pass(0.5f); keys("glogloom"); pass(0.1f); q.draw(); save(dir, "90_unlocked");
      keys(" "); pass(2.5f); q.draw(); save(dir, "91_map_unlocked");
      Input right;
      right.right = true;
      keys(" "); pass(0.6f);
      need(q.mode() == Mode::Ending, "unlocking opens the ending");
      Input esc;
      esc.back = true;
      esc.key = '`';
      q.update(dt, esc); pass(1);
      need(q.mode() == Mode::Map, "escape leaves the ending");
      keys("gloom"); pass(3);
      need(q.save().stars[0] == 2 && !q.save().stars[1], "unlocking leaves progress alone");
      for (int i = 0; i < 20; i++) { q.update(dt, right); q.update(dt, none); }
      pass(5); q.draw(); save(dir, "92_map_locked");
      q.update(dt, esc); pass(1);
      need(q.mode() == Mode::Title, "back on the title");
      q.takeDirty();
      keys("r"); pass(0.2f); q.draw(); save(dir, "93_erase");
      keys(" "); pass(0.6f);
      need(q.mode() == Mode::Title && q.save().best == 321 && !q.takeDirty(), "space cancels erasing");
      keys("r"); pass(3); keys("y"); pass(0.1f); q.draw(); save(dir, "94_erased");
      need(q.takeDirty() && !q.save().best && !q.save().name[0] && !q.save().stars[0] && !q.save().volume, "erasing clears everything");
      pass(1); keys(" "); pass(1);
      need(q.mode() == Mode::Name, "a new game asks for a name");
    }
    // Both endings, frame by frame: the free run trips, the chase gets caught
    for (int m : {-1, 5, 11}) {
      Game q;
      q.begin(5, Save());
      q.debugMission(m);
      for (int i = 0; i < 60 * 90 && q.mode() == Mode::Play; i++) q.update(dt, none);
      for (int i = 0; i < 60 * 6; i++) {
        q.draw();
        if (i < 144 ? i % 8 == 0 : i % 60 == 0) { snprintf(name, sizeof name, "6%c_end_%03d", 'b' + m / 3, i); save(dir, name); }
        q.update(dt, none);
      }
    }
    {
      // Finish the last mission, roll on to the Oak and watch the ending, once whole and once skipping
      Save s;
      snprintf(s.name, sizeof s.name, "Bramble");
      for (int i = 0; i < kMissions - 1; i++) s.stars[i] = (uint8_t)(1 + i % 3);
      Game q;
      q.begin(3, s);
      auto pass = [&](float sec) { for (int i = 0; i < sec * 60; i++) q.update(dt, none); };
      auto press = [&] { q.update(dt, jump); q.update(dt, none); };
      press(); pass(1); press(); pass(1);
      for (int i = 0; i < 9 && q.mode() != Mode::Play; i++) { press(); pass(0.4f); }
      for (int i = 0; i < 60 * 200 && q.mode() == Mode::Play; i++) q.update(dt, autoplay(q));
      pass(2.5f); press(); pass(1);
      for (int i = 0; i < 30 && q.mode() == Mode::Story; i++) { press(); pass(0.4f); }
      pass(2.5f); q.draw(); save(dir, "70_map_oak");
      press(); pass(0.5f);
      if (q.mode() != Mode::Ending) { printf("the Oak did not open\n"); return 1; }
      for (int i = 0; i < 60 * 33; i++) {
        q.draw();
        if (i % 90 == 0) { snprintf(name, sizeof name, "71_oak_%04d", i); save(dir, name); }
        q.update(dt, none);
      }
      press(); pass(1);
      if (q.mode() != Mode::Map) { printf("the ending did not end\n"); return 1; }
      press(); pass(1);
      int n = 0;
      for (; n < 20 && q.mode() == Mode::Ending; n++) { press(); pass(0.6f); }
      if (q.mode() != Mode::Map || n > 8) { printf("the ending cannot be skipped\n"); return 1; }
    }
    for (int k = 0; k < gfx::W; k++)
      if (guarded[k] || guarded[gfx::W * (gfx::H + 1) + k]) { printf("OUT OF BOUNDS WRITE\n"); return 1; }
    {
      Game q;
      q.begin(1, Save());
      q.setBattery(12);
      for (int i = 0; i < 300; i++) q.update(dt, none);
      q.draw(); save(dir, "50_title_low");
    }
    for (int m = 3; m <= kMissions; m += 3) {
      Save s;
      snprintf(s.name, sizeof s.name, "Bramble");
      for (int i = 0; i < m; i++) s.stars[i] = (uint8_t)(1 + i % 3);
      Game q;
      q.begin(m, s);
      q.update(dt, none); q.update(dt, jump);
      for (int i = 0; i < 90; i++) q.update(dt, none);
      q.draw(); snprintf(name, sizeof name, "4%d_map", m / 3); save(dir, name);
    }
    return 0;
  }
  if (argc >= 3 && !strcmp(argv[1], "fuzz")) {
    // Hammers random keys on every screen; run it with sanitizers on.
    static const char keys[] = "abnmpswzrygloom-=0\b\n;.,/ ";
    unsigned r = (unsigned)atoi(argv[2]) * 2654435761u + 1;
    auto rnd = [&](int n) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (int)(r % (unsigned)n); };
    int visits[8] = {};
    for (int round = 0; round < 12; round++) {
      Save s;
      if (round) snprintf(s.name, sizeof s.name, "Bramble");
      for (int i = 0; i < round + (round == 11); i++) s.stars[i] = 1;
      Game g;
      g.begin(r, s);
      Input in;
      for (int i = 0; i < 60 * 240; i++) {
        in.key = 0;
        if (g.mode() == Mode::Map ? rnd(3) == 0 : rnd(9) == 0) {
          in.left = rnd(2); in.right = rnd(3) == 0; in.jump = rnd(4) == 0; in.roll = rnd(4) == 0;
          in.pause = rnd(30) == 0; in.back = rnd(30) == 0; in.key = keys[rnd(sizeof keys - 1)];
        }
        if (i % 500 == 0) g.setBattery(rnd(102) - 1);
        g.update(dt, in);
        if (i % 6 == 0) g.draw();
        visits[(int)g.mode()]++;
      }
      for (int k = 0; k < gfx::W; k++)
        if (guarded[k] || guarded[gfx::W * (gfx::H + 1) + k]) { printf("OUT OF BOUNDS WRITE\n"); return 1; }
    }
    printf("fuzz ok, steps per screen:");
    for (int v : visits) printf(" %d", v);
    puts("");
    return 0;
  }
  if (argc >= 3 && !strcmp(argv[1], "sound")) {
    // Every effect, then 20 s of each tune, as WAV files plus level statistics.
    static const char* names[] = {"click", "blip", "nope", "jump", "roll", "food", "golden", "bounce", "leaves", "bump",
                                  "splash", "win", "tumble", "caught", "nap", "tune_autumn", "tune_winter", "tune_spring", "tune_summer", "tune_chase"};
    const int effects = (int)Sfx::Count;
    int bad = 0;
    for (int i = 0; i < effects + 5; i++) {
      static int16_t pcm[Synth::kRate * 20];
      int n = i < effects ? Synth::kRate * 5 / 2 : Synth::kRate * 20;
      Synth y;
      if (i < effects) y.play((Sfx)i);
      else y.music(i - effects == 4 ? 1 : i - effects, i - effects == 4);
      for (int o = 0; o < n; o += 160) y.render(pcm + o, 160);
      int peak = 0, jump = 0;
      double sum = 0;
      for (int k = 0; k < n; k++) {
        int a = abs(pcm[k]);
        if (a > peak) peak = a;
        if (k && abs(pcm[k] - pcm[k - 1]) > jump) jump = abs(pcm[k] - pcm[k - 1]);
        sum += pcm[k];
      }
      bool ok = peak > 1500 && peak < 31000 && abs((int)(sum / n)) < 400 && (i >= effects || abs(pcm[n - 1]) < 5);
      printf("%-12s peak %5d  biggest step %5d  mean %4d %s\n", names[i], peak, jump, (int)(sum / n), ok ? "" : "CHECK");
      bad += !ok;
      char path[512];
      snprintf(path, sizeof path, "%s/%s.wav", argv[2], names[i]);
      FILE* f = fopen(path, "wb");
      if (!f) { perror(path); return 1; }
      uint32_t bytes = n * 2, h[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746D66, 16, 0x00010001, Synth::kRate, Synth::kRate * 2, 0x00100002, 0x61746164, bytes};
      fwrite(h, 4, 11, f);
      fwrite(pcm, 2, n, f);
      fclose(f);
    }
    return bad != 0;
  }
  if (argc >= 3 && !strcmp(argv[1], "missions")) {
    int bad = 0;
    for (int m = 0; m < kMissions; m++) {
      int won = 0, clean = 0, seeds = atoi(argv[2]);
      float longest = 0, total = 0;
      for (int s = 0; s < seeds; s++) {
        Game g;
        g.begin(s * 7919 + 1, Save());
        g.debugMission(m);
        g.update(dt, none);
        int i = 0;
        for (; i < 60 * 240 && g.mode() == Mode::Play; i++) {
          g.update(dt, autoplay(g));
          if (i % 30 == 0) g.draw();
        }
        won += g.mode() == Mode::Won;
        clean += g.bumps() == 0;
        total += i / 60.0f;
        if (i / 60.0f > longest) longest = i / 60.0f;
      }
      printf("%2d %-16s won %d/%d, %d without bumps, average %.0fs, longest %.0fs\n", m + 1, kMissionList[m].title, won, seeds, clean, total / seeds, longest);
      bad += won != seeds;
    }
    return bad != 0;
  }
  if (argc >= 4 && !strcmp(argv[1], "soak")) {
    int first = atoi(argv[2]), count = atoi(argv[3]);
    const int limit = 60 * 180;
    for (int s = first; s < first + count; s++) {
      Game g;
      g.begin(s * 7919 + 1, Save());
      g.debugMission(-1);
      g.update(dt, none);
      int i = 0;
      for (; i < limit && g.mode() == Mode::Play; i++) {
        g.update(dt, autoplay(g));
        if (i % 7 == 0) g.draw();
      }
      for (int k = 0; k < gfx::W; k++)
        if (guarded[k] || guarded[gfx::W * (gfx::H + 1) + k]) { printf("OUT OF BOUNDS WRITE\n"); return 1; }
      printf("seed %d: %.0fs score %d bumps %d speed %.0f%s\n", s, i / 60.0f, g.score(), g.bumps(), g.speed(), i == limit ? " (survived)" : "");
    }
    return 0;
  }
  puts("usage: preview shots <dir> [seed] | preview soak <first> <count>");
  return 2;
}
