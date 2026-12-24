#pragma once

#include <M5Unified.h>
#include "joyc_input.h"
#include "sound_fx.h"
#include "level1.h"
#include "stage2.h"
#include "stage3.h"
#include "stages5to8.h"

enum GameState : uint8_t {
  STATE_TITLE = 0,
  STATE_STAGE_INTRO,
  STATE_PLAYING,
  STATE_PAUSED,
  STATE_CALIBRATE,
  STATE_BOSS_DYING,
  STATE_STAGE_CLEAR,
  STATE_GAME_OVER,
};

struct Bullet {
  bool active = false;
  bool isEnemy = false;
  WeaponType wpn = WPN_N;
  float x = 0;
  float y = 0;
  float vx = 0;
  float vy = 0;
  float gravity = 0;
  float dmg = 1.0f;
  uint8_t age = 0;
  bool pierce = false;
};

struct Enemy {
  bool active = false;
  EnemyKind kind = ENM_RUNNER;
  float x = 0;
  float y = 0;
  float vx = 0;
  float vy = 0;
  int8_t dir = -1;
  float hp = 1.0f;
  uint8_t stateTimer = 0;
  uint8_t fireCooldown = 40;
  uint8_t flashTimer = 0;
  bool onGround = false;
  bool armored = false;  // Pillbox 缩回时无敌
  uint8_t animTick = 0;
};

struct Capsule {
  bool active = false;
  float x = 0;
  float y = 0;
  float baseY = 0;
  PowerupKind reward = PWR_M;
  uint8_t age = 0;
};

struct PowerupDrop {
  bool active = false;
  float x = 0;
  float y = 0;
  float vx = 0;
  float vy = 0;
  PowerupKind kind = PWR_M;
};

struct Particle {
  bool active = false;
  float x = 0;
  float y = 0;
  float vx = 0;
  float vy = 0;
  uint16_t color = 0xFFFF;
  uint8_t life = 0;
  uint8_t maxLife = 12;
  uint8_t size = 2;
};

struct BossState {
  bool active = false;
  bool defeated = false;
  float coreHp = 48.0f;
  float leftCannonHp = 14.0f;
  float rightCannonHp = 14.0f;
  bool sniperAlive = true;
  uint8_t sniperTimer = 60;
  uint8_t sniperRespawn = 0;
  uint8_t cannonTimer = 50;
  uint8_t coreFlash = 0;
  uint8_t leftFlash = 0;
  uint8_t rightFlash = 0;
  uint8_t deathTimer = 0;
};

class ContraGame {
public:
  ContraGame(JoyCInput& input, SoundFX& sound);
  void begin();
  void tick(const InputState& in);
  void render(LGFX_Sprite& fb);

private:
  void resetRun(bool hardMode = false);
  void startStage(uint8_t stageNum, bool preserveLoadout);
  void syncSharedFromGame(bool preserveLoadout);
  void syncGameFromShared();
  void spawnPlayer(bool fullReset);
  void firePlayerWeapon();
  void spawnEnemyBullet(float x, float y, float vx, float vy, float gravity = 0.0f);
  void spawnExplosion(float x, float y, int count = 12, bool big = false);
  void spawnSplash(float x, float y);

  float queryGroundY(float x, float prevBottomY, float newBottomY, bool allowOneway, bool& outIsWater, bool& outIsOneway) const;
  bool isBridgeActiveAt(float x, float& outY) const;

  void updateTitle(const InputState& in);
  void updateIntro();
  void updatePlaying(const InputState& in);
  void updatePaused(const InputState& in);
  void updateCalibrate(const InputState& in);
  void updateBossDying();
  void updateStageClear(const InputState& in);
  void updateGameOver(const InputState& in);

  void updatePlayer(const InputState& in);
  void updateSpawns();
  void updateBridges();
  void updateEnemies();
  void updateBoss();
  void updateBullets();
  void updateCapsulesAndDrops();
  void updateParticles();
  void updateLED();

  void killPlayer();
  void addScore(uint32_t pts);

  void renderTitle(LGFX_Sprite& fb);
  void renderIntro(LGFX_Sprite& fb);
  void renderWorld(LGFX_Sprite& fb);
  void renderHUD(LGFX_Sprite& fb);
  void renderPauseOverlay(LGFX_Sprite& fb);
  void renderCalibrateOverlay(LGFX_Sprite& fb);
  void renderStageClear(LGFX_Sprite& fb);
  void renderGameOver(LGFX_Sprite& fb);

  JoyCInput& _input;
  SoundFX& _sound;

  GameState _state = STATE_TITLE;
  uint8_t _currentStage = 1;  // 1..8 关卡
  uint8_t _selectedStartStage = 1;
  SharedRunState _shared;
  Stage2Base _stage2;
  Stage3Waterfall _stage3;
  SideCampaign _sideCampaign;

  uint32_t _frame = 0;
  uint16_t _stateTimer = 0;
  bool _hardMode = false;
  bool _konami30 = false;
  uint8_t _konamiStep = 0;

  // 菜单与校准状态
  uint8_t _titleCursor = 0;
  uint8_t _pauseCursor = 0;
  uint8_t _calStage = 0;  // 0=居中, 1=向右, 2=向上, 3=完成
  bool _calFromPause = false;
  int8_t _calRightX = 0, _calRightY = 0;
  int8_t _calUpX = 0, _calUpY = 0;

  // 世界相机与震动
  float _camX = 0;
  uint8_t _shakeTimer = 0;

  // 玩家状态
  struct Player {
    float x = 24;
    float y = 60;
    float vx = 0;
    float vy = 0;
    int8_t facing = 1;
    int8_t aimX = 1;
    int8_t aimY = 0;
    bool onGround = false;
    bool onOneway = false;
    bool inWater = false;
    bool duckingWater = false;
    bool prone = false;
    bool dead = false;
    uint16_t invulnTimer = 0;
    uint16_t barrierTimer = 0;
    uint16_t respawnTimer = 0;
    uint8_t fireCooldown = 0;
    uint8_t dropThroughTimer = 0;
    uint8_t runAnim = 0;
    WeaponType weapon = WPN_N;
    bool rapid = false;
  } _p;

  int16_t _lives = 3;
  uint32_t _score = 0;
  uint32_t _nextExtraLifeScore = 20000;
  uint16_t _kills = 0;

  // 桥段状态 (2座桥 x 13节)
  struct BridgeRuntime {
    bool triggered = false;
    uint8_t nextExplodeIdx = 0;
    uint8_t timer = 0;
    bool segAlive[13];
    uint8_t segFlash[13];
  } _bridges[2];

  // 触发标记
  bool _enemySpawned[NUM_ENEMY_SPAWNS];
  bool _capsuleSpawned[NUM_CAPSULES];
  uint16_t _ambientRunnerTimer = 110;

  static constexpr int MAX_BULLETS = 48;
  static constexpr int MAX_ENEMIES = 16;
  static constexpr int MAX_CAPSULES = 3;
  static constexpr int MAX_DROPS = 4;
  static constexpr int MAX_PARTICLES = 64;

  Bullet _bullets[MAX_BULLETS];
  Enemy _enemies[MAX_ENEMIES];
  Capsule _capsules[MAX_CAPSULES];
  PowerupDrop _drops[MAX_DROPS];
  Particle _particles[MAX_PARTICLES];
  BossState _boss;
};
