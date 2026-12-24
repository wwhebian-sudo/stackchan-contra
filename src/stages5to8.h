#pragma once

#include <M5Unified.h>
#include "joyc_input.h"
#include "sound_fx.h"
#include "stage2.h"

class SideCampaign {
public:
  SideCampaign(JoyCInput& input, SoundFX& sound, SharedRunState& shared);
  void reset(uint8_t stageNum, bool preserveLoadout);
  void update(const InputState& in, bool& outStageClear, bool& outGameOver);
  void render(LGFX_Sprite& fb);
  void updateLED(uint32_t frame);

  bool isBossActive() const { return _bossActive; }
  bool isEnding() const { return _endingActive; }

private:
  struct SPlat {
    int16_t x1, x2, y;
    bool moving = false;
    int16_t minX = 0, maxX = 0;
    int8_t vx = 0;
  };

  struct SHazard {
    bool active = false;
    int16_t x = 0, y = 0;
    uint8_t phaseOffset = 0;
  };

  struct SBullet {
    bool active = false;
    bool isEnemy = false;
    WeaponType wpn = WPN_N;
    float x = 0, y = 0, vx = 0, vy = 0, grav = 0, dmg = 1.0f;
    uint8_t age = 0;
  };

  struct SEnemy {
    bool active = false;
    // 0=跑兵/蜘蛛, 1=狙击/喷酸, 2=炮台, 3=装甲坦克, 4=异形卵囊, 5=飞囊, 6=道具徽章
    uint8_t kind = 0;
    float x = 0, y = 0, vx = 0, vy = 0, hp = 1.0f;
    int8_t dir = -1;
    uint8_t timer = 40, flash = 0;
    bool onGround = false;
    PowerupKind reward = PWR_S;
  };

  struct SPart {
    bool active = false;
    float x = 0, y = 0, vx = 0, vy = 0;
    uint16_t color = 0xFFFF;
    uint8_t life = 0, size = 2;
  };

  float queryPlatY(float x, float prevY, float newY, bool allowOneway, bool& outMoving, int8_t& outVx) const;
  void firePlayer();
  void spawnBullet(float x, float y, float vx, float vy, float grav, bool isEnemy, WeaponType wpn, float dmg);
  void spawnExplosion(float x, float y, int count, bool big);
  void killPlayer();
  void addScore(uint32_t pts);

  JoyCInput& _input;
  SoundFX& _sound;
  SharedRunState& _shared;

  uint8_t _stageNum = 5;  // 5=Snow, 6=Energy, 7=Hangar, 8=Alien Lair
  uint32_t _frame = 0;
  float _camX = 0;
  uint8_t _shakeTimer = 0;

  // 玩家状态
  float _px = 28, _py = 60, _pvx = 0, _pvy = 0;
  int8_t _facing = 1, _aimX = 1, _aimY = 0;
  bool _onGround = false, _prone = false, _dead = false;
  uint16_t _invuln = 120, _barrier = 0, _respawn = 0;
  uint8_t _fireCd = 0, _dropCd = 0, _runAnim = 0;
  uint16_t _ambientCd = 110;

  // Boss 状态
  bool _bossActive = false;
  bool _bossDying = false;
  bool _stageClear = false;
  bool _endingActive = false;
  uint16_t _clearTimer = 0;
  uint16_t _endingTimer = 0;
  uint8_t _bossDeathTimer = 0;
  float _bossX = 1970, _bossY = 44, _bossVx = 0.7f, _bossVy = 0.0f;
  float _bossHp = 44.0f, _bossMaxHp = 44.0f;
  uint8_t _bossFlash = 0, _bossFireCd = 55;

  static constexpr int MAX_PLATS = 36;
  static constexpr int MAX_HAZARDS = 12;
  static constexpr int MAX_BULLETS = 48;
  static constexpr int MAX_ENEMIES = 32;
  static constexpr int MAX_PARTS = 52;

  SPlat _plats[MAX_PLATS];
  int _numPlats = 0;
  SHazard _hazards[MAX_HAZARDS];
  int _numHazards = 0;
  SBullet _bullets[MAX_BULLETS];
  SEnemy _enemies[MAX_ENEMIES];
  SPart _parts[MAX_PARTS];
};
