#include "joyc_input.h"
#include <M5Unified.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include <cmath>

namespace {
constexpr uint8_t MINIJOYC_ADDR = 0x54;
constexpr uint8_t LEGACY_JOYC_ADDR = 0x38;
constexpr uint8_t REG_POS_X_8BIT = 0x20;
constexpr uint8_t REG_POS_Y_8BIT = 0x21;
constexpr uint8_t REG_BTN = 0x30;
constexpr uint8_t REG_RGB = 0x40;
constexpr const char* NVS_NS = "contra_cfg3";
}  // namespace

void JoyCInput::loadSettings() {
  Preferences prefs;
  if (!prefs.begin(NVS_NS, true)) return;
  _settings.rotation = prefs.getUChar("rot", 1);
  if (_settings.rotation != 1 && _settings.rotation != 3) {
    _settings.rotation = 3;
  }
  _settings.autoFire = prefs.getBool("auto", true);
  bool hasCalib = prefs.getBool("cal", false);
  if (hasCalib) {
    _settings.swapXY = prefs.getBool("swap", true);
    _settings.signX = prefs.getChar("sx", -1);
    _settings.signY = prefs.getChar("sy", -1);
  } else {
    updateDefaultAxisForRotation();
  }
  _settings.sfxEnabled = prefs.getBool("sfx", true);
  _settings.bgmEnabled = prefs.getBool("bgm", true);
  _settings.highScore = prefs.getUInt("hi", 20000);
  prefs.end();
}

void JoyCInput::saveSettings() {
  Preferences prefs;
  if (!prefs.begin(NVS_NS, false)) return;
  prefs.putUChar("rot", _settings.rotation);
  prefs.putBool("auto", _settings.autoFire);
  prefs.putBool("cal", true);
  prefs.putBool("swap", _settings.swapXY);
  prefs.putChar("sx", _settings.signX);
  prefs.putChar("sy", _settings.signY);
  prefs.putBool("sfx", _settings.sfxEnabled);
  prefs.putBool("bgm", _settings.bgmEnabled);
  prefs.putUInt("hi", _settings.highScore);
  prefs.end();
}

void JoyCInput::updateDefaultAxisForRotation() {
  // rotation=1 (摇杆在左侧横屏): 物理向下(rawY<0) -> 游戏向右(+X), 物理向右(rawX>0) -> 游戏向上(-Y)
  if (_settings.rotation == 1) {
    _settings.swapXY = true;
    _settings.signX = -1;
    _settings.signY = -1;
  } else {
    // rotation=3 (倒转180度): 方向取反
    _settings.swapXY = true;
    _settings.signX = 1;
    _settings.signY = 1;
  }
}

void JoyCInput::applyDirectionCalibration(int8_t rightRawX, int8_t rightRawY,
                                          int8_t upRawX, int8_t upRawY) {
  int dxR = rightRawX - _centerRawX;
  int dyR = rightRawY - _centerRawY;
  int dxU = upRawX - _centerRawX;
  int dyU = upRawY - _centerRawY;

  if (abs(dxR) >= abs(dyR)) {
    _settings.swapXY = false;
    _settings.signX = (dxR >= 0) ? 1 : -1;
    _settings.signY = (dyU >= 0) ? -1 : 1;
  } else {
    _settings.swapXY = true;
    _settings.signX = (dyR >= 0) ? 1 : -1;
    _settings.signY = (dxU >= 0) ? -1 : 1;
  }
  saveSettings();
}

bool JoyCInput::checkI2CAddr(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission(true) == 0;
}

bool JoyCInput::readRegByte(uint8_t reg, uint8_t& val) {
  Wire.beginTransmission(_addr);
  Wire.write(reg);
  if (Wire.endTransmission(true) != 0) return false;
  if (Wire.requestFrom((uint8_t)_addr, (uint8_t)1) < 1) return false;
  val = static_cast<uint8_t>(Wire.read());
  return true;
}

bool JoyCInput::probeBus(uint8_t sda, uint8_t scl) {
  Wire.end();
  gpio_reset_pin((gpio_num_t)sda);
  gpio_reset_pin((gpio_num_t)scl);
  delay(8);
  Wire.begin(sda, scl, 100000UL);
  Wire.setTimeOut(15);
  delay(15);

  if (checkI2CAddr(MINIJOYC_ADDR)) {
    _sda = sda;
    _scl = scl;
    _addr = MINIJOYC_ADDR;
    _legacyJoyC = false;
    return true;
  }
  if (checkI2CAddr(LEGACY_JOYC_ADDR)) {
    _sda = sda;
    _scl = scl;
    _addr = LEGACY_JOYC_ADDR;
    _legacyJoyC = true;
    return true;
  }
  return false;
}

static void i2cBusRecover(uint8_t sda, uint8_t scl) {
  gpio_reset_pin((gpio_num_t)sda);
  gpio_reset_pin((gpio_num_t)scl);
  pinMode(sda, INPUT_PULLUP);
  pinMode(scl, OUTPUT_OPEN_DRAIN);
  digitalWrite(scl, HIGH);
  delayMicroseconds(10);
  for (int i = 0; i < 9; ++i) {
    digitalWrite(scl, LOW);
    delayMicroseconds(10);
    digitalWrite(scl, HIGH);
    delayMicroseconds(10);
  }
  pinMode(scl, INPUT_PULLUP);
}

bool JoyCInput::begin() {
  loadSettings();
  delay(80);

  const uint8_t pairs[][2] = {{0, 26}, {26, 0}, {32, 33}};
  _connected = false;
  for (int retry = 0; retry < 4 && !_connected; ++retry) {
    for (auto& pr : pairs) {
      i2cBusRecover(pr[0], pr[1]);
      if (probeBus(pr[0], pr[1])) {
        _connected = true;
        break;
      }
    }
    if (!_connected) delay(40);
  }
  if (_connected) {
    calibrateCenter();
    setLED(0, 60, 12);
    Serial.printf("[JoyC] Connected addr=0x%02X SDA=%d SCL=%d center=(%d,%d) idleBtn=%u\n",
                  _addr, _sda, _scl, _centerRawX, _centerRawY, _idleBtnVal);
  } else {
    // 保持默认 G0/G26 总线在线，便于热插拔快速重探
    probeBus(0, 26);
    Serial.println("[JoyC] Not found on G0/G26 or G32/G33");
  }
  return _connected;
}

bool JoyCInput::readRaw(int8_t& outX, int8_t& outY, uint8_t& outBtn) {
  if (!_connected) return false;

  if (!_legacyJoyC) {
    uint8_t bx = 0, by = 0, bbtn = 1;
    if (!readRegByte(REG_POS_X_8BIT, bx)) return false;
    if (!readRegByte(REG_POS_Y_8BIT, by)) return false;
    if (!readRegByte(REG_BTN, bbtn)) return false;
    outX = static_cast<int8_t>(bx);
    outY = static_cast<int8_t>(by);
    outBtn = bbtn;
    return true;
  } else {
    if (Wire.requestFrom((uint8_t)_addr, (uint8_t)3) < 3) return false;
    int rx = static_cast<int>(Wire.read()) - 100;
    int ry = static_cast<int>(Wire.read()) - 100;
    outX = static_cast<int8_t>(constrain(rx, -127, 127));
    outY = static_cast<int8_t>(constrain(ry, -127, 127));
    outBtn = static_cast<uint8_t>(Wire.read());
    return true;
  }
}

void JoyCInput::calibrateCenter() {
  if (!_connected) return;
  int sumX = 0;
  int sumY = 0;
  int count = 0;
  uint8_t btnVote = 0;
  for (int i = 0; i < 8; ++i) {
    int8_t rx = 0, ry = 0;
    uint8_t rb = 1;
    if (readRaw(rx, ry, rb)) {
      sumX += rx;
      sumY += ry;
      btnVote += (rb != 0) ? 1 : 0;
      ++count;
    }
    delay(4);
  }
  if (count > 0) {
    _centerRawX = static_cast<int8_t>(sumX / count);
    _centerRawY = static_cast<int8_t>(sumY / count);
    _idleBtnVal = (btnVote > count / 2) ? 1 : 0;
  }
}

void JoyCInput::setLED(uint8_t r, uint8_t g, uint8_t b) {
  if (!_connected || _legacyJoyC) return;
  uint32_t now = millis();
  if (r == _lastR && g == _lastG && b == _lastB) return;
  if (now - _lastLedMs < 35) return;
  _lastR = r;
  _lastG = g;
  _lastB = b;
  _lastLedMs = now;

  Wire.beginTransmission(_addr);
  Wire.write(REG_RGB);
  Wire.write(r);
  Wire.write(g);
  Wire.write(b);
  Wire.endTransmission(true);
}

void JoyCInput::update(InputState& out) {
  out.prevDirX = _prevDirX;
  out.prevDirY = _prevDirY;

  out.btnAHeld = M5.BtnA.isPressed();
  out.btnAPressed = M5.BtnA.wasPressed();
  out.btnBHeld = M5.BtnB.isPressed();
  out.btnBPressed = M5.BtnB.wasPressed();
  out.pwrPressed = M5.BtnPWR.wasClicked();

  // 若开机未检测到摇杆（比如热插拔），每秒快速重探一次 0x54 / 0x38
  if (!_connected) {
    if (_reprobeCooldown > 0) {
      --_reprobeCooldown;
    } else {
      _reprobeCooldown = 60;
      if (checkI2CAddr(MINIJOYC_ADDR)) {
        _addr = MINIJOYC_ADDR;
        _legacyJoyC = false;
        _connected = true;
        calibrateCenter();
      } else if (checkI2CAddr(LEGACY_JOYC_ADDR)) {
        _addr = LEGACY_JOYC_ADDR;
        _legacyJoyC = true;
        _connected = true;
        calibrateCenter();
      }
    }
  }

  out.joyConnected = _connected;
  out.joyAddr = _addr;

  int8_t rx = 0, ry = 0;
  uint8_t rb = _idleBtnVal;
  if (_connected && readRaw(rx, ry, rb)) {
    out.rawX = rx;
    out.rawY = ry;
    out.rawBtn = rb;

    int cx = static_cast<int>(rx) - static_cast<int>(_centerRawX);
    int cy = static_cast<int>(ry) - static_cast<int>(_centerRawY);
    int mappedX = (_settings.swapXY ? cy : cx) * _settings.signX;
    int mappedY = (_settings.swapXY ? cx : cy) * _settings.signY;
    out.joyX = static_cast<int8_t>(constrain(mappedX, -127, 127));
    out.joyY = static_cast<int8_t>(constrain(mappedY, -127, 127));

    // 8向方向判定（死区 26，斜向扇区判定）
    float fx = static_cast<float>(out.joyX);
    float fy = static_cast<float>(out.joyY);
    float mag = sqrtf(fx * fx + fy * fy);
    if (mag < 26.0f) {
      out.dirX = 0;
      out.dirY = 0;
    } else {
      float ax = fabsf(fx);
      float ay = fabsf(fy);
      out.dirX = (ax > ay * 0.42f) ? (fx > 0 ? 1 : -1) : 0;
      out.dirY = (ay > ax * 0.42f) ? (fy > 0 ? 1 : -1) : 0;
    }

    bool joyBtnNow = (rb != _idleBtnVal);
    out.joyBtnHeld = joyBtnNow;
    out.joyBtnPressed = joyBtnNow && !_prevJoyBtn;
    _prevJoyBtn = joyBtnNow;
  } else {
    out.joyX = 0;
    out.joyY = 0;
    out.dirX = 0;
    out.dirY = 0;
    out.joyBtnHeld = false;
    out.joyBtnPressed = false;
  }

  _prevDirX = out.dirX;
  _prevDirY = out.dirY;

  // M5 大键 (BtnA) 作为跳跃键！
  out.jumpHeld = out.btnAHeld;
  out.jumpPressed = out.btnAPressed;

  // 手动开火备用（若用户在暂停菜单关闭自动开火，则用顶部 BtnB 或摇杆中键开火）
  out.fireHeld = _settings.autoFire ? true : (out.btnBHeld || out.joyBtnHeld);
  out.firePressed = _settings.autoFire ? false : (out.btnBPressed || out.joyBtnPressed);
}
