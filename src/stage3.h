#pragma once

#include <M5Unified.h>
#include "joyc_input.h"
#include "sound_fx.h"
#include "stage2.h"

class Stage3Waterfall {
public:
  Stage3Waterfall(JoyCInput& input, SoundFX& sound, SharedRunState& shared);
  void reset(bool preserveLoadout);
  void update(const InputState& in, bool& outStageClear, bool& outGameOver);
  void render(LGFX_Sprite& fb);
  void updateLED(uint32_t frame);

  bool isBossActive() const { return _bossActive; }

private:
  struct Ledge {
    int16_t x1, x2, y;
    bool moving = false;
    int8_t dir = 1;
  };

  struct S3Bullet {
    bool active = false;
    bool isEnemy = false;
    WeaponType wpn = WPN_N;
    float x = 0, y = 0, vx = 0, vy = 0, dmg = 1.0f;
    uint8_t age = 0;
  };

  struct S3Enemy {
    bool active = false;
    uint8_t kind = 0;  // 0=悬崖狙击手, 1=岩壁炮台, 2=落石, 3=飞囊道具, 4=掉落徽章
    float x = 0, y = 0, vx = 0, vy = 0, hp = 3.0f;
    uint8_t timer = 40, flash = 0;
    PowerupKind reward = PWR_S;
  };

  struct S3Part {
    bool active = false;
    float x = 0, y = 0, vx = 0, vy = 0;
    uint16_t color = 0xFFFF;
    uint8_t life = 0, size = 2;
  };

  float queryLedgeY(float x, float prevY, float newY, bool allowDrop) const;
  void firePlayer();
  void spawnBullet(float x, float y, float vx, float vy, bool isEnemy, WeaponType wpn, float dmg);
  void spawnExplosion(float x, float y, int count, bool big);
  void killPlayer();
  void addScore(uint32_t pts);

  JoyCInput& _input;
  SoundFX& _sound;
  SharedRunState& _shared;

  uint32_t _frame = 0;
  float _camY = 0;
  uint8_t _shakeTimer = 0;

  // 玩家状态
  float _px = 120, _py = 1094, _pvx = 0, _pvy = 0;
  int8_t _facing = 1, _aimX = 1, _aimY = 0;
  bool _onGround = false, _prone = false, _dead = false;
  uint16_t _invuln = 120, _barrier = 0, _respawn = 0;
  uint8_t _fireCd = 0, _dropCd = 0, _runAnim = 0;

  // Boss: 瀑布顶端异形触手巨兽
  bool _bossActive = false;
  bool _bossDying = false;
  bool _stageClear = false;
  uint16_t _clearTimer = 0;
  uint8_t _bossDeathTimer = 0;
  float _bossHp = 40.0f, _bossMaxHp = 40.0f;
  float _leftArmHp = 10.0f, _rightArmHp = 10.0f;
  uint8_t _bossFlash = 0, _leftFlash = 0, _rightFlash = 0;
  uint8_t _bossFireCd = 55;
  uint16_t _boulderCd = 140;

  static constexpr int MAX_LEDGES = 80;
  static constexpr int MAX_BULLETS = 44;
  static constexpr int MAX_ENEMIES = 24;
  static constexpr int MAX_PARTS = 48;

  Ledge _ledges[MAX_LEDGES];
  int _numLedges = 0;
  S3Bullet _bullets[MAX_BULLETS];
  S3Enemy _enemies[MAX_ENEMIES];
  S3Part _parts[MAX_PARTS];
};
