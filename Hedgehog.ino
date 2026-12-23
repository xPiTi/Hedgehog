// Hedgehog - an autumn-to-summer forest run for the M5Stack Cardputer-Adv.
// Hardware glue only: display, keyboard and saved best score. The game lives in src/.
#include <M5Cardputer.h>
#include <Preferences.h>

#include "src/game.h"
#include "src/gfx.h"

static Game game;
static Preferences prefs;
static uint16_t* frames[2];  // one is sent by DMA while the other is drawn
static int current = 0;
static int savedBest = 0;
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
  // Raw positions, so Shift, Fn or Caps never change what a key does.
  for (auto& pos : M5Cardputer.Keyboard.keyList()) {
    switch (M5Cardputer.Keyboard.getKeyValue(pos).value_first) {
      case ' ': case ';': case 'w': case KEY_ENTER: in.jump = true; break;
      case '.': case 's': case 'z': in.roll = true; break;
      case 'p': case '`': in.pause = true; break;
      default: break;
    }
  }
  return in;
}

// One line every few seconds on USB serial: frame rate, slowest frame, state.
static void report(uint32_t drawMicros, float dt) {
  static uint32_t frameCount = 0, worst = 0, since = millis();
  frameCount++;
  if (drawMicros > worst) worst = drawMicros;
  uint32_t span = millis() - since;
  if (span < 3000) return;
  Serial.printf("board=%d fps=%.1f worst_draw=%.1fms last_dt=%.1fms heap=%u mode=%d score=%d\n",
                (int)M5.getBoard(), frameCount * 1000.0f / span, worst / 1000.0f, dt * 1000,
                (unsigned)ESP.getFreeHeap(), (int)game.mode(), game.score());
  frameCount = worst = 0;
  since = millis();
}

static void present() {
  uint16_t* frame = frames[current];
  // The panel wants big-endian pixels; swap two at a time.
  uint32_t* p = reinterpret_cast<uint32_t*>(frame);
  for (int i = 0; i < gfx::W * gfx::H / 2; i++) p[i] = (p[i] & 0x00FF00FF) << 8 | (p[i] >> 8 & 0x00FF00FF);
  auto& lcd = M5Cardputer.Display;
  lcd.waitDMA();
  lcd.pushImageDMA(0, 0, gfx::W, gfx::H, reinterpret_cast<lgfx::swap565_t*>(frame));
  current ^= 1;
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never stall the game when no PC is listening
  auto cfg = M5.config();
  cfg.internal_spk = false;
  cfg.internal_mic = false;
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness(140);

  for (auto& f : frames) {
    f = static_cast<uint16_t*>(heap_caps_malloc(gfx::W * gfx::H * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!f) halt("Out of memory");
  }
  prefs.begin("hedgehog", false);
  savedBest = prefs.getInt("best", 0);

  gfx::target(frames[0]);
  game.begin(esp_random(), savedBest);
  M5Cardputer.Display.startWrite();  // keep the bus: nothing else shares it
  lastMicros = micros();
}

void loop() {
  uint32_t now = micros();
  float dt = (now - lastMicros) * 1e-6f;
  lastMicros = now;

  game.update(dt, readInput());
  if (game.best() != savedBest) {
    savedBest = game.best();
    prefs.putInt("best", savedBest);
  }
  gfx::target(frames[current]);
  uint32_t t0 = micros();
  game.draw();
  uint32_t drawTime = micros() - t0;
  present();
  report(drawTime, dt);
}
