#pragma once

#include <Arduino.h>
#include <Wire.h>

struct GameSettings {
  uint8_t rotation = 1;         // 1 = 摇杆在左(默认横屏), 3 = 倒转180度(摇杆在右)
  bool autoFire = true;         // 默认自动发子弹，M5键(BtnA)专注跳跃
  bool swapXY = true;           // rotation=3 时物理上下对应屏幕左右
  int8_t signX = -1;            // raw 轴映射到游戏 X 的符号 (+1 / -1)
  int8_t signY = -1;            // raw 轴映射到游戏 Y 的符号 (+1 / -1, 屏幕上方为 -Y)
  bool sfxEnabled = true;
  bool bgmEnabled = true;
  uint32_t highScore = 20000;
};

struct InputState {
  // 标准化摇杆模拟值 [-127, 127] (已应用方向映射与零点校准)
  int8_t joyX = 0;
  int8_t joyY = 0;

  // 8向数字方向 (-1, 0, +1)
  int8_t dirX = 0;
  int8_t dirY = 0;
  int8_t prevDirX = 0;
  int8_t prevDirY = 0;

  // 动作按键状态
  bool fireHeld = false;
  bool firePressed = false;
  bool jumpHeld = false;
  bool jumpPressed = false;

  // 原始硬件按键与辅助键
  bool btnAHeld = false;      // M5 大键
  bool btnAPressed = false;
  bool btnBHeld = false;      // 顶部侧键
  bool btnBPressed = false;
  bool joyBtnHeld = false;    // 摇杆中键按下
  bool joyBtnPressed = false;
  bool pwrPressed = false;    // 底部电源键短按

  bool joyConnected = false;
  uint8_t joyAddr = 0;
  int8_t rawX = 0;
  int8_t rawY = 0;
  uint8_t rawBtn = 1;
};

class JoyCInput {
public:
  bool begin();
  void update(InputState& out);
  void calibrateCenter();
  void setLED(uint8_t r, uint8_t g, uint8_t b);

  void loadSettings();
  void saveSettings();
  GameSettings& settings() { return _settings; }
  const GameSettings& settings() const { return _settings; }

  // 校准向导辅助：根据玩家向右推和向上推时的原始读数自动决定 swapXY / signX / signY
  void applyDirectionCalibration(int8_t rightRawX, int8_t rightRawY,
                                   int8_t upRawX, int8_t upRawY);

  bool readRaw(int8_t& outX, int8_t& outY, uint8_t& outBtn);
  bool isConnected() const { return _connected; }
  uint8_t address() const { return _addr; }

private:
  bool probeBus(uint8_t sda, uint8_t scl);
  bool checkI2CAddr(uint8_t addr);
  bool readRegByte(uint8_t reg, uint8_t& val);
  void updateDefaultAxisForRotation();

  GameSettings _settings;
  bool _connected = false;
  bool _legacyJoyC = false;
  uint8_t _addr = 0x54;
  uint8_t _sda = 0;
  uint8_t _scl = 26;

  int8_t _centerRawX = 0;
  int8_t _centerRawY = 0;
  uint8_t _idleBtnVal = 1;
  bool _prevJoyBtn = false;
  int8_t _prevDirX = 0;
  int8_t _prevDirY = 0;
  uint8_t _reprobeCooldown = 0;

  uint8_t _lastR = 255;
  uint8_t _lastG = 255;
  uint8_t _lastB = 255;
  uint32_t _lastLedMs = 0;
};
