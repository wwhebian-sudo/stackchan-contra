#include <M5Unified.h>
#include "joyc_input.h"
#include "sound_fx.h"
#include "game.h"

namespace {
JoyCInput g_input;
SoundFX g_sound;
ContraGame g_game(g_input, g_sound);
LGFX_Sprite g_fb(&M5.Display);
InputState g_inState;
uint32_t g_lastFrameUs = 0;
constexpr uint32_t FRAME_US = 16667;  // ~60 FPS
}  // namespace

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  cfg.clear_display = true;
  cfg.output_power = true;
  cfg.internal_imu = false;
  cfg.internal_mic = false;
  cfg.external_display_value = 0;
  M5.begin(cfg);

  g_input.begin();
  M5.Display.setRotation(g_input.settings().rotation);
  M5.Display.setBrightness(200);
  M5.Display.fillScreen(TFT_BLACK);

  g_fb.setColorDepth(16);
  if (!g_fb.createSprite(SCREEN_W, SCREEN_H)) {
    g_fb.setColorDepth(8);
    g_fb.createSprite(SCREEN_W, SCREEN_H);
  }
  g_fb.setTextWrap(false);

  g_sound.begin();
  g_game.begin();
  g_lastFrameUs = micros();
}

void loop() {
  uint32_t nowUs = micros();
  if (nowUs - g_lastFrameUs < FRAME_US) {
    delay(1);
    return;
  }
  // 避免掉帧后追帧卡死
  if (nowUs - g_lastFrameUs > FRAME_US * 4) {
    g_lastFrameUs = nowUs;
  } else {
    g_lastFrameUs += FRAME_US;
  }

  M5.update();
  g_input.update(g_inState);
  g_game.tick(g_inState);
  g_game.render(g_fb);
  g_fb.pushSprite(0, 0);
}
