#include "stage2.h"
#include "sprites.h"
#include <cmath>
#include <cstring>

namespace {
constexpr float VP_X = 120.0f;
constexpr float VP_Y = 50.0f;
constexpr int WALL_X1 = 68;
constexpr int WALL_X2 = 172;
constexpr int WALL_Y1 = 24;
constexpr int WALL_Y2 = 74;
constexpr float FLOOR_FG_Y = 120.0f;
constexpr float FLOOR_BG_Y = 74.0f;

constexpr uint8_t ENT_TROOPER = 0;
constexpr uint8_t ENT_MINE    = 1;
constexpr uint8_t ENT_EBULLET = 2;
constexpr uint8_t ENT_PBULLET = 3;
constexpr uint8_t ENT_DROP    = 4;

// 从背影绘制前景纵深魂斗罗主角 (14x22 站立/奔跑)
const char* const HERO_BACK1_SPR[20] = {
  "....RRRRRR....",
  "...RRRRRRRR...",
  "...HHHHHHHH...",
  "...HHHHHHHH...",
  "....SSSSSS....",
  "..SSBBBBBBSS..",
  ".SS.BBBBBB.GG.",
  ".SS.BBBBBB.GG.",
  "....BBBBBB....",
  "....BBBBBB....",
  "...BBB..BBB...",
  "...BB....BB...",
  "..DDD....DDD..",
  "..DD......DD..",
  ".GGG......GG..",
  ".KKK......KK..",
  "..............",
  "..............",
  "..............",
  "..............",
};

const char* const HERO_BACK2_SPR[20] = {
  "..............",
  "....RRRRRR....",
  "...RRRRRRRR...",
  "...HHHHHHHH...",
  "...HHHHHHHH...",
  "....SSSSSS....",
  "..SSBBBBBBSS..",
  ".SS.BBBBBB.GG.",
  "....BBBBBB.GG.",
  "....BBBBBB....",
  "...BBBBBBBB...",
  "...BB....BB...",
  "...DD....DD...",
  "..DDD....DDD..",
  "..GG......GG..",
  "..KK......KK..",
  "..............",
  "..............",
  "..............",
  "..............",
};

uint16_t s2DropColor(PowerupKind k) {
  switch (k) {
    case PWR_M: return Pal::ORANGE;
    case PWR_S: return Pal::ENEMY_RED;
    case PWR_L: return Pal::CYAN;
    case PWR_F: return Pal::YELLOW;
    case PWR_R: return Pal::GRASS_HI;
    case PWR_B: return Pal::MAGENTA;
    default:    return Pal::WHITE;
  }
}

char s2DropChar(PowerupKind k) {
  switch (k) {
    case PWR_M: return 'M';
    case PWR_S: return 'S';
    case PWR_L: return 'L';
    case PWR_F: return 'F';
    case PWR_R: return 'R';
    case PWR_B: return 'B';
    default:    return 'M';
  }
}
}  // namespace

Stage2Base::Stage2Base(JoyCInput& input, SoundFX& sound, SharedRunState& shared)
    : _input(input), _sound(sound), _shared(shared) {}

void Stage2Base::project(float worldX, float worldY, float z,
                         int& sx, int& sy, float& scale) const {
  // z = 0.0 (前景) -> scale = 1.0, z = 1.0 (远墙) -> scale = 0.433
  scale = 1.0f - 0.567f * z;
  sx = static_cast<int>(VP_X + (worldX - VP_X) * scale);
  sy = static_cast<int>(worldY);
}

void Stage2Base::addScore(uint32_t pts) {
  _shared.score += pts;
  if (_shared.score > _input.settings().highScore) {
    _input.settings().highScore = _shared.score;
  }
  if (_shared.score >= _shared.nextExtraLifeScore) {
    ++_shared.lives;
    _shared.nextExtraLifeScore += 30000;
    _sound.playSfx(SFX_POWERUP);
  }
}

void Stage2Base::spawnExplosion(int sx, int sy, int count, bool big) {
  for (int i = 0; i < count; ++i) {
    for (int s = 0; s < MAX_PARTICLES; ++s) {
      if (!_parts[s].active) {
        auto& pt = _parts[s];
        pt.active = true;
        pt.x = sx + random(-4, 5);
        pt.y = sy + random(-4, 5);
        float a = random(0, 360) * 0.017453f;
        float spd = (big ? 1.8f : 1.1f) * (0.4f + random(0, 10) / 10.0f);
        pt.vx = cosf(a) * spd;
        pt.vy = sinf(a) * spd;
        int c = random(0, 3);
        pt.color = (c == 0) ? Pal::YELLOW : (c == 1 ? Pal::ORANGE : Pal::WHITE);
        pt.life = big ? random(12, 22) : random(8, 15);
        pt.size = big ? random(2, 4) : 2;
        break;
      }
    }
  }
}

void Stage2Base::reset(bool preserveLoadout, uint8_t stageNum) {
  _stageNum = stageNum;
  _frame = 0;
  _room = 0;
  _roomTimer = 0;
  _transitionTimer = 0;
  _shakeTimer = 0;
  _laserCycle = 0;
  _px = 120.0f;
  _py = 0.0f;
  _pvy = 0.0f;
  _pProne = false;
  _pDead = false;
  _pInvuln = 110;
  _pBarrier = 0;
  _pRespawn = 0;
  _pFireCd = 0;
  _bossDying = false;
  _bossDeathTimer = 0;
  _stageClear = false;
  _clearTimer = 0;
  if (!preserveLoadout) {
    _shared.weapon = WPN_N;
    _shared.rapid = false;
  }
  memset(_parts, 0, sizeof(_parts));
  setupRoom(0);
}

void Stage2Base::setupRoom(uint8_t room) {
  _room = room;
  _roomTimer = 0;
  _laserCycle = 0;
  memset(_nodes, 0, sizeof(_nodes));
  memset(_ents, 0, sizeof(_ents));

  _trooperSpawnCd = 45;
  _mineSpawnCd = 95;

  float hpMul = _shared.hardMode ? 1.4f : 1.0f;

  auto addNode = [&](int idx, float wx, float wy, bool turret, bool shutter,
                     float hp, int8_t reward) {
    if (idx >= MAX_NODES) return;
    _nodes[idx].active = true;
    _nodes[idx].wallX = wx;
    _nodes[idx].wallY = wy;
    _nodes[idx].isTurret = turret;
    _nodes[idx].hasShutter = shutter;
    _nodes[idx].shutterOpen = true;
    _nodes[idx].hp = hp * hpMul;
    _nodes[idx].flash = 0;
    _nodes[idx].timer = 65 + idx * 20;
    _nodes[idx].dropReward = reward;
  };

  if (room == 0) {
    addNode(0, 120, 54, false, false, 4.0f, PWR_S);
    addNode(1,  86, 38, true,  false, 3.0f, -1);
    addNode(2, 154, 38, true,  false, 3.0f, -1);
  } else if (room == 1) {
    addNode(0,  94, 54, false, false, 4.0f, PWR_M);
    addNode(1, 146, 54, false, true,  4.0f, PWR_R);
    addNode(2, 120, 36, true,  false, 3.5f, -1);
  } else if (room == 2) {
    addNode(0,  86, 54, false, false, 5.0f, -1);
    addNode(1, 120, 52, false, true,  5.0f, PWR_F);
    addNode(2, 154, 54, false, false, 5.0f, -1);
    addNode(3,  96, 36, true,  false, 3.5f, -1);
    addNode(4, 144, 36, true,  false, 3.5f, -1);
  } else if (room == 3) {
    addNode(0,  88, 56, false, true,  5.0f, PWR_B);
    addNode(1, 120, 50, false, false, 5.0f, -1);
    addNode(2, 152, 56, false, true,  5.0f, -1);
    addNode(3, 120, 36, true,  false, 4.0f, PWR_L);
  } else if (room == 4) {
    addNode(0,  82, 54, false, true,  5.0f, PWR_B);
    addNode(1, 108, 54, false, false, 5.0f, -1);
    addNode(2, 132, 54, false, false, 5.0f, -1);
    addNode(3, 158, 54, false, true,  5.0f, PWR_S);
    addNode(4,  94, 36, true,  false, 4.0f, -1);
    addNode(5, 146, 36, true,  false, 4.0f, -1);
  } else {
    // Room 5: 关底 Boss (第2关为防御电脑核心，第4关为双生分裂幻影核心)
    _bossCoreX = (_stageNum == 4) ? 92.0f : 120.0f;
    _bossCoreVx = _shared.hardMode ? 0.80f : 0.55f;
    _bossMaxHp = (_stageNum == 4 ? 44.0f : 36.0f) * hpMul;
    _bossCoreHp = _bossMaxHp;
    _bossCoreFlash = 0;
    _bossFireTimer = 60;
    _bossDying = false;
    _bossDeathTimer = 0;
    addNode(0,  84, 42, true, false, 8.0f, PWR_S);
    addNode(1, 156, 42, true, false, 8.0f, PWR_B);
  }
}

void Stage2Base::spawnBullet(float x, float y, float z, float vx, float vy, float vz,
                             bool isEnemy, WeaponType wpn, float dmg) {
  for (int i = 0; i < MAX_ENTITIES; ++i) {
    if (!_ents[i].active) {
      auto& b = _ents[i];
      b.active = true;
      b.kind = isEnemy ? ENT_EBULLET : ENT_PBULLET;
      b.wpn = wpn;
      b.x = x;
      b.y = y;
      b.z = z;
      b.vx = vx;
      b.vy = vy;
      b.vz = vz;
      b.dmg = dmg;
      b.age = 0;
      b.flash = 0;
      return;
    }
  }
}

void Stage2Base::spawnDrop(float wallX, float z, PowerupKind kind) {
  for (int i = 0; i < MAX_ENTITIES; ++i) {
    if (!_ents[i].active) {
      auto& d = _ents[i];
      d.active = true;
      d.kind = ENT_DROP;
      // 从远墙横向坐标映射回前景走廊坐标系，让道具正好落在走廊中路区域方便拾取
      d.x = constrain(120.0f + (wallX - 120.0f) * 1.4f, 54.0f, 186.0f);
      d.y = 66.0f;
      d.z = z;
      d.vx = 0;
      d.vy = -1.2f;
      d.vz = -0.016f;
      d.dropReward = static_cast<int8_t>(kind);
      d.age = 0;
      return;
    }
  }
}

void Stage2Base::firePlayer() {
  int activeCount = 0;
  for (int i = 0; i < MAX_ENTITIES; ++i) {
    if (_ents[i].active && _ents[i].kind == ENT_PBULLET) ++activeCount;
  }
  int cap = (_shared.weapon == WPN_S) ? 14 : (_shared.weapon == WPN_M ? 8 : 5);
  if (activeCount >= cap) return;

  float startY = _pProne ? 113.0f : (103.0f + _py);
  // 子弹直接在屏幕透视线坐标中从 (px, startY, z=0) 飞向远墙准星 (aimWallX, aimWallY, z=1)
  float targetY = _aimWallY;
  float targetX = _aimWallX;
  float dz = _shared.rapid ? 0.068f : 0.052f;
  float dxPerStep = (targetX - _px) * dz;
  float dyPerStep = (targetY - startY) * dz;

  switch (_shared.weapon) {
    case WPN_N:
      spawnBullet(_px, startY, 0.0f, dxPerStep, dyPerStep, dz, false, WPN_N, 1.0f);
      _pFireCd = _shared.rapid ? 7 : 11;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_N);
      break;
    case WPN_M:
      spawnBullet(_px, startY, 0.0f, dxPerStep * 1.15f, dyPerStep * 1.15f,
                  dz * 1.15f, false, WPN_M, 1.8f);
      _pFireCd = _shared.rapid ? 4 : 7;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_M);
      break;
    case WPN_S: {
      const float xOff[5] = {-24.0f, -12.0f, 0.0f, 12.0f, 24.0f};
      const float yOff[5] = {2.0f, -2.0f, 0.0f, -2.0f, 2.0f};
      for (int k = 0; k < 5; ++k) {
        float tx = targetX + xOff[k];
        float ty = targetY + yOff[k];
        spawnBullet(_px, startY, 0.0f, (tx - _px) * dz, (ty - startY) * dz,
                    dz, false, WPN_S, 1.4f);
      }
      _pFireCd = _shared.rapid ? 8 : 13;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_S);
      break;
    }
    case WPN_L:
      spawnBullet(_px, startY, 0.0f, dxPerStep * 1.45f, dyPerStep * 1.45f,
                  dz * 1.45f, false, WPN_L, 3.0f);
      _pFireCd = _shared.rapid ? 7 : 11;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_L);
      break;
    case WPN_F:
      spawnBullet(_px, startY, 0.0f, dxPerStep * 0.9f, dyPerStep * 0.9f,
                  dz * 0.9f, false, WPN_F, 2.8f);
      _pFireCd = _shared.rapid ? 8 : 12;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_F);
      break;
  }
}

void Stage2Base::killPlayer() {
  if (_pDead || _pInvuln > 0 || _pBarrier > 0) return;
  _pDead = true;
  _pRespawn = 85;
  _shakeTimer = 10;
  spawnExplosion(static_cast<int>(_px), static_cast<int>(108 + _py), 16, true);
  _sound.playSfx(SFX_DEATH);
}

void Stage2Base::update(const InputState& in, bool& outStageClear, bool& outGameOver) {
  outStageClear = false;
  outGameOver = false;
  ++_frame;
  ++_roomTimer;
  if (_shakeTimer > 0) --_shakeTimer;

  // 粒子推进
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    if (!_parts[i].active) continue;
    _parts[i].x += _parts[i].vx;
    _parts[i].y += _parts[i].vy;
    if (_parts[i].life > 0) --_parts[i].life;
    if (_parts[i].life == 0) _parts[i].active = false;
  }

  // Boss 击破连锁爆炸与过关总结
  if (_bossDying) {
    if ((_bossDeathTimer % 8) == 0) {
      spawnExplosion(random(74, 168), random(28, 72), 14, true);
      _shakeTimer = 6;
    }
    if (_bossDeathTimer > 0) --_bossDeathTimer;
    if (_bossDeathTimer == 0) {
      _bossDying = false;
      _stageClear = true;
      _clearTimer = 220;
      _sound.playBgm(BGM_CLEAR, false);
    }
    return;
  }

  if (_stageClear) {
    if (_clearTimer > 0) --_clearTimer;
    if ((_clearTimer < 160 && (in.btnAPressed || in.joyBtnPressed)) || _clearTimer == 0) {
      outStageClear = true;
    }
    return;
  }

  // 通关单个房间后的走廊穿行动画
  if (_transitionTimer > 0) {
    --_transitionTimer;
    ++_pRunAnim;
    _px += (120.0f - _px) * 0.1f;
    if (_transitionTimer == 0) {
      uint8_t nextRoom = _room + 1;
      setupRoom(nextRoom);
      if (nextRoom == 5) {
        _sound.playBgm(BGM_BOSS, true);
      }
    }
    return;
  }

  // 1. 玩家状态更新
  if (_pDead) {
    if (_pRespawn > 0) --_pRespawn;
    if (_pRespawn == 0) {
      --_shared.lives;
      if (_shared.lives <= 0) {
        outGameOver = true;
        return;
      }
      _pDead = false;
      _pInvuln = 140;
      _pBarrier = 0;
      _py = 0;
      _pvy = 0;
      _shared.weapon = WPN_N;
      _shared.rapid = false;
    }
  } else {
    if (_pInvuln > 0) --_pInvuln;
    if (_pBarrier > 0) --_pBarrier;
    if (_pFireCd > 0) --_pFireCd;

    _pProne = (_py >= 0.0f && in.dirX == 0 && in.dirY > 0);
    if (!_pProne && in.dirX != 0) {
      _px += in.dirX * 1.9f;
      if (_px < 36.0f) _px = 36.0f;
      if (_px > 204.0f) _px = 204.0f;
      if (_py >= 0.0f) ++_pRunAnim;
    }

    if (in.jumpPressed && _py >= 0.0f) {
      _pvy = -4.25f;
      _pProne = false;
      _sound.playSfx(SFX_JUMP);
    }
    if (_py < 0.0f || _pvy < 0.0f) {
      _pvy += 0.24f;
      _py += _pvy;
      if (_py >= 0.0f) {
        _py = 0.0f;
        _pvy = 0.0f;
      }
    }

    // 远端准星位置映射（线性横扫整面远墙 70..170，确保角落炮台和节点全都能打到）
    float rawAimX = 120.0f + (_px - 120.0f) * 0.62f + in.dirX * 8.0f;
    _aimWallX = constrain(rawAimX, 70.0f, 170.0f);
    if (_pProne) {
      _aimWallY = 64.0f;
    } else if (in.dirY < 0) {
      _aimWallY = 38.0f;
    } else if (in.dirY > 0) {
      _aimWallY = 62.0f;
    } else {
      _aimWallY = 52.0f;
    }

    bool wantFire = _input.settings().autoFire || in.fireHeld || in.firePressed;
    if (wantFire && ((in.firePressed && _pFireCd <= 2) || _pFireCd == 0)) {
      firePlayer();
    }
  }

  // 2. 高压电激光扫射周期（房间 2~4 会有地面电网横扫，40帧预警后才触发，轻跳即可躲避）
  if (_room >= 2 && _room <= 4) {
    ++_laserCycle;
    uint16_t mod = _laserCycle % 220;
    if (mod >= 185 && mod < 200 && !_pDead && _py > -5.0f) {
      killPlayer();
    }
  }

  // 3. 远墙节点与炮台更新
  int aliveCoreNodes = 0;
  for (int i = 0; i < MAX_NODES; ++i) {
    auto& n = _nodes[i];
    if (!n.active) continue;
    if (n.flash > 0) --n.flash;
    if (!n.isTurret) ++aliveCoreNodes;

    if (n.hasShutter) {
      n.shutterOpen = (_roomTimer % 120) < 85;
    }
    if (n.isTurret) {
      if (n.timer > 0) --n.timer;
      if (n.timer == 0) {
        float vz = -(_shared.hardMode ? 0.018f : 0.014f);
        float steps = 0.98f / fabsf(vz);
        float startY = n.wallY;
        float endY = 108.0f;
        spawnBullet(n.wallX, startY, 0.98f,
                    (_px - n.wallX) / steps, (endY - startY) / steps, vz,
                    true, WPN_N, 1.0f);
        n.timer = _shared.hardMode ? 100 : 140;
      }
    }
  }

  // 4. 房间 5 Boss 电脑核心逻辑
  if (_room == 5) {
    if (_bossCoreFlash > 0) --_bossCoreFlash;
    _bossCoreX += _bossCoreVx;
    if (_bossCoreX < 84.0f) { _bossCoreX = 84.0f; _bossCoreVx = fabsf(_bossCoreVx); }
    if (_bossCoreX > 156.0f) { _bossCoreX = 156.0f; _bossCoreVx = -fabsf(_bossCoreVx); }

    if (_bossFireTimer > 0) --_bossFireTimer;
    if (_bossFireTimer == 0) {
      float vz = -(_shared.hardMode ? 0.020f : 0.016f);
      float steps = 0.96f / fabsf(vz);
      if (_shared.hardMode) {
        for (int k = -1; k <= 1; ++k) {
          float tx = _px + k * 28.0f;
          spawnBullet(_bossCoreX, 44.0f, 0.96f,
                      (tx - _bossCoreX) / steps, (108.0f - 44.0f) / steps, vz,
                      true, WPN_N, 1.0f);
        }
      } else {
        for (int k = -1; k <= 1; k += 2) {
          float tx = _px + k * 22.0f;
          spawnBullet(_bossCoreX, 44.0f, 0.96f,
                      (tx - _bossCoreX) / steps, (108.0f - 44.0f) / steps, vz,
                      true, WPN_N, 1.0f);
        }
      }
      _bossFireTimer = _shared.hardMode ? 65 : 88;
    }
  } else {
    // 非 Boss 房间：当所有红色核心节点被毁时，爆破激光门进入下一房间！
    if (aliveCoreNodes == 0) {
      for (int i = 0; i < MAX_NODES; ++i) _nodes[i].active = false;
      for (int i = 0; i < MAX_ENTITIES; ++i) {
        if (_ents[i].kind != ENT_DROP) _ents[i].active = false;
      }
      spawnExplosion(120, 52, 22, true);
      _shakeTimer = 10;
      _sound.playSfx(SFX_EXPLODE);
      addScore(1500);
      _transitionTimer = 42;
      return;
    }
  }

  // 5. 刷出走廊巡逻兵与滚地雷球
  if (_trooperSpawnCd > 0) --_trooperSpawnCd;
  if (_trooperSpawnCd == 0) {
    _trooperSpawnCd = _shared.hardMode ? random(85, 125) : random(120, 175);
    for (int i = 0; i < MAX_ENTITIES; ++i) {
      if (!_ents[i].active) {
        auto& e = _ents[i];
        e.active = true;
        e.kind = ENT_TROOPER;
        bool fromLeft = random(0, 2) == 0;
        e.x = fromLeft ? 48.0f : 192.0f;
        e.z = 0.72f + random(0, 15) * 0.01f;
        e.y = FLOOR_FG_Y - (FLOOR_FG_Y - FLOOR_BG_Y) * e.z;
        e.vx = fromLeft ? 0.95f : -0.95f;
        e.vy = 0;
        e.vz = 0;
        e.hp = _shared.hardMode ? 2.0f : 1.0f;
        e.timer = random(40, 75);
        e.flash = 0;
        e.dropReward = -1;
        break;
      }
    }
  }

  if (_room >= 2) {
    if (_mineSpawnCd > 0) --_mineSpawnCd;
    if (_mineSpawnCd == 0) {
      _mineSpawnCd = _shared.hardMode ? random(105, 150) : random(150, 210);
      for (int i = 0; i < MAX_ENTITIES; ++i) {
        if (!_ents[i].active) {
          auto& e = _ents[i];
          e.active = true;
          e.kind = ENT_MINE;
          e.x = (_room == 5) ? _bossCoreX : static_cast<float>(random(68, 172));
          e.z = 0.96f;
          e.y = FLOOR_BG_Y;
          e.vx = (_px - e.x) * 0.008f;
          e.vz = -(_shared.hardMode ? 0.016f : 0.012f);
          e.hp = 1.0f;
          e.flash = 0;
          break;
        }
      }
    }
  }

  // 6. 实体碰撞与移动更新
  for (int i = 0; i < MAX_ENTITIES; ++i) {
    auto& e = _ents[i];
    if (!e.active) continue;
    ++e.age;
    if (e.flash > 0) --e.flash;

    if (e.kind == ENT_TROOPER) {
      e.x += e.vx;
      if (e.x < 42.0f || e.x > 198.0f) e.vx = -e.vx;
      if (e.timer > 0) --e.timer;
      if (e.timer == 0) {
        int tsx = 0, tsy = 0; float tsc = 1.0f;
        project(e.x, e.y, e.z, tsx, tsy, tsc);
        float vz = -0.014f;
        float steps = e.z / fabsf(vz);
        spawnBullet(static_cast<float>(tsx), static_cast<float>(tsy - 8), e.z,
                    (_px - tsx) / steps, (106.0f - (tsy - 8)) / steps, vz,
                    true, WPN_N, 1.0f);
        e.timer = _shared.hardMode ? 80 : 115;
      }
    } else if (e.kind == ENT_MINE) {
      e.x += e.vx;
      e.z += e.vz;
      e.y = FLOOR_FG_Y - (FLOOR_FG_Y - FLOOR_BG_Y) * e.z;
      if (e.z <= 0.04f) {
        if (!_pDead && fabsf(e.x - _px) < 12.0f && _py > -9.0f) {
          killPlayer();
        }
        spawnExplosion(static_cast<int>(e.x), static_cast<int>(e.y - 4), 6, false);
        e.active = false;
      }
    } else if (e.kind == ENT_EBULLET) {
      e.x += e.vx;
      e.y += e.vy;
      e.z += e.vz;
      if (e.z <= 0.03f) {
        if (!_pDead && _pInvuln == 0 && _pBarrier == 0) {
          float topY = _pProne ? 111.0f : (99.0f + _py);
          float botY = 119.0f + _py;
          if (fabsf(e.x - _px) < 7.0f && e.y >= topY && e.y <= botY) {
            killPlayer();
          }
        }
        e.active = false;
      }
    } else if (e.kind == ENT_DROP) {
      e.z += e.vz;
      if (e.z < 0.05f) e.z = 0.05f;
      float floorY = FLOOR_FG_Y - (FLOOR_FG_Y - FLOOR_BG_Y) * e.z;
      e.vy += 0.14f;
      e.y += e.vy;
      if (e.y >= floorY - 5.0f) {
        e.y = floorY - 5.0f;
        e.vy = 0;
      }
      int dx = 0, dy = 0; float dsc = 1.0f;
      project(e.x, e.y, e.z, dx, dy, dsc);
      if (e.z <= 0.16f && !_pDead && fabsf(dx - _px) < 20.0f && _py > -16.0f) {
        PowerupKind pk = static_cast<PowerupKind>(e.dropReward);
        switch (pk) {
          case PWR_M: _shared.weapon = WPN_M; break;
          case PWR_S: _shared.weapon = WPN_S; break;
          case PWR_L: _shared.weapon = WPN_L; break;
          case PWR_F: _shared.weapon = WPN_F; break;
          case PWR_R: _shared.rapid = true; break;
          case PWR_B: _pBarrier = 720; break;
        }
        e.active = false;
        addScore(1000);
        _sound.playSfx(SFX_POWERUP);
      } else if (e.age > 380) {
        e.active = false;
      }
    } else if (e.kind == ENT_PBULLET) {
      e.x += e.vx;
      e.y += e.vy;
      e.z += e.vz;
      if (e.wpn == WPN_F) e.y += sinf(e.age * 0.7f) * 1.1f;

      int sx = static_cast<int>(e.x);
      int sy = static_cast<int>(e.y);

      // 1. 命中中景士兵或滚地雷球
      bool hitSomething = false;
      for (int j = 0; j < MAX_ENTITIES; ++j) {
        auto& tgt = _ents[j];
        if (!tgt.active || (tgt.kind != ENT_TROOPER && tgt.kind != ENT_MINE)) continue;
        if (fabsf(e.z - tgt.z) < 0.14f) {
          int tx = 0, ty = 0; float tsc = 1.0f;
          project(tgt.x, tgt.y, tgt.z, tx, ty, tsc);
          if (abs(sx - tx) < 12 && abs(sy - (ty - 6)) < 13) {
            tgt.hp -= e.dmg;
            tgt.flash = 4;
            if (e.wpn != WPN_L) e.active = false;
            hitSomething = true;
            if (tgt.hp <= 0) {
              tgt.active = false;
              ++_shared.kills;
              addScore(200);
              spawnExplosion(tx, ty - 5, 10, false);
              _sound.playSfx(SFX_EXPLODE);
            } else {
              _sound.playSfx(SFX_HIT);
            }
            break;
          }
        }
      }
      if (hitSomething && !e.active) continue;

      // 2. 飞抵远端墙面 (z >= 0.96)
      if (e.z >= 0.96f) {
        // 2a. 房间 5 Boss 核心命中 (第4关支持双生镜像核心任一命中)
        bool hitBoss = (_room == 5 && fabsf(sy - 44.0f) < 13.0f &&
                        (fabsf(sx - _bossCoreX) < 15.0f ||
                         (_stageNum == 4 && fabsf(sx - (240.0f - _bossCoreX)) < 15.0f)));
        if (hitBoss) {
          _bossCoreHp -= e.dmg;
          _bossCoreFlash = 4;
          e.active = false;
          if (_bossCoreHp <= 0.0f) {
            _bossCoreHp = 0.0f;
            _bossDying = true;
            _bossDeathTimer = 120;
            addScore(15000);
            _sound.playBgm(BGM_STOP);
            _sound.playSfx(SFX_BOSS_BOOM);
          } else {
            _sound.playSfx(SFX_HIT);
          }
          continue;
        }

        // 2b. 墙面节点与炮台命中
        for (int nIdx = 0; nIdx < MAX_NODES; ++nIdx) {
          auto& n = _nodes[nIdx];
          if (!n.active) continue;
          if (fabsf(sx - n.wallX) < 12.0f && fabsf(sy - n.wallY) < 12.0f) {
            if (n.hasShutter && !n.shutterOpen) {
              e.active = false;
              _sound.playSfx(SFX_HIT);
              break;
            }
            n.hp -= e.dmg;
            n.flash = 4;
            e.active = false;
            if (n.hp <= 0.0f) {
              n.active = false;
              ++_shared.kills;
              addScore(n.isTurret ? 500 : 800);
              spawnExplosion(static_cast<int>(n.wallX), static_cast<int>(n.wallY), 14, true);
              _sound.playSfx(SFX_EXPLODE);
              if (n.dropReward >= 0) {
                spawnDrop(n.wallX, 0.85f, static_cast<PowerupKind>(n.dropReward));
              }
            } else {
              _sound.playSfx(SFX_HIT);
            }
            break;
          }
        }
        e.active = false;
      }
    }
  }
}

void Stage2Base::updateLED(uint32_t frame) {
  if (_pDead) {
    _input.setLED(((frame / 4) & 1) ? 90 : 0, 0, 0);
  } else if (_pBarrier > 0) {
    uint8_t ph = (frame * 12) % 255;
    _input.setLED((ph < 85) ? 60 : 10, (ph >= 85 && ph < 170) ? 60 : 10,
                  (ph >= 170) ? 70 : 10);
  } else if (_stageClear) {
    _input.setLED(0, 80, 50);
  } else {
    _input.setLED(10, 45, 70);
  }
}

void Stage2Base::render(LGFX_Sprite& fb) {
  int sxOff = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int syOff = (_shakeTimer > 0) ? random(-2, 3) : 0;

  // 1. 纵深基地透视背景与隧道缩放效果 (第2关青蓝基地, 第4关紫金异形基地)
  bool isB2 = (_stageNum == 4);
  fb.fillScreen(isB2 ? 0x1804 : 0x0822);

  float zoom = (_transitionTimer > 0) ? (1.0f + (42 - _transitionTimer) * 0.025f) : 1.0f;
  int wx1 = static_cast<int>(VP_X - 52 * zoom) + sxOff;
  int wx2 = static_cast<int>(VP_X + 52 * zoom) + sxOff;
  int wy1 = static_cast<int>(VP_Y - 26 * zoom) + syOff;
  int wy2 = static_cast<int>(VP_Y + 24 * zoom) + syOff;

  // 远端墙壁面
  fb.fillRect(wx1, wy1, wx2 - wx1, wy2 - wy1, isB2 ? 0x3008 : 0x18E5);
  fb.drawRect(wx1, wy1, wx2 - wx1, wy2 - wy1, isB2 ? Pal::MAGENTA : Pal::STEEL_MID);

  // 透视射线（墙角与天花板/地板）
  fb.drawLine(0, 14, wx1, wy1, isB2 ? 0x480A : Pal::STEEL_DARK);
  fb.drawLine(SCREEN_W - 1, 14, wx2, wy1, isB2 ? 0x480A : Pal::STEEL_DARK);
  fb.drawLine(0, SCREEN_H - 1, wx1, wy2, isB2 ? Pal::MAGENTA : Pal::STEEL_MID);
  fb.drawLine(SCREEN_W - 1, SCREEN_H - 1, wx2, wy2, isB2 ? Pal::MAGENTA : Pal::STEEL_MID);

  // 透视地板纵向格线 + 横向深度肋条（穿门时滚动）
  for (int i = 1; i <= 3; ++i) {
    int bx = wx1 + ((wx2 - wx1) * i) / 4;
    int fx = (SCREEN_W * i) / 4;
    fb.drawLine(bx, wy2, fx, SCREEN_H - 1, isB2 ? 0x3808 : 0x1946);
  }
  uint8_t scrollPhase = (_transitionTimer > 0) ? ((42 - _transitionTimer) * 5) % 24 : 0;
  const float ribs[4] = {0.22f, 0.45f, 0.70f, 0.88f};
  for (int r = 0; r < 4; ++r) {
    float z = ribs[r] - scrollPhase * 0.01f;
    if (z < 0.08f) z += 0.85f;
    float sc = 1.0f - 0.567f * z;
    int rx1 = static_cast<int>(VP_X - 120 * sc) + sxOff;
    int rx2 = static_cast<int>(VP_X + 120 * sc) + sxOff;
    int ry1 = static_cast<int>(14 + (wy1 - 14) * z);
    int ry2 = static_cast<int>(FLOOR_FG_Y - (FLOOR_FG_Y - wy2) * z);
    fb.drawFastHLine(rx1, ry2, rx2 - rx1, isB2 ? 0x580E : 0x29A8);
    fb.drawFastVLine(rx1, ry1, ry2 - ry1, isB2 ? 0x3808 : 0x18E5);
    fb.drawFastVLine(rx2, ry1, ry2 - ry1, isB2 ? 0x3808 : 0x18E5);
  }

  // 2. 房间 2~4 高压电激光横扫预警/光束
  if (_transitionTimer == 0 && _room >= 2 && _room <= 4) {
    uint16_t mod = _laserCycle % 220;
    if (mod >= 145 && mod < 185 && ((_frame / 3) & 1)) {
      fb.drawFastHLine(24, 114, 192, Pal::ORANGE);
    } else if (mod >= 185 && mod < 200) {
      fb.fillRect(16, 111, 208, 4, Pal::ENEMY_RED);
      fb.drawFastHLine(16, 112, 208, Pal::WHITE);
    }
  }

  // 3. 远墙：激光闸门、核心节点、炮台与 Room 5 电脑 Boss
  if (_transitionTimer == 0) {
    if (_room < 5) {
      // 红色高压激光门栅栏（未爆破前闪烁）
      for (int lx = wx1 + 12; lx < wx2 - 8; lx += 16) {
        fb.drawFastVLine(lx, wy1 + 2, wy2 - wy1 - 4,
                         ((_frame / 4) & 1) ? Pal::ENEMY_RED : 0x5000);
      }
    } else {
      // Room 5 Base 1 Boss 巨型电脑核心主机
      if (!_bossDying && !_stageClear) {
        int bx = static_cast<int>(_bossCoreX) + sxOff;
        int by = 44 + syOff;
        fb.fillRect(wx1 + 8, wy1 + 6, wx2 - wx1 - 16, 26, Pal::STEEL_DARK);
        uint16_t eyeCol = (_bossCoreFlash > 0)
                              ? Pal::WHITE
                              : (((_frame / 5) & 1) ? Pal::ENEMY_RED : Pal::ORANGE);
        fb.fillRoundRect(bx - 13, by - 9, 26, 18, 4, isB2 ? Pal::MAGENTA : Pal::STEEL_HI);
        fb.fillCircle(bx, by, 7, eyeCol);
        fb.fillCircle(bx - 2, by - 2, 2, Pal::YELLOW);
        if (_stageNum == 4) {
          int bx2 = static_cast<int>(240.0f - _bossCoreX) + sxOff;
          fb.fillRoundRect(bx2 - 13, by - 9, 26, 18, 4, Pal::CYAN);
          fb.fillCircle(bx2, by, 7, eyeCol);
          fb.fillCircle(bx2 - 2, by - 2, 2, Pal::YELLOW);
        }
      } else {
        fb.fillRect(wx1 + 16, wy1 + 8, wx2 - wx1 - 32, wy2 - wy1 - 10, Pal::BLACK);
      }
    }

    for (int i = 0; i < MAX_NODES; ++i) {
      const auto& n = _nodes[i];
      if (!n.active) continue;
      int nx = static_cast<int>(n.wallX) + sxOff;
      int ny = static_cast<int>(n.wallY) + syOff;
      if (n.isTurret) {
        fb.fillCircle(nx, ny, 6, Pal::STEEL_MID);
        fb.fillCircle(nx, ny, 4, (n.flash > 0) ? Pal::WHITE : Pal::ORANGE);
        fb.fillCircle(nx, ny, 2, Pal::BLACK);
      } else {
        fb.fillRoundRect(nx - 7, ny - 6, 14, 12, 2, Pal::STEEL_MID);
        if (n.hasShutter && !n.shutterOpen) {
          fb.fillRect(nx - 5, ny - 4, 10, 8, Pal::STEEL_HI);
        } else {
          uint16_t nc = (n.flash > 0) ? Pal::WHITE
                                      : (((_frame / 4) & 1) ? Pal::ENEMY_RED : Pal::YELLOW);
          fb.fillCircle(nx, ny, 5, nc);
          fb.fillCircle(nx - 1, ny - 1, 2, Pal::WHITE);
        }
      }
    }

    // 远墙准星提示（让小屏幕瞄准指哪打哪）
    if (!_pDead) {
      int ax = static_cast<int>(_aimWallX) + sxOff;
      int ay = static_cast<int>(_aimWallY) + syOff;
      fb.drawCircle(ax, ay, 4, Pal::CYAN);
      fb.drawPixel(ax, ay, Pal::WHITE);
    }
  } else {
    // 门已炸开洞口
    fb.fillRect(wx1 + 18, wy1 + 6, wx2 - wx1 - 36, wy2 - wy1 - 6, Pal::BLACK);
  }

  // 4. 纵深实体按 z 从远到近简单绘制
  for (int i = 0; i < MAX_ENTITIES; ++i) {
    const auto& e = _ents[i];
    if (!e.active) continue;
    int sx = 0, sy = 0; float sc = 1.0f;
    if (e.kind == ENT_PBULLET || e.kind == ENT_EBULLET) {
      sc = 1.0f - 0.567f * e.z;
      sx = static_cast<int>(e.x) + sxOff;
      sy = static_cast<int>(e.y) + syOff;
    } else {
      project(e.x, e.y, e.z, sx, sy, sc);
      sx += sxOff;
      sy += syOff;
    }

    if (e.kind == ENT_TROOPER) {
      int w = max(6, static_cast<int>(10 * sc));
      int h = max(8, static_cast<int>(16 * sc));
      uint16_t col = (e.flash > 0) ? Pal::WHITE : Pal::ENEMY_GRN;
      fb.fillRect(sx - w / 2, sy - h, w, h, col);
      fb.fillRect(sx - w / 3, sy - h, (w * 2) / 3, max(2, h / 4), Pal::SKIN);
    } else if (e.kind == ENT_MINE) {
      int r = max(2, static_cast<int>(5 * sc));
      uint16_t mc = ((_frame / 2) & 1) ? Pal::CYAN : Pal::YELLOW;
      fb.fillCircle(sx, sy - r, r, (e.flash > 0) ? Pal::WHITE : mc);
      fb.drawCircle(sx, sy - r, r + 1, Pal::ENEMY_RED);
    } else if (e.kind == ENT_EBULLET) {
      int r = max(1, static_cast<int>(3 * sc));
      fb.fillCircle(sx, sy, r, ((_frame & 1) ? Pal::ORANGE : Pal::WHITE));
    } else if (e.kind == ENT_DROP) {
      PowerupKind pk = static_cast<PowerupKind>(e.dropReward);
      fb.fillRoundRect(sx - 6, sy - 5, 12, 10, 2, Pal::STEEL_HI);
      fb.fillRect(sx - 5, sy - 4, 10, 8, s2DropColor(pk));
      fb.setTextDatum(MC_DATUM);
      fb.setTextColor(Pal::BLACK);
      char txt[2] = {s2DropChar(pk), 0};
      fb.drawString(txt, sx, sy);
    } else if (e.kind == ENT_PBULLET) {
      if (e.wpn == WPN_L) {
        // 第2/4关纵深激光束：从后方沿弹道向远墙透视收缩，青色外晕 + 亮白脉冲核心
        float trailSteps = (e.vz > 0.001f) ? min(5.5f, e.z / e.vz) : 4.5f;
        int tx = static_cast<int>(e.x - e.vx * trailSteps) + sxOff;
        int ty = static_cast<int>(e.y - e.vy * trailSteps) + syOff;
        int dx = sx - tx;
        int dy = sy - ty;
        float len = sqrtf(static_cast<float>(dx * dx + dy * dy));
        int nx = (len > 1.0f) ? static_cast<int>(roundf(-dy / len)) : 1;
        int ny = (len > 1.0f) ? static_cast<int>(roundf(dx / len)) : 0;
        if (nx == 0 && ny == 0) nx = 1;
        // 近处宽 3~4px、远墙收敛到 1px
        int halfTail = (e.z < 0.45f) ? 2 : 1;
        for (int k = -halfTail; k <= halfTail; ++k) {
          fb.drawLine(tx + nx * k, ty + ny * k, sx + nx * (k / 2), sy + ny * (k / 2), Pal::CYAN);
        }
        fb.drawLine(tx, ty, sx, sy, Pal::WHITE);
        int tipR = max(1, static_cast<int>(2.5f * sc));
        fb.fillCircle(sx, sy, tipR, ((_frame & 1) ? Pal::CYAN : Pal::WHITE));
        fb.drawPixel(sx, sy, Pal::WHITE);
      } else {
        int r = max(1, static_cast<int>(3 * sc));
        uint16_t bc = Pal::WHITE;
        if (e.wpn == WPN_M) bc = Pal::ORANGE;
        else if (e.wpn == WPN_S) bc = Pal::ENEMY_RED;
        else if (e.wpn == WPN_F) bc = Pal::YELLOW;
        fb.fillCircle(sx, sy, r, bc);
      }
    }
  }

  // 5. 前景主角 (背影入走廊)
  if (!_pDead && (_pInvuln == 0 || ((_frame / 3) & 1))) {
    int px = static_cast<int>(_px) + sxOff;
    int py = static_cast<int>(120.0f + _py) + syOff;

    if (_pBarrier > 0) {
      fb.drawCircle(px, py - 10, 12, ((_frame / 3) & 1) ? Pal::CYAN : Pal::YELLOW);
    }

    if (_py < -1.0f) {
      drawPixelSprite(fb, px - 6, py - 14, HERO_SPIN_SPR, 12, 12, false, true, false);
    } else if (_pProne) {
      fb.fillRoundRect(px - 8, py - 7, 16, 7, 2, Pal::PANTS_BLUE);
      fb.fillRect(px - 4, py - 9, 8, 4, Pal::BANDANA);
    } else {
      const char* const* spr = ((_pRunAnim / 6) & 1) ? HERO_BACK1_SPR : HERO_BACK2_SPR;
      drawPixelSprite(fb, px - 7, py - 19, spr, 14, 20, false, true, false);
    }
  }

  // 6. 爆炸粒子
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    if (!_parts[i].active) continue;
    fb.fillRect(static_cast<int>(_parts[i].x), static_cast<int>(_parts[i].y),
                _parts[i].size, _parts[i].size, _parts[i].color);
  }

  // 7. 房间进度 / Boss 血条指示
  if (_room < 5) {
    fb.setTextDatum(TR_DATUM);
    fb.setTextColor(Pal::CYAN);
    char rbuf[16];
    snprintf(rbuf, sizeof(rbuf), "AREA %u/5", _room + 1);
    fb.drawString(rbuf, SCREEN_W - 4, 3);
  } else if (!_bossDying && !_stageClear) {
    fb.setTextDatum(TL_DATUM);
    fb.setTextColor(Pal::ENEMY_RED);
    fb.drawString("CORE", 160, 3);
    int barW = static_cast<int>((_bossCoreHp / _bossMaxHp) * 48.0f);
    fb.drawRect(188, 3, 50, 7, Pal::WHITE);
    if (barW > 0) fb.fillRect(189, 4, barW, 5, Pal::ENEMY_RED);
  }

  // 8. 通关总结框
  if (_stageClear && _clearTimer < 185) {
    fb.fillRect(22, 26, 196, 82, 0x0841);
    fb.drawRect(22, 26, 196, 82, Pal::CYAN);
    fb.setTextDatum(MC_DATUM);
    fb.setTextColor(Pal::YELLOW);
    fb.drawString(_stageNum == 4 ? "STAGE 4 BASE 2 CLEARED!" : "STAGE 2 BASE CLEARED!",
                  SCREEN_W / 2, 42);
    fb.setTextColor(Pal::WHITE);
    fb.setCursor(52, 58);
    fb.printf("SCORE : %07lu", static_cast<unsigned long>(_shared.score));
    fb.setCursor(52, 70);
    fb.printf("KILLS : %u", _shared.kills);
    fb.setTextColor(Pal::GRASS_HI);
    fb.drawString(_stageNum == 4 ? "PRESS [M5] -> STAGE 5!" : "PRESS [M5] -> STAGE 3!",
                  SCREEN_W / 2, 92);
  }
}
