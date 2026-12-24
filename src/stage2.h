#pragma once

#include <M5Unified.h>
#include "joyc_input.h"
#include "sound_fx.h"
#include "level1.h"

// 共享回调/上下文接口，让 Stage2 与 Stage1 共享生命、分数、武器与音效状态
struct SharedRunState {
  int16_t lives = 3;
  uint32_t score = 0;
  uint32_t nextExtraLifeScore = 20000;
  uint16_t kills = 0;
  WeaponType weapon = WPN_N;
  bool rapid = false;
  bool hardMode = false;
};

struct S2WallNode {
  bool active = false;
  bool isTurret = false;   // false=必打红色核心节点, true=辅助墙体炮台
  bool hasShutter = false; // 是否有开合装甲盖
  bool shutterOpen = true;
  float wallX = 120;       // 远端墙面逻辑坐标 [74..166]
  float wallY = 54;        // 远端墙面高度 [32..68]
  float hp = 6.0f;
  uint8_t flash = 0;
  uint8_t timer = 0;
  int8_t dropReward = -1;  // >=0 时打爆必掉对应 PowerupKind
};

struct S2CorridorEntity {
  bool active = false;
  uint8_t kind = 0;        // 0=走廊士兵, 1=滚地雷球, 2=敌方飞弹, 3=玩家子弹, 4=掉落道具
  WeaponType wpn = WPN_N;
  float x = 120;           // 逻辑横向 [30..210]，投射时随 z 收缩向 VP_X
  float y = 66;            // 目标/飞行高度
  float z = 0.0f;          // 深度: 0.0=玩家前景, 1.0=远端墙面
  float vx = 0;
  float vy = 0;
  float vz = 0;
  float dmg = 1.0f;
  float hp = 1.0f;
  uint8_t age = 0;
  uint8_t timer = 40;
  uint8_t flash = 0;
  int8_t dropReward = -1;
};

class Stage2Base {
public:
  Stage2Base(JoyCInput& input, SoundFX& sound, SharedRunState& shared);
  void reset(bool preserveLoadout, uint8_t stageNum = 2);
  void update(const InputState& in, bool& outStageClear, bool& outGameOver);
  void render(LGFX_Sprite& fb);
  void updateLED(uint32_t frame);

  uint8_t roomIndex() const { return _room; }
  bool isBossRoom() const { return _room == 5; }
  bool isBossDying() const { return _bossDying; }

private:
  void setupRoom(uint8_t room);
  void project(float worldX, float worldY, float z, int& sx, int& sy, float& scale) const;
  void firePlayer();
  void spawnBullet(float x, float y, float z, float vx, float vy, float vz,
                   bool isEnemy, WeaponType wpn, float dmg);
  void spawnDrop(float x, float z, PowerupKind kind);
  void spawnExplosion(int sx, int sy, int count, bool big);
  void killPlayer();
  void addScore(uint32_t pts);

  JoyCInput& _input;
  SoundFX& _sound;
  SharedRunState& _shared;

  uint32_t _frame = 0;
  uint8_t _stageNum = 2;       // 2 = Base 1, 4 = Base 2
  uint8_t _room = 0;           // 0..4 普通纵深通道房, 5=Base Boss 房
  uint16_t _roomTimer = 0;
  uint8_t _transitionTimer = 0; // 通关当前房间后奔跑穿门动画
  uint8_t _shakeTimer = 0;

  // 定期横向激光扫射警报/判定
  uint16_t _laserCycle = 0;

  // 玩家前景状态
  float _px = 120.0f;
  float _py = 0.0f;           // 跳跃离地高度 (0=地面, <0 空中)
  float _pvy = 0.0f;
  bool _pProne = false;
  bool _pDead = false;
  uint16_t _pInvuln = 120;
  uint16_t _pBarrier = 0;
  uint16_t _pRespawn = 0;
  uint8_t _pFireCd = 0;
  uint8_t _pRunAnim = 0;
  float _aimWallX = 120.0f;
  float _aimWallY = 52.0f;

  // 房间时间限制防卡死刷兵
  uint16_t _trooperSpawnCd = 70;
  uint16_t _mineSpawnCd = 110;

  // Room 5 关底电脑 Boss 状态
  float _bossCoreX = 120.0f;
  float _bossCoreVx = 0.75f;
  float _bossCoreHp = 55.0f;
  float _bossMaxHp = 55.0f;
  uint8_t _bossCoreFlash = 0;
  uint8_t _bossFireTimer = 45;
  bool _bossDying = false;
  uint8_t _bossDeathTimer = 0;
  bool _stageClear = false;
  uint16_t _clearTimer = 0;

  static constexpr int MAX_NODES = 6;
  static constexpr int MAX_ENTITIES = 56;
  static constexpr int MAX_PARTICLES = 48;

  S2WallNode _nodes[MAX_NODES];
  S2CorridorEntity _ents[MAX_ENTITIES];

  struct S2Particle {
    bool active = false;
    float x = 0, y = 0, vx = 0, vy = 0;
    uint16_t color = 0xFFFF;
    uint8_t life = 0, size = 2;
  } _parts[MAX_PARTICLES];
};
