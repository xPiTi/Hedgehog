// Hedgehog - an autumn-to-summer forest run for the M5Stack Cardputer-Adv.
// Hardware glue only: display, keyboard and saved best score. The game lives in src/.
#include <M5Cardputer.h>
#include <Preferences.h>

#include "src/game.h"
#include "src/gfx.h"

static Game game;
static Preferences prefs;
static QueueHandle_t freeFrames, readyFrames;  // two framebuffers circulate between the cores
static uint32_t lastMicros;

static void halt(const char* why) {
  M5Cardputer.Display.setTextSize(2);
  M5Cardputer.Display.drawString(why, 8, 8);
  for (;;) delay(1000);
}

static Input readInput() {
  M5Cardputer.update();
  Input in;
  in.jump = M5Cardputer.BtnA.isPressed();
  static uint64_t held = 0;
  uint64_t down = 0;
  // Raw positions, so Shift, Fn or Caps never change what a key does.
  for (auto& pos : M5Cardputer.Keyboard.keyList()) {
    switch (M5Cardputer.Keyboard.getKeyValue(pos).value_first) {
      case ' ': case ';': case 'w': case KEY_ENTER: in.jump = true; break;
      case '.': case 's': case 'z': in.roll = true; break;
      case ',': case 'a': in.left = true; break;
      case '/': case 'd': in.right = true; break;
      case 'p': in.pause = true; break;
      case '`': in.pause = in.back = true; break;
      default: break;
    }
    // Typing: report each key once, when it goes down.
    uint64_t bit = 1ULL << (pos.y * 14 + pos.x);
    down |= bit;
    if (!(held & bit)) {
      char k = M5Cardputer.Keyboard.getKeyValue(pos).value_first;
      in.key = k == KEY_BACKSPACE ? '\b' : k == KEY_ENTER ? '\n' : k;
    }
  }
  held = down;
  return in;
}

static int batteryMillivolts = 0;

// One line every few seconds on USB serial: frame rate, slowest frame, state.
static void report(uint32_t drawMicros, float dt) {
  static uint32_t frameCount = 0, worst = 0, since = millis();
  frameCount++;
  if (drawMicros > worst) worst = drawMicros;
  uint32_t span = millis() - since;
  if (span < 3000) return;
  Serial.printf("board=%d fps=%.1f worst_draw=%.1fms last_dt=%.1fms heap=%u batt=%dmV/%d%% mode=%d score=%d\n",
                (int)M5.getBoard(), frameCount * 1000.0f / span, worst / 1000.0f, dt * 1000,
                (unsigned)ESP.getFreeHeap(), batteryMillivolts, (int)M5Cardputer.Power.getBatteryLevel(), (int)game.mode(), game.score());
  frameCount = worst = 0;
  since = millis();
}

// Runs on core 0: converts and sends finished frames while core 1 draws the next one.
// After setup this task is the only code that touches the display.
static void displayTask(void*) {
  auto& lcd = M5Cardputer.Display;
  lcd.startWrite();
  for (;;) {
    uint16_t* frame;
    xQueueReceive(readyFrames, &frame, portMAX_DELAY);
    // The panel wants big-endian pixels; swap two at a time.
    uint32_t* p = reinterpret_cast<uint32_t*>(frame);
    for (int i = 0; i < gfx::W * gfx::H / 2; i++) p[i] = (p[i] & 0x00FF00FF) << 8 | (p[i] >> 8 & 0x00FF00FF);
    lcd.pushImageDMA(0, 0, gfx::W, gfx::H, reinterpret_cast<lgfx::swap565_t*>(frame));
    lcd.waitDMA();
    // The transfer busy-waits. Sleep a moment every frame, or the idle task on this core
    // starves and the watchdog reboots the chip.
    vTaskDelay(2);
    xQueueSend(freeFrames, &frame, portMAX_DELAY);
  }
}

// ---------------------------------------------------------------- sound
// The speaker is only powered while the volume is above zero, so muted means truly silent.

struct SoundEvent { uint32_t effects; int8_t season; bool chase; };
static QueueHandle_t soundEvents;
static SemaphoreHandle_t speakerLock;  // held while the task feeds the speaker
static volatile bool speakerOn = false;

static void soundTask(void*) {
  constexpr int kBlock = 160;  // 10 ms
  static int16_t blocks[3][kBlock];  // one playing, one queued, one being filled
  static Synth synth;
  int next = 0;
  for (;;) {
    xSemaphoreTake(speakerLock, portMAX_DELAY);
    if (speakerOn) {
      SoundEvent e;
      while (xQueueReceive(soundEvents, &e, 0)) {
        synth.music(e.season, e.chase);
        for (int i = 0; i < (int)Sfx::Count; i++)
          if (e.effects >> i & 1) synth.play((Sfx)i);
      }
      synth.render(blocks[next], kBlock);
      M5Cardputer.Speaker.playRaw(blocks[next], kBlock, Synth::kRate, false, 1, 0);  // waits for a free slot
      next = (next + 1) % 3;
    }
    xSemaphoreGive(speakerLock);
    if (!speakerOn) vTaskDelay(pdMS_TO_TICKS(20));
  }
}

static void updateSound() {
  static const uint8_t loudness[kMaxVolume + 1] = {0, 35, 65, 105, 160, 230};
  static int volume = 0;
  static SoundEvent last = {0, -2, false};
  int want = game.save().volume;
  if (want != volume) {
    if (want == 0) {
      speakerOn = false;
      xSemaphoreTake(speakerLock, portMAX_DELAY);
      M5Cardputer.Speaker.end();
      xSemaphoreGive(speakerLock);
    } else {
      M5Cardputer.Speaker.setVolume(loudness[want]);
      if (volume == 0) {
        xQueueReset(soundEvents);
        last.season = -2;
        speakerOn = M5Cardputer.Speaker.begin();
      }
    }
    volume = want;
  }
  SoundEvent e = {game.takeSounds(), (int8_t)game.tune(), game.chased()};
  if (!speakerOn || (!e.effects && e.season == last.season && e.chase == last.chase)) return;
  if (xQueueSend(soundEvents, &e, 0)) last = e;
}

// Estimated from voltage, which sags and jitters, so it is averaged and read rarely.
static void updateBattery() {
  static float level = -1;
  static uint32_t next = 0;
  if ((int32_t)(millis() - next) < 0) return;
  next = millis() + 2000;
  batteryMillivolts = M5Cardputer.Power.getBatteryVoltage();
  if (batteryMillivolts < 2500) return;  // no battery or no reading
  float now = M5Cardputer.Power.getBatteryLevel();
  level = level < 0 ? now : level + (now - level) * 0.15f;
  game.setBattery((int)(level + 0.5f));
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never stall the game when no PC is listening
  auto cfg = M5.config();
  cfg.internal_spk = true;  // only configures it; updateSound() switches it on
  cfg.internal_mic = false;
  M5Cardputer.begin(cfg, true);
  // Which rotation is landscape depends on the board and M5GFX version.
  for (int r : {0, 1}) {
    M5Cardputer.Display.setRotation(r);
    if (M5Cardputer.Display.width() > M5Cardputer.Display.height()) break;
  }
  M5Cardputer.Display.setBrightness(140);

  auto spk = M5Cardputer.Speaker.config();
  spk.task_pinned_core = 0;
  spk.task_priority = 4;  // above the display task, which hogs core 0
  spk.dma_buf_count = 4;  // short queue, so effects are not late
  M5Cardputer.Speaker.config(spk);
  soundEvents = xQueueCreate(8, sizeof(SoundEvent));
  speakerLock = xSemaphoreCreateMutex();
  if (!soundEvents || !speakerLock ||
      xTaskCreatePinnedToCore(soundTask, "sound", 4096, nullptr, 3, nullptr, 0) != pdPASS)
    halt("Out of memory");

  freeFrames = xQueueCreate(2, sizeof(uint16_t*));
  readyFrames = xQueueCreate(2, sizeof(uint16_t*));
  if (!freeFrames || !readyFrames) halt("Out of memory");
  for (int i = 0; i < 2; i++) {
    uint16_t* f = static_cast<uint16_t*>(heap_caps_malloc(gfx::W * gfx::H * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!f) halt("Out of memory");
    xQueueSend(freeFrames, &f, 0);
  }
  prefs.begin("hedgehog", false);
  Save save;
  save.best = prefs.getInt("best", 0);
  prefs.getString("name", save.name, sizeof save.name);
  prefs.getBytes("stars", save.stars, sizeof save.stars);
  save.volume = prefs.getUChar("volume", 0);  // muted until the player turns it up

  game.begin(esp_random(), save);
  if (xTaskCreatePinnedToCore(displayTask, "display", 4096, nullptr, 2, nullptr, 0) != pdPASS) halt("Out of memory");
  lastMicros = micros();
}

void loop() {
  uint32_t now = micros();
  float dt = (now - lastMicros) * 1e-6f;
  lastMicros = now;

  game.update(dt, readInput());
  if (game.takeDirty()) {
    const Save& s = game.save();
    prefs.putInt("best", s.best);
    prefs.putString("name", s.name);
    prefs.putBytes("stars", s.stars, sizeof s.stars);
    prefs.putUChar("volume", s.volume);
  }
  updateBattery();
  updateSound();
  uint16_t* frame;
  xQueueReceive(freeFrames, &frame, portMAX_DELAY);
  gfx::target(frame);
  uint32_t t0 = micros();
  game.draw();
  uint32_t drawTime = micros() - t0;
  xQueueSend(readyFrames, &frame, portMAX_DELAY);
  report(drawTime, dt);
}
