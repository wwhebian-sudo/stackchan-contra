#include "stages5to8.h"
#include "sprites.h"
#include <cmath>
#include <cstring>

namespace {
constexpr float SC_WORLD_W = 2040.0f;
constexpr float SC_BOSS_CAM_X = 1800.0f;
constexpr float SC_GRAVITY = 0.24f;
constexpr float SC_JUMP_VEL = -4.25f;

constexpr uint8_t SE_RUNNER  = 0;
constexpr uint8_t SE_SNIPER  = 1;
constexpr uint8_t SE_TURRET  = 2;
constexpr uint8_t SE_TANK    = 3;
constexpr uint8_t SE_EGG     = 4;
constexpr uint8_t SE_CAPSULE = 5;
constexpr uint8_t SE_DROP    = 6;

uint16_t scDropCol(PowerupKind k) {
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

char scDropChr(PowerupKind k) {
  switch (k) {
    case PWR_M: return 'M';
    case PWR_S: return 'S';
    case PWR_L: return 'L';
    case PWR_F: return 'F';
    case PWR_R: return 'R';
    case PWR_B: return 'B';
    default:    return 'S';
  }
}
}  // namespace

SideCampaign::SideCampaign(JoyCInput& input, SoundFX& sound, SharedRunState& shared)
    : _input(input), _sound(sound), _shared(shared) {}

void SideCampaign::addScore(uint32_t pts) {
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

void SideCampaign::spawnExplosion(float x, float y, int count, bool big) {
  for (int i = 0; i < count; ++i) {
    for (int s = 0; s < MAX_PARTS; ++s) {
      if (!_parts[s].active) {
        auto& pt = _parts[s];
        pt.active = true;
        pt.x = x + random(-4, 5);
        pt.y = y + random(-4, 5);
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

void SideCampaign::reset(uint8_t stageNum, bool preserveLoadout) {
  _stageNum = stageNum;
  _frame = 0;
  _camX = 0;
  _shakeTimer = 0;
  _px = 28;
  _py = 60;
  _pvx = 0;
  _pvy = 0;
  _facing = 1;
  _aimX = 1;
  _aimY = 0;
  _onGround = false;
  _prone = false;
  _dead = false;
  _invuln = 120;
  _barrier = 0;
  _respawn = 0;
  _fireCd = 0;
  _dropCd = 0;
  _ambientCd = 100;

  _bossActive = false;
  _bossDying = false;
  _stageClear = false;
  _endingActive = false;
  _clearTimer = 0;
  _endingTimer = 0;
  _bossDeathTimer = 0;
  _bossFlash = 0;
  _bossFireCd = 55;

  float hpMul = _shared.hardMode ? 1.45f : 1.0f;
  if (_stageNum == 5) {
    _bossX = 1920; _bossY = 34; _bossVx = 0.75f; _bossMaxHp = 44.0f * hpMul;
  } else if (_stageNum == 6) {
    _bossX = 1985; _bossY = 108; _bossVx = -0.65f; _bossMaxHp = 48.0f * hpMul;
  } else if (_stageNum == 7) {
    _bossX = 1995; _bossY = 82; _bossVx = 0.0f; _bossMaxHp = 52.0f * hpMul;
  } else {
    _bossX = 1990; _bossY = 64; _bossVx = 0.0f; _bossMaxHp = 58.0f * hpMul;
  }
  _bossHp = _bossMaxHp;

  if (!preserveLoadout) {
    _shared.weapon = WPN_N;
    _shared.rapid = false;
  }

  memset(_bullets, 0, sizeof(_bullets));
  memset(_enemies, 0, sizeof(_enemies));
  memset(_parts, 0, sizeof(_parts));
  _numPlats = 0;
  _numHazards = 0;

  auto addPlat = [&](int16_t x1, int16_t x2, int16_t y, bool moving = false,
                     int16_t minX = 0, int16_t maxX = 0, int8_t vx = 0) {
    if (_numPlats >= MAX_PLATS) return;
    _plats[_numPlats++] = {x1, x2, y, moving, minX, maxX, vx};
  };

  auto addHazard = [&](int16_t x, int16_t y, uint8_t ph) {
    if (_numHazards >= MAX_HAZARDS) return;
    _hazards[_numHazards++] = {true, x, y, ph};
  };

  // 构建 5~8 关差异化地形
  if (_stageNum == 5) {
    // 雪原: 开阔冰原地面 + 雪松平台 + 浅沟跳跃
    addPlat(0, 520, 108);
    addPlat(120, 240, 82);
    addPlat(320, 440, 80);
    addPlat(560, 1080, 108);
    addPlat(640, 780, 82);
    addPlat(860, 1000, 62);
    addPlat(1120, 1620, 108);
    addPlat(1200, 1340, 82);
    addPlat(1420, 1560, 82);
    addPlat(1660, 2040, 108);
    addPlat(1830, 1910, 82);
  } else if (_stageNum == 6) {
    // 能源区: 高低工业平台 + 喷火管道陷阱
    addPlat(0, 480, 108);
    addPlat(110, 260, 80);
    addPlat(320, 450, 58);
    addPlat(515, 1020, 108);
    addPlat(560, 700, 80);
    addPlat(760, 920, 80);
    addPlat(1060, 1580, 108);
    addPlat(1140, 1290, 80);
    addPlat(1340, 1500, 58);
    addPlat(1620, 2040, 108);
    addPlat(1820, 1900, 82);
    addHazard(220, 108, 0);
    addHazard(410, 108, 45);
    addHazard(680, 108, 20);
    addHazard(910, 108, 70);
    addHazard(1220, 108, 10);
    addHazard(1440, 108, 55);
    addHazard(1710, 108, 30);
  } else if (_stageNum == 7) {
    // 飞机库: 大跨度深渊 + 移动矿车平台
    addPlat(0, 460, 108);
    addPlat(140, 280, 82);
    addPlat(480, 540, 88, true, 470, 650, 1);  // 移动矿车 1
    addPlat(670, 1060, 108);
    addPlat(740, 920, 80);
    addPlat(1080, 1140, 88, true, 1070, 1260, 1);  // 移动矿车 2
    addPlat(1280, 1660, 108);
    addPlat(1350, 1520, 80);
    addPlat(1690, 2040, 108);
    addPlat(1830, 1910, 82);
  } else {
    // 第8关 异形巢穴: 有机血肉平台 + 高低起伏通道
    addPlat(0, 440, 108);
    addPlat(130, 260, 82);
    addPlat(475, 960, 108);
    addPlat(540, 690, 82);
    addPlat(760, 900, 60);
    addPlat(995, 1480, 108);
    addPlat(1060, 1220, 82);
    addPlat(1280, 1420, 82);
    addPlat(1515, 2040, 108);
    addPlat(1600, 1740, 82);
    addPlat(1820, 1900, 82);
  }

  // 布置对应关卡敌军与武器飞囊
  int eIdx = 0;
  auto addE = [&](uint8_t k, float x, float y, PowerupKind rw = PWR_S) {
    if (eIdx >= MAX_ENEMIES) return;
    auto& e = _enemies[eIdx++];
    e.active = true;
    e.kind = k;
    e.x = x;
    e.y = y;
    e.dir = -1;
    e.vx = (k == SE_CAPSULE) ? 1.2f : (k == SE_TANK ? -0.45f : (k == SE_RUNNER ? -1.1f : 0));
    e.vy = 0;
    e.hp = (k == SE_TANK) ? (8.0f * hpMul)
           : (k == SE_TURRET || k == SE_EGG ? (4.5f * hpMul) : 1.5f);
    e.timer = 45 + (eIdx % 4) * 18;
    e.flash = 0;
    e.onGround = true;
    e.reward = rw;
  };

  addE(SE_CAPSULE, 160, 30, PWR_S);
  addE(SE_CAPSULE, 560, 28, PWR_M);
  addE(SE_CAPSULE, 980, 30, PWR_F);
  addE(SE_CAPSULE, 1380, 28, PWR_L);
  addE(SE_CAPSULE, 1720, 30, PWR_B);

  if (_stageNum == 5) {
    addE(SE_TANK, 380, 108);
    addE(SE_SNIPER, 190, 82);
    addE(SE_TANK, 860, 108);
    addE(SE_TURRET, 720, 82);
    addE(SE_SNIPER, 940, 62);
    addE(SE_TANK, 1440, 108);
    addE(SE_TURRET, 1510, 82);
    addE(SE_SNIPER, 1740, 108);
  } else if (_stageNum == 6) {
    addE(SE_SNIPER, 200, 80);
    addE(SE_TURRET, 390, 58);
    addE(SE_SNIPER, 640, 80);
    addE(SE_TURRET, 840, 80);
    addE(SE_TANK, 1200, 108);
    addE(SE_SNIPER, 1420, 58);
    addE(SE_TURRET, 1680, 108);
  } else if (_stageNum == 7) {
    addE(SE_TURRET, 230, 82);
    addE(SE_TANK, 410, 108);
    addE(SE_SNIPER, 820, 80);
    addE(SE_TANK, 990, 108);
    addE(SE_TURRET, 1430, 80);
    addE(SE_SNIPER, 1600, 108);
    addE(SE_TANK, 1780, 108);
  } else {
    addE(SE_EGG, 240, 108);
    addE(SE_SNIPER, 190, 82);
    addE(SE_EGG, 620, 82);
    addE(SE_TURRET, 830, 60);
    addE(SE_EGG, 1140, 82);
    addE(SE_EGG, 1360, 108);
    addE(SE_TURRET, 1660, 82);
    addE(SE_EGG, 1760, 108);
  }
}

float SideCampaign::queryPlatY(float x, float prevY, float newY, bool allowOneway,
                               bool& outMoving, int8_t& outVx) const {
  float bestY = 9999.0f;
  outMoving = false;
  outVx = 0;
  for (int i = 0; i < _numPlats; ++i) {
    const auto& p = _plats[i];
    if (x + 4.0f < p.x1 || x - 4.0f > p.x2) continue;
    bool isOne = (p.y < 105);
    if (isOne && !allowOneway) continue;
    float py = static_cast<float>(p.y);
    float tol = isOne ? 2.5f : 5.5f;
    if (prevY <= py + tol && newY >= py && py < bestY) {
      bestY = py;
      outMoving = p.moving;
      outVx = p.vx;
    }
  }
  return bestY;
}

void SideCampaign::spawnBullet(float x, float y, float vx, float vy, float grav,
                               bool isEnemy, WeaponType wpn, float dmg) {
  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (!_bullets[i].active) {
      auto& b = _bullets[i];
      b.active = true;
      b.isEnemy = isEnemy;
      b.wpn = wpn;
      b.x = x;
      b.y = y;
      b.vx = vx;
      b.vy = vy;
      b.grav = grav;
      b.dmg = dmg;
      b.age = 0;
      return;
    }
  }
}

void SideCampaign::firePlayer() {
  int activeCount = 0;
  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (_bullets[i].active && !_bullets[i].isEnemy) ++activeCount;
  }
  int cap = (_shared.weapon == WPN_S) ? 14 : (_shared.weapon == WPN_M ? 8 : 5);
  if (activeCount >= cap) return;

  float mx = _prone ? (_px + _facing * 10.0f) : (_px + _aimX * 8.0f);
  float my = _prone ? (_py - 4.0f) : (_py - 13.0f + _aimY * 8.0f);
  float len = sqrtf(static_cast<float>(_aimX * _aimX + _aimY * _aimY));
  if (len < 0.1f) len = 1.0f;
  float ux = _aimX / len;
  float uy = _aimY / len;
  float rm = _shared.rapid ? 1.28f : 1.0f;

  switch (_shared.weapon) {
    case WPN_N:
      spawnBullet(mx, my, ux * 4.2f * rm, uy * 4.2f * rm, 0, false, WPN_N, 1.0f);
      _fireCd = _shared.rapid ? 7 : 11;
      break;
    case WPN_M:
      spawnBullet(mx, my, ux * 5.0f * rm, uy * 5.0f * rm, 0, false, WPN_M, 1.8f);
      _fireCd = _shared.rapid ? 4 : 7;
      break;
    case WPN_S: {
      float ba = atan2f(uy, ux);
      const float off[5] = {-0.38f, -0.19f, 0.0f, 0.19f, 0.38f};
      for (int k = 0; k < 5; ++k) {
        float a = ba + off[k];
        spawnBullet(mx, my, cosf(a) * 4.3f * rm, sinf(a) * 4.3f * rm, 0, false, WPN_S, 1.4f);
      }
      _fireCd = _shared.rapid ? 8 : 13;
      break;
    }
    case WPN_L:
      spawnBullet(mx, my, ux * 6.8f * rm, uy * 6.8f * rm, 0, false, WPN_L, 3.0f);
      _fireCd = _shared.rapid ? 7 : 11;
      break;
    case WPN_F:
      spawnBullet(mx, my, ux * 3.5f * rm, uy * 3.5f * rm, 0, false, WPN_F, 2.8f);
      _fireCd = _shared.rapid ? 8 : 12;
      break;
  }
  if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_N);
}

void SideCampaign::killPlayer() {
  if (_dead || _invuln > 0 || _barrier > 0) return;
  _dead = true;
  _respawn = 80;
  _shakeTimer = 10;
  spawnExplosion(_px, _py - 10.0f, 16, true);
  _sound.playSfx(SFX_DEATH);
}

void SideCampaign::update(const InputState& in, bool& outStageClear, bool& outGameOver) {
  outStageClear = false;
  outGameOver = false;
  ++_frame;
  if (_shakeTimer > 0) --_shakeTimer;

  for (int i = 0; i < MAX_PARTS; ++i) {
    if (!_parts[i].active) continue;
    _parts[i].x += _parts[i].vx;
    _parts[i].y += _parts[i].vy;
    if (_parts[i].life > 0) --_parts[i].life;
    if (_parts[i].life == 0) _parts[i].active = false;
  }

  // 全 8 关最终大结局：直升机逃离 + 岛屿连环爆破
  if (_endingActive) {
    if (_endingTimer > 0) --_endingTimer;
    if ((_endingTimer % 12) == 0) {
      spawnExplosion(_camX + random(30, 140), random(80, 122), 10, true);
      _shakeTimer = 3;
    }
    if ((_endingTimer < 220 && (in.btnAPressed || in.joyBtnPressed)) || _endingTimer == 0) {
      outStageClear = true;
    }
    return;
  }

  if (_bossDying) {
    if ((_bossDeathTimer % 8) == 0) {
      spawnExplosion(_bossX + random(-18, 19), _bossY + random(-18, 19), 14, true);
      _shakeTimer = 6;
    }
    if (_bossDeathTimer > 0) --_bossDeathTimer;
    if (_bossDeathTimer == 0) {
      _bossDying = false;
      if (_stageNum == 8) {
        _endingActive = true;
        _endingTimer = 340;
        _sound.playBgm(BGM_ENDING, false);
      } else {
        _stageClear = true;
        _clearTimer = 220;
        _sound.playBgm(BGM_CLEAR, false);
      }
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

  // 移动平台更新 (第7关矿车)
  for (int i = 0; i < _numPlats; ++i) {
    auto& p = _plats[i];
    if (!p.moving) continue;
    p.x1 += p.vx;
    p.x2 += p.vx;
    if (p.x1 <= p.minX) p.vx = 1;
    if (p.x2 >= p.maxX) p.vx = -1;
  }

  // 1. 玩家更新
  if (_dead) {
    if (_respawn > 0) --_respawn;
    if (_respawn == 0) {
      --_shared.lives;
      if (_shared.lives <= 0) {
        outGameOver = true;
        return;
      }
      _dead = false;
      _invuln = 140;
      _barrier = 0;
      _shared.weapon = WPN_N;
      _shared.rapid = false;
      float sx = _camX + 42.0f;
      if (_stageNum == 7 && sx >= 460 && sx <= 670) sx = 440;
      if (_stageNum == 7 && sx >= 1060 && sx <= 1280) sx = 1040;
      _px = sx;
      _py = 26;
      _pvx = 0;
      _pvy = 0;
    }
  } else {
    if (_invuln > 0) --_invuln;
    if (_barrier > 0) --_barrier;
    if (_fireCd > 0) --_fireCd;
    if (_dropCd > 0) --_dropCd;

    if (in.dirX != 0) _facing = in.dirX;
    _prone = (_onGround && in.dirX == 0 && in.dirY > 0);
    if (_prone) {
      _aimX = _facing;
      _aimY = 0;
    } else if (in.dirX == 0 && in.dirY < 0) {
      _aimX = 0;
      _aimY = -1;
    } else if (in.dirX == 0 && in.dirY > 0 && !_onGround) {
      _aimX = 0;
      _aimY = 1;
    } else if (in.dirX != 0 && in.dirY != 0) {
      _aimX = in.dirX;
      _aimY = in.dirY;
    } else {
      _aimX = _facing;
      _aimY = 0;
    }

    _pvx = _prone ? 0.0f : (in.dirX * 1.7f);
    if (_pvx != 0 && _onGround) ++_runAnim;

    if (in.jumpPressed && _onGround) {
      if (in.dirY > 0 && _py < 105.0f) {
        _dropCd = 14;
        _onGround = false;
        _py += 2.0f;
        _pvy = 1.0f;
      } else {
        _pvy = SC_JUMP_VEL;
        _onGround = false;
        _prone = false;
        _sound.playSfx(SFX_JUMP);
      }
    }

    float prevY = _py;
    _pvy += SC_GRAVITY;
    if (_pvy > 4.5f) _pvy = 4.5f;
    _px += _pvx;
    _py += _pvy;

    float minX = _camX + 6.0f;
    float maxX = _bossActive ? (_camX + SCREEN_W - 46.0f) : (SC_WORLD_W - 16.0f);
    if (_px < minX) _px = minX;
    if (_px > maxX) _px = maxX;

    bool allowOne = (_pvy >= 0.0f && _dropCd == 0);
    bool onMov = false;
    int8_t movVx = 0;
    float gy = queryPlatY(_px, prevY, _py, allowOne, onMov, movVx);
    if (gy < 9000.0f && _pvy >= 0.0f) {
      _py = gy;
      _pvy = 0;
      _onGround = true;
      if (onMov) _px += movVx;
    } else {
      _onGround = false;
    }

    if (_py > SCREEN_H + 10.0f) {
      _invuln = 0;
      _barrier = 0;
      killPlayer();
    } else {
      if (!_bossActive) {
        float tc = _px - SCREEN_W * 0.40f;
        if (tc > _camX) _camX = tc;
        if (_camX >= SC_BOSS_CAM_X) {
          _camX = SC_BOSS_CAM_X;
          _bossActive = true;
          _sound.playBgm(BGM_BOSS, true);
        }
      }

      bool wantFire = _input.settings().autoFire || in.fireHeld || in.firePressed;
      if (wantFire && ((in.firePressed && _fireCd <= 2) || _fireCd == 0)) {
        firePlayer();
      }
    }
  }

  // 2. 第6关能源喷火管陷阱判定
  if (_stageNum == 6 && !_dead) {
    for (int i = 0; i < _numHazards; ++i) {
      uint16_t mod = (_frame + _hazards[i].phaseOffset) % 150;
      if (mod >= 45 && mod < 85) {
        if (fabsf(_px - _hazards[i].x) < 7.0f && _py > _hazards[i].y - 32.0f) {
          killPlayer();
        }
      }
    }
  }

  // 3. 定时刷出杂兵/异形蜘蛛
  if (!_bossActive) {
    if (_ambientCd > 0) --_ambientCd;
    if (_ambientCd == 0) {
      _ambientCd = _shared.hardMode ? random(90, 140) : random(135, 195);
      bool dummyM = false; int8_t dummyV = 0;
      float sx = _camX + SCREEN_W + 8.0f;
      float gy = queryPlatY(sx, 60, 120, true, dummyM, dummyV);
      if (gy < 9000.0f) {
        for (int i = 0; i < MAX_ENEMIES; ++i) {
          if (!_enemies[i].active) {
            auto& e = _enemies[i];
            e.active = true;
            e.kind = SE_RUNNER;
            e.x = sx;
            e.y = gy;
            e.vx = (_stageNum == 8) ? -1.45f : -1.15f;
            e.vy = 0;
            e.dir = -1;
            e.hp = 1.0f;
            e.onGround = true;
            e.flash = 0;
            break;
          }
        }
      }
    }
  }

  // 4. 敌人与道具更新
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    auto& e = _enemies[i];
    if (!e.active) continue;
    if (e.flash > 0) --e.flash;

    if (e.kind == SE_CAPSULE) {
      if (e.x <= _camX + SCREEN_W + 12 && e.x >= _camX - 18) {
        e.x += e.vx;
        e.y += sinf(_frame * 0.14f) * 0.35f;
        if (e.x > _camX + SCREEN_W + 20) e.active = false;
      } else if (e.x < _camX - 24) {
        e.active = false;
      }
      continue;
    }
    if (e.kind == SE_DROP) {
      float py = e.y;
      e.vy += 0.11f;
      if (e.vy > 2.2f) e.vy = 2.2f;
      e.y += e.vy;
      bool dm = false; int8_t dv = 0;
      float gy = queryPlatY(e.x, py, e.y + 5.0f, true, dm, dv);
      if (gy < 9000.0f && e.vy >= 0) { e.y = gy - 5.0f; e.vy = 0; }
      if (!_dead && fabsf(_px - e.x) < 13.0f && fabsf((_py - 10.0f) - e.y) < 13.0f) {
        switch (e.reward) {
          case PWR_M: _shared.weapon = WPN_M; break;
          case PWR_S: _shared.weapon = WPN_S; break;
          case PWR_L: _shared.weapon = WPN_L; break;
          case PWR_F: _shared.weapon = WPN_F; break;
          case PWR_R: _shared.rapid = true; break;
          case PWR_B: _barrier = 720; break;
        }
        e.active = false;
        addScore(1000);
        _sound.playSfx(SFX_POWERUP);
      } else if (e.x < _camX - 20 || e.y > SCREEN_H + 14) {
        e.active = false;
      }
      continue;
    }

    if (e.x < _camX - 28 || e.y > SCREEN_H + 18) { e.active = false; continue; }
    if (e.x > _camX + SCREEN_W + 20) continue;

    if (e.kind == SE_RUNNER || e.kind == SE_TANK) {
      float py = e.y;
      e.vy += SC_GRAVITY;
      if (e.vy > 4.2f) e.vy = 4.2f;
      if (e.kind == SE_RUNNER && e.onGround) {
        bool dm = false; int8_t dv = 0;
        if (queryPlatY(e.x + e.dir * 8.0f, e.y - 2, e.y + 6, true, dm, dv) > 9000.0f) {
          e.vy = (_stageNum == 8) ? -3.6f : -3.2f;
          e.onGround = false;
        }
      }
      e.x += e.vx;
      e.y += e.vy;
      bool dm = false; int8_t dv = 0;
      float gy = queryPlatY(e.x, py, e.y, true, dm, dv);
      if (gy < 9000.0f && e.vy >= 0) { e.y = gy; e.vy = 0; e.onGround = true; }
      else { e.onGround = false; }

      if (e.kind == SE_TANK) {
        if (e.timer > 0) --e.timer;
        if (e.timer == 0) {
          spawnBullet(e.x - 10, e.y - 10, -1.7f, -0.8f, 0.03f, true, WPN_N, 1.0f);
          e.timer = _shared.hardMode ? 65 : 95;
        }
      }
    } else if (e.kind == SE_EGG) {
      if (e.timer > 0) --e.timer;
      if (e.timer == 0) {
        // 孵化一只高速跳蜘蛛
        for (int k = 0; k < MAX_ENEMIES; ++k) {
          if (!_enemies[k].active) {
            auto& sp = _enemies[k];
            sp.active = true;
            sp.kind = SE_RUNNER;
            sp.x = e.x;
            sp.y = e.y;
            sp.vx = (_px < e.x) ? -1.45f : 1.45f;
            sp.vy = -2.4f;
            sp.dir = (_px < e.x) ? -1 : 1;
            sp.hp = 1.0f;
            sp.onGround = false;
            sp.flash = 0;
            break;
          }
        }
        e.timer = _shared.hardMode ? 95 : 135;
      }
    } else {  // SNIPER / TURRET
      if (e.timer > 0) --e.timer;
      if (e.timer == 0) {
        float dx = _px - e.x;
        float dy = (_py - 10.0f) - (e.y - 8.0f);
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 1.0f) {
          float spd = _shared.hardMode ? 1.9f : 1.5f;
          spawnBullet(e.x, e.y - 8.0f, dx / len * spd, dy / len * spd, 0, true, WPN_N, 1.0f);
        }
        e.timer = _shared.hardMode ? 75 : 110;
      }
    }

    if (!_dead && fabsf(_px - e.x) < 10.0f && fabsf((_py - 9) - (e.y - 9)) < 11.0f) {
      if (_barrier > 0) {
        e.active = false;
        ++_shared.kills;
        addScore(200);
        spawnExplosion(e.x, e.y - 8, 10, false);
        _sound.playSfx(SFX_EXPLODE);
      } else {
        killPlayer();
      }
    }
  }

  // 5. 各关独立 Boss AI
  if (_bossActive && !_bossDying) {
    if (_bossFlash > 0) --_bossFlash;
    if (_stageNum == 5) {
      // 雪原 UFO 母舰左右盘旋
      _bossX += _bossVx;
      if (_bossX < _camX + 46.0f) { _bossX = _camX + 46.0f; _bossVx = fabsf(_bossVx); }
      if (_bossX > _camX + SCREEN_W - 46.0f) { _bossX = _camX + SCREEN_W - 46.0f; _bossVx = -fabsf(_bossVx); }
      if (_bossFireCd > 0) --_bossFireCd;
      if (_bossFireCd == 0) {
        spawnBullet(_bossX, _bossY + 10, -0.7f, 1.5f, 0, true, WPN_N, 1.0f);
        spawnBullet(_bossX, _bossY + 10, 0.0f, 1.7f, 0, true, WPN_N, 1.0f);
        spawnBullet(_bossX, _bossY + 10, 0.7f, 1.5f, 0, true, WPN_N, 1.0f);
        _bossFireCd = _shared.hardMode ? 48 : 70;
      }
    } else if (_stageNum == 6) {
      // 能源区重装机械巨人来回踏步并抛射能量环
      _bossX += _bossVx;
      if (_bossX < _camX + 120.0f) _bossVx = fabsf(_bossVx);
      if (_bossX > _camX + SCREEN_W - 22.0f) _bossVx = -fabsf(_bossVx);
      if (_bossFireCd > 0) --_bossFireCd;
      if (_bossFireCd == 0) {
        float dx = _px - _bossX, dy = (_py - 12.0f) - (_bossY - 22.0f);
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 1) {
          spawnBullet(_bossX - 10, _bossY - 22, dx / len * 1.8f, dy / len * 1.8f, 0, true, WPN_N, 1.0f);
          spawnBullet(_bossX - 10, _bossY - 14, -1.6f, 0, 0, true, WPN_N, 1.0f);
        }
        _bossFireCd = _shared.hardMode ? 52 : 76;
      }
    } else if (_stageNum == 7) {
      // 飞机库双联重炮墙
      if (_bossFireCd > 0) --_bossFireCd;
      if (_bossFireCd == 0) {
        spawnBullet(_bossX - 10, 58, -1.6f, -1.4f, 0.05f, true, WPN_N, 1.0f);
        spawnBullet(_bossX - 10, 86, -1.9f, -0.2f, 0, true, WPN_N, 1.0f);
        _bossFireCd = _shared.hardMode ? 45 : 65;
      }
    } else {
      // 第8关 异形最终心脏：脉冲弹幕 + 召唤蜘蛛卵
      if (_bossFireCd > 0) --_bossFireCd;
      if (_bossFireCd == 0) {
        for (int k = -1; k <= 1; ++k) {
          float ang = 3.14159f + k * 0.35f;
          spawnBullet(_bossX - 10, _bossY, cosf(ang) * 1.6f, sinf(ang) * 1.6f, 0, true, WPN_N, 1.0f);
        }
        _bossFireCd = _shared.hardMode ? 52 : 74;
      }
    }
  }

  // 6. 子弹更新与命中
  for (int i = 0; i < MAX_BULLETS; ++i) {
    auto& b = _bullets[i];
    if (!b.active) continue;
    ++b.age;
    b.vy += b.grav;
    b.x += b.vx;
    b.y += b.vy;
    if (!b.isEnemy && b.wpn == WPN_F) b.y += sinf(b.age * 0.65f) * 1.3f;

    if (b.x < _camX - 12 || b.x > _camX + SCREEN_W + 12 || b.y < -10 || b.y > SCREEN_H + 10) {
      b.active = false;
      continue;
    }
    if (b.isEnemy) {
      if (b.grav > 0 && b.y >= 108.0f) { b.active = false; continue; }
      if (!_dead && _invuln == 0 && _barrier == 0) {
        float topY = _py - (_prone ? 8.0f : 18.0f);
        if (fabsf(b.x - _px) < 5.0f && b.y >= topY && b.y <= _py - 1.0f) {
          b.active = false;
          killPlayer();
        }
      }
      continue;
    }

    // 玩家子弹命中敌军/飞囊
    for (int eIdx = 0; eIdx < MAX_ENEMIES; ++eIdx) {
      auto& e = _enemies[eIdx];
      if (!e.active || e.kind == SE_DROP) continue;
      float ey = (e.kind == SE_CAPSULE || e.kind == SE_TURRET) ? e.y : (e.y - 9.0f);
      if (fabsf(b.x - e.x) < 11.0f && fabsf(b.y - ey) < 11.0f) {
        if (e.kind == SE_CAPSULE) {
          e.kind = SE_DROP;
          e.vx = 0;
          e.vy = -1.6f;
          if (b.wpn != WPN_L) b.active = false;
          spawnExplosion(e.x, ey, 8, false);
          _sound.playSfx(SFX_EXPLODE);
          addScore(300);
          break;
        }
        e.hp -= b.dmg;
        e.flash = 4;
        if (b.wpn != WPN_L) b.active = false;
        if (e.hp <= 0) {
          e.active = false;
          ++_shared.kills;
          addScore(e.kind == SE_TANK ? 800 : 300);
          spawnExplosion(e.x, ey, 11, e.kind >= SE_TURRET);
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        break;
      }
    }
    if (!b.active) continue;

    // 玩家子弹命中 Boss
    if (_bossActive && !_bossDying) {
      float byCenter = (_stageNum == 6) ? (_bossY - 18.0f) : _bossY;
      if (fabsf(b.x - _bossX) < 18.0f && fabsf(b.y - byCenter) < 20.0f) {
        _bossHp -= b.dmg;
        _bossFlash = 4;
        b.active = false;
        if (_bossHp <= 0.0f) {
          _bossHp = 0.0f;
          _bossDying = true;
          _bossDeathTimer = 120;
          addScore(_stageNum == 8 ? 30000 : 12000);
          for (int k = 0; k < MAX_BULLETS; ++k) {
            if (_bullets[k].isEnemy) _bullets[k].active = false;
          }
          _sound.playBgm(BGM_STOP);
          _sound.playSfx(SFX_BOSS_BOOM);
        } else {
          _sound.playSfx(SFX_HIT);
        }
      }
    }
  }
}

void SideCampaign::updateLED(uint32_t frame) {
  if (_dead) {
    _input.setLED(((frame / 4) & 1) ? 90 : 0, 0, 0);
  } else if (_barrier > 0 || _endingActive) {
    uint8_t ph = (frame * 12) % 255;
    _input.setLED((ph < 85) ? 60 : 10, (ph >= 85 && ph < 170) ? 60 : 10,
                  (ph >= 170) ? 70 : 10);
  } else if (_stageNum == 5) {
    _input.setLED(20, 60, 80);
  } else if (_stageNum == 6) {
    _input.setLED(80, 35, 0);
  } else if (_stageNum == 7) {
    _input.setLED(45, 55, 65);
  } else {
    _input.setLED(80, 0, 45);
  }
}

void SideCampaign::render(LGFX_Sprite& fb) {
  int sxOff = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int syOff = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int cx = static_cast<int>(_camX) + sxOff;

  // 1. 分关主题背景
  if (_endingActive) {
    // 结局海面与远方爆炸的红隼岛
    fb.fillScreen(0x0015);
    fb.fillRect(0, 96, SCREEN_W, 39, Pal::WATER_DEEP);
    fb.fillRect(0, 96, SCREEN_W, 2, Pal::WATER_TOP);
    // 远方岛屿轮廓
    fb.fillTriangle(40, 96, 95, 58, 150, 96, Pal::DIRT_DARK);
    // 飞离的救援直升机
    int hx = 140 + static_cast<int>((340 - _endingTimer) * 0.25f);
    int hy = 34 + static_cast<int>(sinf(_frame * 0.12f) * 3.0f);
    fb.fillRoundRect(hx, hy, 28, 12, 4, Pal::GRASS_HI);
    fb.fillRect(hx - 14, hy + 4, 16, 3, Pal::STEEL_HI);
    int rotLen = ((_frame / 2) & 1) ? 22 : 8;
    fb.drawFastHLine(hx + 14 - rotLen, hy - 3, rotLen * 2, Pal::WHITE);
    for (int i = 0; i < MAX_PARTS; ++i) {
      if (!_parts[i].active) continue;
      fb.fillRect(static_cast<int>(_parts[i].x) - cx, static_cast<int>(_parts[i].y),
                  _parts[i].size, _parts[i].size, _parts[i].color);
    }
    fb.setTextDatum(MC_DATUM);
    fb.setTextColor(Pal::YELLOW);
    fb.drawString("CONGRATULATIONS!", SCREEN_W / 2, 16);
    fb.setTextColor(Pal::WHITE);
    fb.drawString("ALL 8 STAGES CLEARED!", SCREEN_W / 2, 28);
    fb.setCursor(54, 108);
    fb.printf("FINAL SCORE: %07lu", static_cast<unsigned long>(_shared.score));
    if (_endingTimer < 260) {
      fb.setTextColor(Pal::CYAN);
      fb.drawString("PRESS [M5] FOR TITLE", SCREEN_W / 2, 125);
    }
    return;
  }

  uint16_t skyCol = (_stageNum == 5) ? 0x0850
                  : (_stageNum == 6) ? 0x1000
                  : (_stageNum == 7) ? 0x0842
                                     : 0x2003;
  fb.fillScreen(skyCol);

  // 背景装饰
  if (_stageNum == 5) {
    // 飘雪粒子
    for (int s = 0; s < 18; ++s) {
      int fx = (s * 37 + _frame * 2) % SCREEN_W;
      int fy = (s * 23 + _frame * 2) % SCREEN_H;
      fb.drawPixel(fx, fy, Pal::WHITE);
    }
  } else if (_stageNum == 6) {
    // 工业管道轮廓
    int px = (cx / 3) % 48;
    for (int x = -px; x < SCREEN_W; x += 48) {
      fb.fillRect(x, 14, 6, 94, 0x2080);
    }
  } else if (_stageNum == 7) {
    int gx = (cx / 2) % 56;
    for (int x = -gx; x < SCREEN_W; x += 56) {
      fb.drawFastVLine(x, 14, 94, Pal::STEEL_DARK);
      fb.drawFastHLine(0, 26, SCREEN_W, Pal::STEEL_DARK);
    }
  } else {
    int bx = (cx / 2) % 40;
    for (int x = -bx; x < SCREEN_W; x += 40) {
      fb.fillCircle(x + 20, 18, 12, 0x4006);
    }
  }

  // 2. 平台绘制
  uint16_t topCol = (_stageNum == 5) ? Pal::WHITE
                  : (_stageNum == 6) ? Pal::ORANGE
                  : (_stageNum == 7) ? Pal::STEEL_HI
                                     : Pal::MAGENTA;
  uint16_t bodyCol = (_stageNum == 5) ? 0x5418
                   : (_stageNum == 6) ? Pal::STEEL_DARK
                   : (_stageNum == 7) ? Pal::STEEL_MID
                                      : 0x4805;

  for (int i = 0; i < _numPlats; ++i) {
    const auto& p = _plats[i];
    int sx1 = p.x1 - cx;
    int sx2 = p.x2 - cx;
    if (sx2 < 0 || sx1 >= SCREEN_W) continue;
    int dx = max(0, sx1);
    int dw = min(SCREEN_W, sx2) - dx;
    int py = p.y + syOff;
    if (p.y >= 105) {
      fb.fillRect(dx, py, dw, 4, topCol);
      fb.fillRect(dx, py + 4, dw, SCREEN_H - py - 4, bodyCol);
    } else {
      fb.fillRect(dx, py, dw, 4, p.moving ? Pal::YELLOW : topCol);
      fb.fillRect(dx, py + 4, dw, 3, bodyCol);
    }
  }

  // 3. 第6关能源喷火陷阱
  if (_stageNum == 6) {
    for (int i = 0; i < _numHazards; ++i) {
      int hx = _hazards[i].x - cx;
      if (hx < -10 || hx > SCREEN_W + 10) continue;
      int hy = _hazards[i].y + syOff;
      fb.fillRect(hx - 4, hy - 4, 8, 4, Pal::STEEL_HI);
      uint16_t mod = (_frame + _hazards[i].phaseOffset) % 150;
      if (mod >= 20 && mod < 45 && ((_frame / 3) & 1)) {
        fb.fillCircle(hx, hy - 7, 3, Pal::ORANGE);
      } else if (mod >= 45 && mod < 85) {
        fb.fillRect(hx - 4, hy - 34, 8, 30, Pal::ENEMY_RED);
        fb.fillRect(hx - 2, hy - 32, 4, 28, Pal::YELLOW);
      }
    }
  }

  // 4. Boss 绘制
  if (_bossActive || _camX > SC_BOSS_CAM_X - 40) {
    int bx = static_cast<int>(_bossX) - cx;
    int by = static_cast<int>(_bossY) + syOff;
    if (!_bossDying && !_stageClear) {
      uint16_t flashCol = (_bossFlash > 0) ? Pal::WHITE : Pal::ENEMY_RED;
      if (_stageNum == 5) {
        // UFO 母舰
        fb.fillEllipse(bx, by, 22, 10, Pal::STEEL_HI);
        fb.fillEllipse(bx, by - 5, 11, 6, Pal::CYAN);
        fb.fillCircle(bx, by + 4, 5, flashCol);
      } else if (_stageNum == 6) {
        // 能源重装机械巨人
        fb.fillRoundRect(bx - 13, by - 36, 26, 36, 4, Pal::STEEL_MID);
        fb.fillCircle(bx - 4, by - 26, 5, flashCol);
        fb.fillRect(bx - 16, by - 22, 8, 6, Pal::ORANGE);
      } else if (_stageNum == 7) {
        // 飞机库重炮墙
        fb.fillRect(bx - 10, 26, 38, 82, Pal::STEEL_DARK);
        fb.fillCircle(bx - 4, by, 9, flashCol);
        fb.fillCircle(bx - 4, 54, 6, Pal::ORANGE);
      } else {
        // 第8关 异形最终红色大心脏
        int pulse = static_cast<int>(sinf(_frame * 0.25f) * 2.0f);
        fb.fillCircle(bx, by, 16 + pulse, (_bossFlash > 0) ? Pal::WHITE : 0xA002);
        fb.fillCircle(bx - 3, by - 3, 9 + pulse, flashCol);
        fb.fillCircle(bx - 5, by - 5, 3, Pal::YELLOW);
      }
    }
  }

  // 5. 敌军与道具
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    const auto& e = _enemies[i];
    if (!e.active) continue;
    int ex = static_cast<int>(e.x) - cx;
    int ey = static_cast<int>(e.y) + syOff;
    if (ex < -20 || ex > SCREEN_W + 20) continue;

    if (e.kind == SE_CAPSULE) {
      fb.fillRoundRect(ex - 8, ey - 5, 16, 10, 4, Pal::ENEMY_RED);
      fb.fillCircle(ex, ey, 3, ((_frame / 4) & 1) ? Pal::YELLOW : Pal::WHITE);
    } else if (e.kind == SE_DROP) {
      fb.fillRoundRect(ex - 6, ey - 5, 12, 10, 2, Pal::STEEL_HI);
      fb.fillRect(ex - 5, ey - 4, 10, 8, scDropCol(e.reward));
      fb.setTextDatum(MC_DATUM);
      fb.setTextColor(Pal::BLACK);
      char txt[2] = {scDropChr(e.reward), 0};
      fb.drawString(txt, ex, ey);
    } else if (e.kind == SE_TANK) {
      fb.fillRoundRect(ex - 12, ey - 14, 24, 14, 3, (e.flash > 0) ? Pal::WHITE : Pal::STEEL_MID);
      fb.fillRect(ex - 16, ey - 11, 8, 3, Pal::STEEL_HI);
      fb.fillCircle(ex - 6, ey - 3, 3, Pal::BLACK);
      fb.fillCircle(ex + 6, ey - 3, 3, Pal::BLACK);
    } else if (e.kind == SE_EGG) {
      fb.fillEllipse(ex, ey - 7, 7, 9, (e.flash > 0) ? Pal::WHITE : Pal::MAGENTA);
      fb.fillCircle(ex, ey - 8, 3, Pal::YELLOW);
    } else if (e.kind == SE_TURRET) {
      fb.fillCircle(ex, ey, 7, Pal::STEEL_MID);
      fb.fillCircle(ex, ey, 5, (e.flash > 0) ? Pal::WHITE : Pal::ENEMY_RED);
    } else if (e.kind == SE_SNIPER) {
      drawPixelSprite(fb, ex - 7, ey - 14, ENEMY_SNIPER_SPR, 14, 18, (_px < e.x), true, e.flash > 0);
    } else {
      if (_stageNum == 8) {
        // 异形蜘蛛
        fb.fillCircle(ex, ey - 6, 5, (e.flash > 0) ? Pal::WHITE : Pal::MAGENTA);
        fb.drawLine(ex - 6, ey, ex + 6, ey - 4, Pal::YELLOW);
      } else {
        const char* const* spr = (((_frame / 7) & 1) ? ENEMY_RUN1_SPR : ENEMY_RUN2_SPR);
        drawPixelSprite(fb, ex - 6, ey - 16, spr, 12, 20, (e.dir < 0), true, e.flash > 0);
      }
    }
  }

  // 6. 主角绘制
  if (!_dead && (_invuln == 0 || ((_frame / 3) & 1))) {
    int px = static_cast<int>(_px) - cx;
    int py = static_cast<int>(_py) + syOff;
    bool flip = (_facing < 0);

    if (_barrier > 0) {
      fb.drawCircle(px, py - (_prone ? 4 : 10), 12, ((_frame / 3) & 1) ? Pal::CYAN : Pal::YELLOW);
    }
    if (!_onGround) {
      drawPixelSprite(fb, px - 6, py - 14, HERO_SPIN_SPR, 12, 12,
                      ((_frame / 3) & 1) ? !flip : flip, true, false);
    } else if (_prone) {
      drawPixelSprite(fb, px - 10, py - 7, HERO_PRONE_SPR, 20, 10, flip, true, false);
    } else if (fabsf(_pvx) > 0.1f) {
      const char* const* spr = ((_runAnim / 6) & 1) ? HERO_RUN1_SPR : HERO_RUN2_SPR;
      drawPixelSprite(fb, px - 7, py - 21, spr, 14, 22, flip, true, false);
    } else {
      drawPixelSprite(fb, px - 7, py - 21, HERO_STAND_SPR, 14, 22, flip, true, false);
    }
    if (!_prone) {
      fb.drawLine(px, py - 14, px + _aimX * 8, py - 14 + _aimY * 8, Pal::STEEL_HI);
    }
  }

  // 7. 子弹与粒子
  for (int i = 0; i < MAX_BULLETS; ++i) {
    const auto& b = _bullets[i];
    if (!b.active) continue;
    int bx = static_cast<int>(b.x) - cx;
    int by = static_cast<int>(b.y) + syOff;
    if (b.isEnemy) {
      fb.fillCircle(bx, by, 2, ((_frame / 2) & 1) ? Pal::ORANGE : Pal::WHITE);
    } else if (b.wpn == WPN_L) {
      drawLaserBeam(fb, bx, by, b.vx, b.vy, _frame);
    } else {
      uint16_t bc = Pal::WHITE;
      int r = 1;
      if (b.wpn == WPN_M) { bc = Pal::ORANGE; r = 2; }
      else if (b.wpn == WPN_S) { bc = Pal::ENEMY_RED; r = 3; }
      else if (b.wpn == WPN_F) { bc = Pal::YELLOW; r = 3; }
      fb.fillCircle(bx, by, r, bc);
    }
  }

  for (int i = 0; i < MAX_PARTS; ++i) {
    if (!_parts[i].active) continue;
    fb.fillRect(static_cast<int>(_parts[i].x) - cx, static_cast<int>(_parts[i].y) + syOff,
                _parts[i].size, _parts[i].size, _parts[i].color);
  }

  // 8. 进度条 / Boss 血条
  if (_bossActive && !_bossDying && !_stageClear) {
    fb.setTextDatum(TL_DATUM);
    fb.setTextColor(Pal::ENEMY_RED);
    fb.drawString("BOSS", 160, 3);
    int barW = static_cast<int>((_bossHp / _bossMaxHp) * 48.0f);
    fb.drawRect(188, 3, 50, 7, Pal::WHITE);
    if (barW > 0) fb.fillRect(189, 4, barW, 5, Pal::ENEMY_RED);
  } else if (!_bossActive) {
    int prog = constrain(static_cast<int>((_camX / SC_BOSS_CAM_X) * 52.0f), 0, 52);
    fb.drawRect(182, 4, 54, 5, Pal::STEEL_MID);
    if (prog > 0) fb.fillRect(183, 5, prog, 3, Pal::GRASS_HI);
  }

  // 9. Stage 5~7 过关框
  if (_stageClear && _clearTimer < 185) {
    fb.fillRect(22, 26, 196, 82, 0x0841);
    fb.drawRect(22, 26, 196, 82, Pal::GRASS_HI);
    fb.setTextDatum(MC_DATUM);
    fb.setTextColor(Pal::YELLOW);
    char sbuf[28];
    snprintf(sbuf, sizeof(sbuf), "STAGE %u CLEAR!", _stageNum);
    fb.drawString(sbuf, SCREEN_W / 2, 42);
    fb.setTextColor(Pal::WHITE);
    fb.setCursor(52, 58);
    fb.printf("SCORE : %07lu", static_cast<unsigned long>(_shared.score));
    fb.setCursor(52, 70);
    fb.printf("KILLS : %u", _shared.kills);
    fb.setTextColor(Pal::CYAN);
    snprintf(sbuf, sizeof(sbuf), "PRESS [M5] -> STAGE %u!", _stageNum + 1);
    fb.drawString(sbuf, SCREEN_W / 2, 92);
  }
}
